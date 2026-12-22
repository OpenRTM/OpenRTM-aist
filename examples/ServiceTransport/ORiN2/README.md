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
| `OrinPose.h/.cpp` | 手先姿勢の検証、m/mm変換、回転行列とRC8 T型の相互変換、指令文字列生成 |
| `CaoBackend.cpp` | Windows Automation/IDispatchを使ったCAO接続と操作、HRESULTとエラー詳細の保持 |
| `OrinArmServiceTransport.cpp` | JARA_ARMのCommon/Middle Servantと生成Provider、ファクトリ登録 |
| `openrtm-test/ServiceTransport/Adapters/ORiN2/OrinArmServiceTests.cpp` | 別リポジトリで管理する模擬試験 |
| `openrtm-test/ServiceTransport/Adapters/ORiN2/CaoEngineProbe.cpp` | 別リポジトリで管理するCAO起動確認 |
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
| `Middle.movePTPJointRel()` | radをdegへ変換し`Execute("DriveEx", ["@0 (1,delta),...", "Next"])` |
| `Middle.setSpeedJoint()` | 1〜100では`Speed(0, ratio)`。0は新規関節PTP移動を禁止するローカル設定 |
| `Middle.getFeedbackPosCartesian()` | `Execute("CurTrn")`をm単位の同次変換行列へ変換 |
| `Middle.movePTPCartesianAbs()` | `Move(1, "@0 T(...)", "Next")` |
| `Middle.moveLinearCartesianAbs()` | `Move(2, "@0 T(...)", "Next")` |
| `Middle.setSpeedCartesian()` | 1〜100では`Speed(-1, ratio)`。0は新規直線移動を禁止するローカル設定 |
| `Middle.setHome()` / `getHome()` | セッション内のホーム関節角をrad単位で保持・取得 |
| `Middle.goHome()` | 設定済みホーム関節角へ関節PTP移動 |
| `Middle.stop()` | `Halt("")` |

移動のOKは**指令受付**を示し、動作完了を示さない。速度の初期設定は0とし、明示的に非ゼロの速度を指定してから移動する。速度0への変更は実行中の移動を停止しないため、停止には`stop()`を使用する。

直交相対移動、円弧移動、グリッパー、アラーム、状態取得、ソフトリミット、座標系オフセット、加速時間、最大速度取得・設定、一時停止・再開などは未対応であり、`NOT_IMPLEMENTED`を返す。out引数は空または0に初期化するが、有効な測定値として扱わない。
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

ServiceTransportを含むOpenRTMと同時にビルドするか、先にビルドした本体パッケージを使用する。Windows構成例：

```powershell
$env:PYTHONPATH = "$ORB_ROOT/lib/python"
cmake -S examples/ServiceTransport/ORiN2 -B build/orin-arm -A x64 `
  -DOPENRTM_SOURCE_DIR=<OpenRTMのソース> `
  -DOPENRTM_BUILD_DIR=<OpenRTMのビルド> -DORB_ROOT=<omniORBのSDK>
cmake --build build/orin-arm --config Release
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

単体テスト・CAO起動確認ツールのソースとCTest登録は`openrtm-test/ServiceTransport/Adapters`に分離した。本体のビルドではアダプターだけを生成する。

## 手先位置指定・取得（追加）

`CarPosWithElbow.carPos`を次の3×4同次変換行列として解釈する。

```text
Nx Ox Ax Px
Ny Oy Ay Py
Nz Oz Az Pz
```

位置Pはm単位。回転部分は右手系の正規直交行列とする。RC8では位置をmmへ変換し、
T型の`[Px, Py, Pz, Ox, Oy, Oz, Ax, Ay, Az, Fig]`を使う。
フィードバックは`CurTrn`から取得し、N=O×Aで第1列を復元する。
Euler角の変換は行わないため、Euler角の規約や特異姿勢の分解に依存しない。

この試作の`structFlag`は機種依存情報としてRC8のFigへ直接対応させる。
0〜0x7fffffffをそのまま渡し、0xffffffffはRC8の-1へ対応させる。その他の負数表現は拒否する。
COBOTTAは6軸のため`elbow`は入力では使用せず、取得時に0を返す。

手先の移動・取得は`CurWork`と`CurTool`が両方0の場合だけ許可する。
Work0/Tool0を自動設定する処理は行わず、それ以外は`STATUS_ERR`を返す。
したがって今回の位置姿勢はWork0・Tool0に対応し、任意のツールTCPの指定は未対応である。
回転行列の不正、非有限値、mm変換時のオーバーフローは`VALUE_ERR`となる。

`movePTPCartesianAbs()`は関節補間なので`setSpeedJoint()`、
`moveLinearCartesianAbs()`は直線補間なので`setSpeedCartesian()`でそれぞれ非ゼロの速度を指定する。
両速度設定は独立して保持する。既存の関節速度設定は、RC8ガイドに従い`Speed(-1,...)`から`Speed(0,...)`へ修正した。
実際の速度はRC8の外部速度・内部速度設定にも依存する。

例として、位置(0.2, 0, 0.25)m・単位回転・Fig=5を指定する値は次の形になる。
実機で到達可能な位置やFigを示す例ではない。

```cpp
JARA_ARM::CarPosWithElbow target{};
target.carPos[0][0] = 1.0;
target.carPos[1][1] = 1.0;
target.carPos[2][2] = 1.0;
target.carPos[0][3] = 0.2;
target.carPos[2][3] = 0.25;
target.structFlag = 5;
```

ホーム位置は`setHome()`で設定する6軸の関節角であり、RC8内の既存ホーム定義を変更しない。
未設定の`getHome()`／`goHome()`は`STATUS_ERR`となる。
設定は同じセッションの利用者間で共有し、最後の切断で消える。

模擬バックエンドは指令した終点を保持するだけで、補間軌道・順逆運動学を計算しない。
そのため関節移動後の手先取得、手先移動後の関節取得は、模擬環境では`STATUS_ERR`を返す。
実機のバックエンドは常にコントローラーの現在値を取得する。

追加操作はWSL2で模擬試験し、Windowsでも共有RTCへリンクした生成Providerの模擬試験と姿勢変換テストが成功し、CAO専用コードを含む構文確認も実施した。
実機の接続・移動・フィードバックは引き続き未検証である。

## VRCシミュレーターへの接続

VRCと対応ライセンスがある場合、実機のserverの代わりにWINCAPS IIIプロジェクトを指定できる。
RC8 ProviderガイドとVRC Users Guideに従い、CAOのAddControllerへ`WPJ={絶対パス}`を渡す。

```properties
service.interface_type: orin2
service.orin.backend: cao
service.orin.project: C:/simulation/COBOTTA/COBOTTA.WPJ
service.orin.robot: Arm
service.orin.allow_motion: false
```

projectとserverは排他的で、両方を指定すると接続を拒否する。VRC失敗時に実機やmockへ切り替えない。
projectはローカルドライブの絶対Windowsパスとし、.wpj/.WPJのファイルを指定する。
仮想モーター・移動を検証する場合はallow_motionをtrueにする。元のプロジェクトではなく検証用コピーを使う。

この作業環境ではCOBOTTAプロジェクトのコピーでCAO接続を試したが、VRCが0x83500009（NO LICENSE）を返したため、仮想コントローラーでの移動・フィードバック検証は未完了である。
VRC License Toolでライセンス状態を確認する必要がある。

## VRC・実機を使用しないCAOコマンド検証

`openrtm-test/ServiceTransport/Adapters/ORiN2/CaoCommandTests.cpp`では、CAO Engineの代わりにIDispatchの代替実装を渡す。
本物のCaoBackendが生成したDISPPARAMSを検査するため、上位の模擬バックエンドだけでは確認できない以下を検証できる。

- Workspaces/Robots/ControllersのPROPERTYGETとItem等のMETHODの区別。
- COM引数の逆順配置、引数数、BSTR、LONG、FLOAT、VT_EMPTY、SAFEARRAYの型と値。
- Moveの補間種別、T/J型指令、Next、DriveExの入れ子VARIANT配列。
- CurJnt/CurTrnの配列型・長さ・下限、m/mm変換、Fig、姿勢行列。
- Work0/Tool0以外でMoveが呼ばれないこと。
- TakeArm、Motor、Halt、GiveArm、参照解放の順序と失敗時の解放継続。
- HRESULT、即時・遅延EXCEPINFOの保持。

通常のmakeCaoBackend()は引き続き本物のCAOを使用する。追加した引数付きmakeCaoBackend(IDispatch*)は、呼び出し元が用意したAutomation参照を保持する。
テストの代替実装はコマンドを記録して期待値と照合するだけで、CAOやVRCの起動、実機接続、運動シミュレーションは行わない。

`CaoTypeLibraryTests.cpp`はインストール済みCAO.exeのタイプライブラリをREGKIND_NONEで読む。
SDKを起動・登録変更せず、AddController/AddRobot/Execute/Move/Speed/Halt等の宣言（呼び出し種別と入力型）を照合する。
ライセンスなしで今回の環境でも実行できた。コントローラーが個々の指令を受理することや、到達性・実際の軌道までは証明しない。


ビルド時の本体・omniORB依存情報はCMakeパッケージから取得する。
[本体同時ビルド・別ビルドの共通手順](../../../docs/ServiceTransportBuild.md)を参照する。
