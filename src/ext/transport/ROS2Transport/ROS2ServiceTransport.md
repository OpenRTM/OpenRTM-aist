# ROS 2サービスアダプターの共通API

`ROS2ServiceTransport.h`はROS2Transport拡張が提供する、DDS要求・応答方式のサービス共通ヘッダーである。
IDL固有のコードやサンプルへの依存はない。AddTwoInts、SetBool、Triggerのアダプターが共通利用する。

```cpp
#include <ROS2Transport/ROS2ServiceTransport.h>
```

| クラス | 処理 |
|---|---|
| `ROS2Service::ClientState` | DDS端点の作成、要求送信、要求IDに一致する応答待ち、タイムアウト、処理中要求の完了待ち |
| `ROS2Service::Provider<Traits>` | 外部クライアント状態と型付きCORBA Servantを生成し、RTC Consumerへ渡す |
| `ROS2Service::Consumer<Traits>` | DDS要求の受付スレッドを生成し、RTC Providerを呼び出して応答する |

Traitsは`Interface`（CORBAインターフェース）、`Reference`（そのvar型）、`Servant`、
`requestType`、`responseType`、`invoke(reference, data)`を定義する。
型固有Servantは共有ClientStateを受け取り、要求を符号化して`call()`へ渡し、戻り値を復号する。
`invoke()`は受信要求を復号してRTC Providerを呼び出し、戻り値をDDS応答へ符号化する。

共通Provider/Consumerは、POA・RTC参照管理に本体のServiceTransportSupport.hを使用する。
通信端点はDDSServiceEndpointを通して既存DDS参加者へ追加する。サービス切断時に参加者自体は停止しない。
任意の.srvの自動読込やコード生成は行わない。

## 配置と依存

- ソース：`src/ext/transport/ROS2Transport/ROS2ServiceTransport.h`
- インストール：OpenRTMのincludeディレクトリ配下`rtm/ext/ROS2Transport/ROS2ServiceTransport.h`
- DDS共通ヘッダー：`rtm/ext/DDSServiceEndpoint.h`
- includeパス：OpenRTMのヘッダー群と`rtm/ext`
- リンク：共有RTCと選択したFastDDSTransportまたはFastRTPSTransport、スレッドライブラリ

`find_package(ROS2Transport REQUIRED)`のROS2TRANSPORT_LIBRARIESは、ROS2Transport本体、選択したDDSバックエンド、Threads::Threadsを含む。
符号化・復号にFast CDRを使うアダプターは、別途fastcdrもリンクする。

利用例は`examples/ServiceTransport/ROS2`、単体テストと相互運用検証は別リポジトリ`openrtm-test/ServiceTransport/Adapters/ROS2`に置く。
