# ORiN2 CAOによるCOBOTTA用サービスアダプター（試作）

案1を実装した。アーム制御RTCのJARA_ARM Consumerへ、ファクトリで生成したCORBA Providerを関連付け、WindowsのCAO EngineとDENSO RC8 Providerへ要求を転送する。
ROS 2やDDSは経由せず、既存のROS2Transportの構成も変更しない。

```mermaid
flowchart TB
  subgraph OpenRTMプロセス
    A[アーム制御RTCのCommon Consumer] --> B[生成Common Provider / Servant]
    C[アーム制御RTCのMiddle Consumer] --> D[生成Middle Provider / Servant]
    B --> E[共有CobottaSession]
    D --> E
    E --> F[専用ワーカースレッド / CaoBackend]
  end
  F --> G[CAO Engine]
  G --> H[DENSO RC8 Provider]
  H --> I[COBOTTA]
```

CAO Engine側のRC8 Providerと、OpenRTMファクトリが生成するProviderは別の役割である。この方向では生成Consumerは使用しない。

## ファイル

| ファイル | 実装 |
|---|---|
| `CobottaSession.h/.cpp` | 共通接続、専用ワーカー、操作の直列化、rad/deg変換、設定・引数検証、模擬バックエンド |
| `CaoBackend.cpp` | Windows Automation/IDispatchを使ったCAO接続と操作、HRESULTとエラー詳細の保持 |
| `OrinArmServiceTransport.cpp` | JARA_ARMのCommon/Middle Servantと生成Provider、ファクトリ登録 |
| `OrinArmServiceTests.cpp` | 模擬バックエンドでの接続、呼び出し、切断試験 |
| `CaoEngineProbe.cpp` | 実機に接続せずCAO起動とWorkspaces取得を確認 |
| `CMakeLists.txt` | 既存の共通インターフェースIDLをコンパイルしてモジュールをビルド |

```mermaid
classDiagram
  class ServiceProvider
  class Provider~Servant~
  class CommonServant
  class MiddleServant
  class ServantState
  class CobottaSession {
    acquire(properties)
    servo(on)
    joints()
    move(radians)
    speed(ratio)
    halt()
  }
  class Backend
  class CaoBackend
  class MockBackend
  ServiceProvider <|-- Provider~Servant~
  Provider~Servant~ --> CommonServant
  Provider~Servant~ --> MiddleServant
  ServantState <|-- CommonServant
  ServantState <|-- MiddleServant
  ServantState --> CobottaSession
  CobottaSession --> Backend
  Backend <|-- CaoBackend
  Backend <|-- MockBackend
```

## 対応操作

リポジトリの`src/lib/rtm/ext/rtmManipulator`のIDLをそのまま使用する。関節角はSI版JARA_ARMのラジアンとし、RC8側の度単位へ変換する。

| 共通インターフェース | CAOへの呼び出し |
|---|---|
| `Common.servoON()` | 必要時に`Execute("TakeArm", [0,1])`、`Execute("Motor", [1,0])` |
| `Common.servoOFF()` | `Execute("Motor", [0,0])` |
| `Common.getFeedbackPosJoint()` | `Execute("CurJnt")`の先頭6軸を取得しradへ変換 |
| `Middle.movePTPJointAbs()` | radをdegへ変換し`Move(1, "@0 J(...)", "Next")` |
| `Middle.setSpeedJoint()` | 1〜100では`Speed(-1, ratio)`。0は新規移動を禁止するローカル設定 |
| `Middle.stop()` | `Halt("")` |

移動のOKは**指令受付**を示し、動作完了を示さない。速度の初期設定は0とし、明示的に非ゼロの速度を指定してから移動する。速度0への変更は実行中の移動を停止しないため、停止には`stop()`を使用する。

直交移動、相対移動、グリッパー、ホーム、アラーム、状態取得、ソフトリミットなどは未対応であり、`NOT_IMPLEMENTED`を返す。out引数は空または0に初期化するが、有効な測定値として扱わない。
`getManipInfo()`も未対応である。全操作を必要とする既存RTCをそのまま動かせる段階ではない。

引数不正は`VALUE_ERR`、セッションからサーボを投入していない移動は`NOT_SV_ON_ERR`、CAO例外は`NG`に変換しcommentへHRESULTと詳細を保持する。通信失敗時に移動指令を自動再送しない。

## 接続と切断

1. `OrinArmServiceTransport`をロードし、`OrinArmServiceTransportInit`を呼ぶ。
2. RTCのポートにCommon/MiddleのConsumerを登録する。
3. 相手ポートを指定しないコネクタに`service.interface_type=orin2`を設定して接続する。
4. Common/Middleごとに生成Providerが作られ、同じbackend/server/robotの接続を共有する。
5. 切断するとPOAから解除し、処理中の呼び出しを待ち、セッション参照を解放する。
6. 最後の利用者が切断したとき、取得済み制御権があればHalt、自セッションで投入したMotorのOFF、GiveArmを試み、COM参照を解放する。

接続時はサーボを自動投入せず、TakeArmもservoONが呼ばれるまで実行しない。COM生成・呼び出し・解放は同じ専用スレッドで行う。Common/Middleを別ポートに置いても、設定が同じなら共有する。共有中にallow_motionの異なる設定を指定すると接続に失敗する。

ファクトリキー：

```text
orin2:JARA_ARM::ManipulatorCommonInterface_Common
orin2:JARA_ARM::ManipulatorCommonInterface_Middle
```

コネクタのproperties例（値は実機に合わせて変更する）：

```properties
service.interface_type: orin2
service.orin.backend: cao
service.orin.server: 192.168.0.1
service.orin.robot: Arm
service.orin.allow_motion: false
```

実機操作を許可する場合に`allow_motion=true`を明示する。既定値はfalse。模擬実行はbackendを`mock`へ変更する。CAO接続失敗時にmockへ自動切り替えはしない。
ロボット名の既定値はArm。プロバイダ名は`CaoProv.DENSO.RC8`固定で、`Server=<server>`をAddControllerへ渡す。

## ビルド

ServiceTransportを含むOpenRTMを先にビルドする。Windows x64・omniORB 4.3.4・既存のRTC210_vc16_x64ライブラリを使う構成例：

```powershell
$env:PYTHONPATH = "$ORB_ROOT/lib/python"
cmake -S examples/ServiceTransport/ORiN2 -B build/orin-arm -A x64 `
  -DOPENRTM_SOURCE_DIR=<OpenRTMのソース> `
  -DOPENRTM_BUILD_DIR=<OpenRTMのビルド> -DORB_ROOT=<omniORBのSDK>
cmake --build build/orin-arm --config Release
ctest --test-dir build/orin-arm -C Release -V
```

RTC、RTCSkel、omniORBのDLLをPATHへ追加して実行する。モジュール名は`OrinArmServiceTransport.dll`。
CAOはAutomationで呼び出すためSDKのヘッダーやタイプライブラリをビルドへ直接リンクしないが、実行環境へのCAO Engine・RC8 Providerの導入と適切なライセンスが必要である。
CAOの実装はWindows専用。Linuxビルドではmockのみ使用でき、cao指定はエラーになる。

## 検証範囲

Windowsでは模擬バックエンドによるCommon/Middleの実サービスポート接続、同一接続共有、単位変換、引数検証、未対応操作、切断・再接続3回と、実際のCAO Engine起動・Workspaces取得を確認した。
実機のIPアドレスが未指定のため、COBOTTAへの接続、TakeArm、サーボ操作、移動、実機からのフィードバックは未検証である。
実機導入前に外部操作権、単位・速度、異常時の停止、ネットワーク切断時の動作を確認する必要がある。ソフトリミット検証と安全停止機能の代替は実装していない。

参照：

- [RC8 Provider User’s Guide](https://www.fa-manuals.denso-wave.com/subfolder/en/usermanuals/img/001511/RC8_ProvGuide_en.pdf)
- [ロボットアーム制御機能共通インタフェース・SI版](https://www.openrtm.org/openrtm/sites/default/files/project/5462/%28SI%E5%8D%98%E4%BD%8D%E7%B3%BB%E6%BA%96%E6%8B%A0%20%E7%AC%AC1.0%E7%89%88%29.pdf)

## 本体側の共通処理

`rtm/ServiceTransportSupport.h`の`RTC::ServiceProviderBase<Servant>`でPOA登録と所有権を管理する。Consumerがあるアダプターは`RTC::ServiceConsumerBase<Interface>`でRTC参照を管理する。通信方式固有の受付停止・処理完了待ちはアダプター側に残す。詳細は`docs/ServiceTransport.md`を参照する。
