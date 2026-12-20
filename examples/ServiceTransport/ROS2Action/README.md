# サービスポートとROS 2 Actionの連携

1つのCorbaPortに要求用Consumerと通知用Providerを1個ずつ登録し、ROS 2 Actionを呼び出すサンプルである。
対象型は`action_tutorials_interfaces/action/Fibonacci`。任意のAction型への自動変換機能ではない。

## 構成

```mermaid
flowchart LR
  RTC[RTCの処理] -->|send_goal / cancel| CMD[要求用RTC Consumer]
  CMD --> GP[生成ServiceProvider]
  GP --> S[共有Session]
  S --> DDS[既存FastDDSTransport / FastRTPSTransport]
  DDS -->|ゴール・結果取得・キャンセル| ROS[ROS 2 Action Server]
  ROS -->|feedbackトピック・result応答| DDS
  DDS --> S
  S -->|通知キュー| GC[生成ServiceConsumerの通知ワーカー]
  GC -->|feedback / result| RP[通知用RTC Provider]
  DATA[ROS2Transportのデータポート] --> DDS
```

要求側と通知側は同じ`service.action_pair`と`service.endpoint`を指定し、Sessionを共有する。
相手ポートなしのコネクタで生成する。通常の複数ポート間CORBA接続は従来どおり動作する。

Actionの通信にもデータ通信と同じDDSバックエンド・参加者を使う。
`rclcpp`、`rclcpp_action`、ROS RMWへのリンク・実行時依存はなく、ROS Context・Node・Executorは作成しない。
ゴール送信、結果取得、キャンセルをROS互換のDDS要求応答で、feedbackをDDSトピックで扱う。
ROSのNodeとしては登録しないため、ROSグラフ上のクライアントNode表示は提供しない。
`status`トピックの購読は行わず、最終状態は結果取得の応答で通知する。

## ファイル

| ファイル | 役割 |
|---|---|
| `FibonacciAction.idl` | 要求用`FibonacciCommands`と通知用`FibonacciNotifications` |
| `ROS2FibonacciActionTransport.cpp` | 共有Session、CDR変換、生成Provider・Consumer、登録関数 |
| `FibonacciActionDemo.cpp` | 同一ポートで要求送信から完了通知まで実行する例 |
| `CMakeLists.txt` | 選択したDDSバックエンドへリンクするモジュール・デモのビルド |
| `src/ext/transport/DDSServiceEndpoint.h/.cpp` | 既存DDS参加者での要求応答とCDRトピック受信 |

## IDLと操作

| インターフェース | 操作 | 動作 |
|---|---|---|
| RTC Consumer: `FibonacciCommands` | `string send_goal(long order)` | ゴールの受理を待ち、UUIDを32桁の16進文字列で返す。完了までは待たない |
| 同上 | `boolean cancel(string goal_id)` | 指定ゴールのキャンセル受付を待つ。実際の終了はresultで通知する |
| RTC Provider: `FibonacciNotifications` | `feedback(goal_id, partial_sequence)` | ROSからの途中経過を通知する |
| 同上 | `result(goal_id, status, values)` | 終了状態と結果を通知する |

`status`はROS GoalStatusの成功4、キャンセル5、中止6、その他の状態を結果サービスから受け取った値である。
`order`は符号付き32ビットの数列の範囲を考慮して1～46に制限する。受信する数列の長さにも上限47を設ける。
1ペアで同時に扱うゴールは1個。完了通知が通知ワーカーへ渡るまでは次のゴールを受け付けない。
通知が`send_goal()`の戻りより先に届く可能性があるため、UUIDで関連付ける。

## ロード・登録・接続

初期化関数は`ROS2FibonacciActionTransportInit`。既存DDS参加者を初期化・再利用し、次を登録する。

- ServiceProviderFactory: `ros2_action:ROS2ActionInterop::FibonacciCommands`
- ServiceConsumerFactory: `ros2_action:ROS2ActionInterop::FibonacciNotifications`

```cpp
RTC::CorbaConsumer<ROS2ActionInterop::FibonacciCommands> commands;
// notificationsはPOA_ROS2ActionInterop::FibonacciNotificationsの派生Servant。
RTC::CorbaPort port("action");
port.registerConsumer("commands", "ROS2ActionInterop::FibonacciCommands", commands);
port.registerProvider("notifications", "ROS2ActionInterop::FibonacciNotifications", notifications);
```

実際のRTCでは`addPort(port)`で登録する。CorbaPortを直接使うデモでは`activateInterfaces()`を呼ぶ。
ConsumerとServantの寿命はポートの切断・破棄まで維持する。

```properties
service.interface_type: ros2_action
service.endpoint: /openrtm_fibonacci
service.action_pair: arm1_action
service.timeout_ms: 5000
```

ペア識別子は利用者が指定し、同一プロセスの別接続には異なる値を使う。同じペアの二重登録は拒否する。
Action名は絶対名とし、要求側と通知側で同じペア識別子・名前を指定する。
設定をコネクタへコピーし、`ports.length(0)`で`connect()`する。

```cpp
RTC::ConnectorProfile profile;
profile.name = "action";
profile.connector_id = "";
profile.ports.length(0);
NVUtil::copyFromProperties(profile.properties, options);
if (port.connect(profile) == RTC::RTC_OK)
{
  CORBA::String_var id = commands->send_goal(5);
  // feedback()/result()は通知用RTC Providerへ非同期に届く。
  // キャンセルするとき：commands->cancel(id.in());
  // 呼び出し・通知の終了後：port.disconnect(profile.connector_id);
}
```

通知側を有効化するまでは要求を拒否する。方式変更はRTCの呼び出し元を停止し、切断してから行う。

## DDS上の呼び出し経路

Action名を`/openrtm_fibonacci`とした場合、次のROS互換DDS端点を使用する。

| 用途 | ROSの名前 | DDS上の通信 |
|---|---|---|
| ゴール送信 | `/_action/send_goal` | `rq/openrtm_fibonacci/_action/send_goalRequest` / `rr/openrtm_fibonacci/_action/send_goalReply` |
| 結果取得 | `/_action/get_result` | 同じ接頭辞・末尾規則で要求応答 |
| キャンセル | `/_action/cancel_goal` | 同じ接頭辞・末尾規則で要求応答 |
| 途中経過 | `/_action/feedback` | `rt/openrtm_fibonacci/_action/feedback` |

サービスの要求応答はDDS sample identityで対応付け、feedbackはメッセージ内のUUIDで照合する。
CDRのバイト列はアダプター内でIDL型へ復号し、RTC Providerには型付き引数を渡す。

```mermaid
sequenceDiagram
  participant RTC as RTC処理
  participant S as 生成Provider / Session
  participant DDS as 共有DDS参加者
  participant ROS as ROS 2 Action Server
  participant W as 通知ワーカー
  participant RP as RTC Provider
  RTC->>S: send_goal(order)
  S->>DDS: UUIDとorderをCDR化してsend_goal要求
  DDS->>ROS: DDS要求
  ROS-->>DDS: 受理・拒否
  DDS-->>S: 応答
  S->>DDS: get_result要求（受理時）
  S-->>RTC: UUID
  loop 途中経過
    ROS-->>DDS: feedbackトピック
    DDS-->>S: UUIDと数列のCDR
    S->>W: 復号した通知をキューへ追加
    W->>RP: feedback(UUID, partial_sequence)
  end
  opt キャンセル
    RTC->>S: cancel(UUID)
    S->>DDS: cancel_goal要求
    DDS->>ROS: DDS要求
    ROS-->>S: 受付結果（DDS経由）
    S-->>RTC: boolean
  end
  ROS-->>DDS: get_result応答
  DDS-->>S: 状態・数列
  S->>W: 結果通知をキューへ追加
  W->>RP: result(UUID, status, values)
```

DDS受信とRTCオペレーション呼び出しは別スレッドとし、RTC側が受信ワーカーを直接ブロックしない構造にする。

## 停止と異常時

- ポート無効化では、新規通知と要求を停止し、通知キューを破棄し、実行中RTC呼び出しとワーカー終了を待つ。
  有効化すると同じ接続で再開できる。
- 切断では同じ停止処理の後、このAction接続のDDS Reader/Writerを解放する。
  データポートの参加者や他のReader/Writer、ROSプロセスを停止しない。
- 実行中ゴールにはキャンセルを要求するが、切断時は応答を待たないベストエフォートである。
  実際の停止確認が必要なら明示的にcancelを呼び、status=5のresultを確認してから切断する。
- 切断が返った後はRTC Providerを呼び出さない。RTC通知実装が戻らない場合は切断も完了待ちとなる。
  通知ハンドラー自身から同じポートを停止・切断しない。
- 未起動・停止中は`BAD_INV_ORDER`、不正引数・ゴール拒否は`BAD_PARAM`、サーバー未発見・同時ゴールは`TRANSIENT`、
  受理・キャンセル待ち時間切れは`TIMEOUT`、送信エラー等は`COMM_FAILURE`とする。
- `service.timeout_ms`は各サービス探索・応答待ちの上限であり、Action実行全体の締切ではない。
  受理応答の時間切れ時にはUUIDを指定してキャンセルを要求する。
- 不正な受信CDRやRTC通知例外はログへ出力する。通知の再送・永続化は行わない。

## ビルド・実行

ServiceTransport対応OpenRTM、選択したDDS通信モジュール、Fast CDR、omniORBの開発環境を用意する。
アダプターのビルドにROSクライアントライブラリやAction生成C++ヘッダーは不要。
独立したROSサーバーの実行・テストにはROS 2 JazzyとFibonacci Action型が必要である。

```sh
cmake -S OpenRTM-aist/examples/ServiceTransport/ROS2Action -B build/action \
  -DOPENRTM_SOURCE_DIR=/path/to/OpenRTM-aist \
  -DOPENRTM_BUILD_DIR=/path/to/built-openrtm \
  -DOPENRTM_DDS_BACKEND=FastDDS \
  -DCMAKE_PREFIX_PATH=/path/to/fastdds3/install
cmake --build build/action --target FibonacciActionDemo --parallel 3
```

DDS 2版では`OPENRTM_DDS_BACKEND=FastRTPS`と、その本体ビルド・DDSライブラリを指定する。
ホスト、データポート、Actionアダプターは同じバックエンドへリンクする。
別端末のサーバー例：

```sh
source /opt/ros/jazzy/setup.bash
ros2 run action_tutorials_cpp fibonacci_action_server --ros-args -r fibonacci:=/openrtm_fibonacci
```

RTC・DDS・omniORB等の共有ライブラリの検索パスを設定し、同じROS_DOMAIN_IDでデモを実行する。

```sh
./build/action/FibonacciActionDemo "$(realpath build/action/ROS2FibonacciActionTransport.so)"
```

## テストと制約

テストは`openrtm-test/ServiceTransport/Adapters/ROS2Action`へ分離する。
`SERVICE_TRANSPORT_TEST_ROS2_ACTION=ON`、`OPENRTM_DDS_BACKEND`、本体ビルド先を指定する。
共存テストには`ROS2_TRANSPORT_LIBRARY`も指定する。

- `ROS2ActionInterop`：同一ポートで要求・通知、成功、拒否、中止、キャンセル、停止・再開、接続・切断を検証。
- `ROS2ActionDemo`：動的ロードから結果受信・終了までを確認。
- `ROS2TransportActionCoexistence`：データ通信中にAction接続・切断10回、ゴール30件を実行。
  共有参加者の一致、RMW非ロード、DDS 3版でDDS 2が混入しないこと、切断後の通知停止と生成数復元を確認する。

旧実装のDDS 3との共存失敗は、ROS JazzyのDDS 2系RMWとの共有シンボル競合によるものだった。
本実装はRMW依存を除去して、同じDDS通信モジュールへ統一する。
WSL2 Ubuntu 24.04とWindows（MSVC 2022、Fast DDS 3.2.2）でAction単独・データ通信との共存を確認した。
データのQoSはBEST_EFFORT。全件到達・リアルタイム性・実機停止の保証を提供する試験ではない。

別のAction型には、IDL、DDS型名、ゴール・feedback・resultのCDR変換を実装し、2つのファクトリへ登録する。
通信・ゴール管理は[ROS2ActionTransport.h](../../../src/ext/transport/ROS2Transport/ROS2ActionTransport.h)へ共通化した。
型固有のTraitsと要求Servantのみを各アダプターで実装する。
[共通APIと新しいActionの追加手順](../../../src/ext/transport/ROS2Transport/ROS2ActionTransport.md)を参照する。


2026-12-18の再検証では、FastDDSTransport（DDS 3.0.2）・FastRTPSTransport（DDS 2）ともに上記3件が成功した。
各版でAction接続・切断10回とゴール30件を処理し、データ通信の読み書き・順序エラーは0件だった。
DDS 3版のプロセスマップでDDS 2・ROS RMWの非ロードを確認した。


### Windowsでの共存確認

WindowsではFast DDS 3.2.2 / Fast CDR 2.3を使うRTCプロセスと、別のROS 2 Jazzy / Python 3.12プロセスを動かした。
`ROS2ActionTests`と`ROS2ActionCoexistenceTests`が成功し、共存テストではAction接続・切断10回、
ゴール30件（成功10・キャンセル20）をデータ通信中に実行した。読み書き・順序エラーは0件だった。
Windowsのロード済みモジュールを列挙し、RTCプロセスへRMW・DDS 2が混入しないことも確認した。

Windows用にFastDDSManagerのDLLエクスポートとReleaseライブラリの探索先を補い、
テストはManagerの終了リスナーを実行し終えるまでモジュールを保持する。
Python側の終了処理はWindowsではterminate/kill、POSIXではプロセスグループを使用する。
ROSサーバーとRTCで異なるDDS SDKを使う場合、テスト用の`OPENRTM_ACTION_HOST_PATH`を指定すると、
RTC子プロセスにだけ別のDLL検索PATHを渡せる。システムのPATH設定は変更しない。

初回はCMakeの異常終了によりMSVCで直接ビルドしたが、その後に原因を特定して通常CMakeビルドも確認した。
日本語を含む作業ディレクトリでのコンパイラ自動検出がCMake内部のUnicode変換例外を発生させるため、
ASCII名の作業ディレクトリへ移動してから実行する。
詳細は[Windows CMakeビルド手順](../../../docs/WindowsCMake.md)を参照する。
ビルド・実行スクリプト、依存DLLの取得元・ハッシュ、ログと集計は作業フォルダの
`build/ros2-action-windows-20261218`および`build/Build-Windows-ROS2Action-Direct.ps1`、
`build/Test-Windows-ROS2Action.ps1`に保存している。


通常CMakeによる最新の再実行手順は`build/Build-Windows-ROS2Action.ps1`にまとめた。
OpenRTM本来のCMakeListsからRTC・FastDDSTransport・ROS2TransportをReleaseビルドし、
分離したテストCMakeからAction・デモ・テストをビルドする。CTestの3件が成功した。
ログ・JUnit・集計は`build/cmake-windows-fixed-20261218`に保存する。


## RotateAbsoluteサンプル

Fibonacciとは異なる型の例として`turtlesim/action/RotateAbsolute`を追加した。
`RotateAbsoluteAction.idl`の要求`rotate(float theta)`からROSへ目標角度を送り、
`RotateNotifications::feedback(id, remaining)`と`result(id, status, delta)`で通知を受ける。
数値はfloat32であり、角度の単位はラジアンである。

- モジュール：`ROS2RotateAbsoluteActionTransport`
- 初期化関数：`ROS2RotateAbsoluteActionTransportInit`
- 生成Providerのキー：`ros2_action:ROS2ActionInterop::RotateCommands`
- 生成Consumerのキー：`ros2_action:ROS2ActionInterop::RotateNotifications`
- デモのAction名：`/openrtm_rotate_absolute`
- デモのペア：`demo_rotation`

```sh
cmake --build build/action --target RotateAbsoluteActionDemo --parallel 3
./build/action/RotateAbsoluteActionDemo "$(realpath build/action/ROS2RotateAbsoluteActionTransport.so)"
```

デモは1.25ラジアンの要求を送り、通知と成功結果を待って切断する。
別プロセスに同じAction名のサーバーが必要となる。テストではGUIや実機を使わず、
`openrtm-test/ServiceTransport/Adapters/ROS2Action/test_ros2_rotate.py`のrclpyサーバーを使用する。
標準RotateAbsolute型を使って通信するが、ロボットやturtlesimの物理挙動を検証するものではない。
`ROS2RotateAbsoluteInterop`は成功・拒否・NaNの検証・キャンセル・3回の再接続を確認し、
`ROS2RotateAbsoluteDemo`は動的ロードとデモの終了までを確認する。


## RTCサーバー・ROS 2クライアント構成

`ROS2FibonacciActionServerTransport`と`FibonacciActionServerDemo`を追加した。
従来の`ROS2FibonacciActionTransport`はRTCクライアント用であり、その動作とキーは変更しない。

| RTC登録 | インターフェース | 生成するアダプター |
| --- | --- | --- |
| Provider | `ROS2ActionInterop::FibonacciServerCommands` | 生成Consumerがaccept・cancelを呼ぶ |
| Consumer | `ROS2ActionInterop::FibonacciNotifications` | 生成Providerのfeedback・resultを呼ぶ |

- `service.interface_type=ros2_action_server`
- `service.endpoint=/openrtm_fibonacci`
- `service.action_pair=demo_action`
- 初期化関数：`ROS2FibonacciActionServerTransportInit`
- Providerキー：`ros2_action_server:ROS2ActionInterop::FibonacciNotifications`
- Consumerキー：`ros2_action_server:ROS2ActionInterop::FibonacciServerCommands`

```sh
cmake --build build/action --target FibonacciActionServerDemo --parallel 3
./build/action/FibonacciActionServerDemo "$(realpath build/action/ROS2FibonacciActionServerTransport.so)"
```

別端末で同じROS_DOMAIN_IDを使い、次を実行する。

```sh
ros2 action send_goal /openrtm_fibonacci action_tutorials_interfaces/action/Fibonacci "{order: 8}" --feedback
```

デモ標準入力へ`quit`を渡すと終了する。`FibonacciActionServer.h`の非同期実装はacceptで計算を開始し、
生成Provider経由で通知する。cancelは停止フラグを立て、ワーカーが状態5の結果を返す。
サンプルでは受理拒否の例としてorder=7、中止の例としてorder=6を予約する。通常計算の例にはorder=8を使う。
ゴール範囲は1～46とし、整数オーバーフローを防ぐ。

`ROS2ActionServerDemo`は独立したrclpy ActionClientからデモを検証する。
`ROS2TransportActionServerCoexistence`は同じRTCプロセスでデータ通信を続けながら、
要求・通知・キャンセル・実行中切断・再接続を10回繰り返す。
共通クラスとTraitsの詳細は[Action共通API](../../../src/ext/transport/ROS2Transport/ROS2ActionTransport.md)を参照する。
