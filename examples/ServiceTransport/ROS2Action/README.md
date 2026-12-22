# ROS 2 Actionとサービスポートの相互運用

FibonacciとRotateAbsoluteについて、RTCクライアント／ROSサーバーと、RTCサーバー／ROSクライアントの両構成を提供する。
同じActionでは、両構成で同一の要求・通知IDLを使用する。
UUIDの生成・照合・保存とROSゴールの受理判断はアダプター内部で行い、RTCには公開しない。

## RTCインターフェース

| Action | 要求 | 通知 |
| --- | --- | --- |
| Fibonacci | `boolean send_goal(long order)`、`boolean cancel()` | `feedback(IntSequence partial_sequence)`、`result(long status, IntSequence values)` |
| RotateAbsolute | `boolean rotate(float theta)`、`boolean cancel()` | `feedback(float remaining)`、`result(long status, float delta)` |

要求インターフェースは`FibonacciCommands`または`RotateCommands`、通知は`FibonacciNotifications`または`RotateNotifications`である。
同じIDLを使うため、RTCの役割に応じてProviderとConsumerの登録方向を選ぶ。

| RTCの役割 | RTC Providerへ登録 | RTC Consumerへ登録 |
| --- | --- | --- |
| クライアント | 通知インターフェース | 要求インターフェース |
| サーバー | 要求インターフェース | 通知インターフェース |

1ペアで実行できる処理は1件とする。途中経過と結果は現在の処理に対応し、終了通知以降は同じ処理から通知しない。
状態はSUCCEEDED=4、CANCELED=5、ABORTED=6である。

従来のUUID付き要求・通知IDLから変更したため、スタブ再生成と利用RTC・アダプターの再ビルドが必要となる。
`FibonacciServerCommands`と`RotateServerCommands`は削除した。

## 通信の構成

```mermaid
flowchart LR
  RC[RTC Consumer: 共通要求] --> CP[生成Provider]
  CP --> RS[ROS Actionサーバー]
  RS --> CC[生成Consumer]
  CC --> RN[RTC Provider: 共通通知]
```

```mermaid
flowchart LR
  ROS[ROS ActionClient] --> SC[生成Consumer]
  SC --> RP[RTC Provider: 共通要求]
  NC[RTC Consumer: 共通通知] --> SP[生成Provider]
  SP --> ROS
```

両方向とも既存のDDSバックエンドと参加者を共有する。データ通信は引き続きROS2TransportとFastDDSTransportまたはFastRTPSTransportを使用する。
ROSクライアントライブラリ、RMW、ROSノードはRTCプロセスへ追加しない。

## モジュールと設定

| Action | RTCの役割 | モジュール | 初期化関数 |
| --- | --- | --- | --- |
| Fibonacci | クライアント | `ROS2FibonacciActionTransport` | `ROS2FibonacciActionTransportInit` |
| Fibonacci | サーバー | `ROS2FibonacciActionServerTransport` | `ROS2FibonacciActionServerTransportInit` |
| RotateAbsolute | クライアント | `ROS2RotateAbsoluteActionTransport` | `ROS2RotateAbsoluteActionTransportInit` |
| RotateAbsolute | サーバー | `ROS2RotateAbsoluteActionServerTransport` | `ROS2RotateAbsoluteActionServerTransportInit` |

共通設定：

- クライアントは`service.interface_type=ros2_action`
- サーバーは`service.interface_type=ros2_action_server`
- `service.endpoint`：Fibonacciデモは`/openrtm_fibonacci`、RotateAbsoluteデモは`/openrtm_rotate_absolute`
- `service.action_pair`：要求と通知で共有する識別子。デモでは`demo_action`、クライアントRotateデモは`demo_rotation`
- `service.timeout_ms`：クライアントの探索・応答待ち時間。既定5000、1～60000

ファクトリのキーは`interface_type:IDL型名`である。
クライアント構成では要求型が生成Provider、通知型が生成Consumerとなり、サーバー構成では逆になる。
例：FibonacciサーバーはProviderキー`ros2_action_server:ROS2ActionInterop::FibonacciNotifications`、
Consumerキー`ros2_action_server:ROS2ActionInterop::FibonacciCommands`を使う。
接続先ポートを指定しないコネクタの接続時に生成し、切断時に停止・破棄する。

## ビルドとデモ

ServiceTransport対応OpenRTM、DDS通信モジュール、Fast CDR、omniORBの開発環境を用意する。
アダプターのビルドにROS Action生成C++ヘッダーは不要である。
独立したROSプロセスにはFibonacci・turtlesim/RotateAbsolute型を用意する。

```sh
cmake -S OpenRTM-aist/examples/ServiceTransport/ROS2Action -B build/action \
  -DOPENRTM_SOURCE_DIR=/path/to/OpenRTM-aist \
  -DOPENRTM_BUILD_DIR=/path/to/built-openrtm \
  -DOPENRTM_DDS_BACKEND=FastDDS \
  -DCMAKE_PREFIX_PATH=/path/to/fastdds3/install
cmake --build build/action --target FibonacciActionDemo FibonacciActionServerDemo RotateAbsoluteActionDemo RotateAbsoluteActionServerDemo --parallel 3
```

DDS 2版では`OPENRTM_DDS_BACKEND=FastRTPS`と対応する本体ビルド・ライブラリを指定する。
Windowsの通常CMakeビルドは[Windows CMake手順](../../../docs/WindowsCMake.md)を参照する。
ライブラリ検索パスとROS_DOMAIN_IDをRTC・ROS双方へ設定する。

RTCクライアント例（別プロセスにROSサーバーが必要）：

```sh
./build/action/FibonacciActionDemo "$(realpath build/action/ROS2FibonacciActionTransport.so)"
./build/action/RotateAbsoluteActionDemo "$(realpath build/action/ROS2RotateAbsoluteActionTransport.so)"
```

RTCサーバー例：

```sh
./build/action/FibonacciActionServerDemo "$(realpath build/action/ROS2FibonacciActionServerTransport.so)"
# 別端末
ros2 action send_goal /openrtm_fibonacci action_tutorials_interfaces/action/Fibonacci "{order: 8}" --feedback
```

```sh
./build/action/RotateAbsoluteActionServerDemo "$(realpath build/action/ROS2RotateAbsoluteActionServerTransport.so)"
# 別端末
ros2 action send_goal /openrtm_rotate_absolute turtlesim/action/RotateAbsolute "{theta: 1.25}" --feedback
```

サーバーデモは標準入力の`quit`で終了する。

## 受理・実行・終了

クライアントの要求操作はROS側受理時にtrue、型検証エラー・ROS拒否時にfalseを返す。
サーバーは型検証、UUID重複、実行中ゴールの有無から内部で受理するか判断する。
受理後に同じ要求操作をRTCへ渡す。RTCがfalseや例外を返す場合は、開始失敗として受理済みゴールをABORTEDで終了する。
RTCの返値をROSの受理判断に使わない。

サンプルのFibonacciは次数1～46、RotateAbsoluteは有限値を扱う。
RTCサンプルは開始失敗の例として値7でfalse、中止の例として値6でABORTEDの結果を返す。
回転サンプルは各ゴールの初期角度を0と仮定した模擬計算であり、実機やturtlesim GUIは操作しない。

RTCサーバー実装のcancelは計算を停止して通知ワーカーをjoinしてから戻る。
切断時もこの操作を使い、次の接続へ古い通知を渡さない。通知内や要求処理内で同じポートを停止・切断しない。
クライアントのcancelはROS側受付までを待ち、実際の終了はresultで確認する。
サーバー切断時は保留中の結果要求へABORTEDと既定値の結果を返す。ネットワーク障害時の配送は保証しない。

## 共通化とテスト

共通クラス、Traits、制約は[ROS2ActionTransport共通API](../../../src/ext/transport/ROS2Transport/ROS2ActionTransport.md)を参照する。
クライアント・サーバーで型固有部分だけを各モジュールに定義する。

テストは`openrtm-test/ServiceTransport/Adapters/ROS2Action`へ分離する。
`SERVICE_TRANSPORT_TEST_ROS2_ACTION=ON`、`OPENRTM_USE_PREBUILT_RTC=ON`、本体ビルド先を指定する。
共存テストには`ROS2_TRANSPORT_LIBRARY`も指定する。
Fibonacci・RotateAbsoluteの両方向で実ROSプロセスとの要求・通知・キャンセルを検証し、各方向でデータ通信中に10回の接続・切断を行う。
RTC側の試験ログにある連番はテストの操作を区別するための値であり、ROS UUIDではない。
データのQoSはBEST_EFFORTであり、全件到達・リアルタイム性・実機停止を保証する試験ではない。


ビルド時の本体・omniORB依存情報はCMakeパッケージから取得する。
[本体同時ビルド・別ビルドの共通手順](../../../docs/ServiceTransportBuild.md)を参照する。
