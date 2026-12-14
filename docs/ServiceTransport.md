# サービスポートのミドルウェア相互運用

## 構造

RTCの既存IDL、CORBA Consumer、サービス実装はそのまま使用する。
外部ミドルウェアへの依存と型変換を、動的ロード可能なサービスアダプターに分離する。
ROSに限定せず、要求・応答型のサービスを持つミドルウェアを追加できる。

```
RTC Consumer -> CORBA Stub -> ローカルCORBA Servant -> 外部クライアント -> 外部サービス
外部クライアント -> 外部サーバー -> CORBA Stub -> 既存RTCサービス実装
```

前者を`RTC::ServiceProvider`、後者を`RTC::ServiceConsumer`として実装する。
通常のサービスポート間接続では、どちらのファクトリもオブジェクトを生成しない。
RTCのConsumerが接続先RTCのProviderを直接呼び出す。
接続先ポートを指定せずにアダプターを選択した場合は、RTCのConsumerには生成した
ServiceProviderを接続し、RTCのProviderは生成したServiceConsumerから呼び出す。
`setConsumerInterface()`はServiceProviderFactoryを、`setProviderInterface()`は
ServiceConsumerFactoryを使用する。API名はRTC側、ファクトリ名は生成する側の役割を表す。

通常のCORBA接続は既定値であり、既存の`registerProvider`、`registerConsumer`、
`connect`、`disconnect`の使い方は変わらない。

この変更はソース互換を意図したものであり、既存バイナリとのABI互換は保証しない。
CorbaPortのメンバ構成が変わるため、本体とCorbaPortを使用するコンポーネント・プラグインを
同じヘッダーで再ビルドする必要がある。

## ファクトリへの追加

`rtm/ServiceTransport.h`を使用する。通信方式を`example`、CorbaPortへの登録時の
`type_name`を`Interop::EchoService`とした場合、登録キーは次のようになる。

```cpp
extern "C" void ExampleServiceTransportInit(RTC::Manager*)
{
  RTC::ServiceProviderFactory::instance().addFactory(
    "example:Interop::EchoService",
    coil::Creator<RTC::ServiceProvider, ExampleProvider>,
    coil::Destructor<RTC::ServiceProvider, ExampleProvider>);
  RTC::ServiceConsumerFactory::instance().addFactory(
    "example:Interop::EchoService",
    coil::Creator<RTC::ServiceConsumer, ExampleConsumer>,
    coil::Destructor<RTC::ServiceConsumer, ExampleConsumer>);
}
```

この初期化関数を持つ共有ライブラリを、通常のManagerのモジュールロード機構で読み込む。
`manager.modules.preload`、または`Manager::load()`から登録できる。
型別キー`example:Interop::EchoService`を先に検索し、未登録なら汎用キー`example`を検索する。
汎用アダプターには`service.type_name`と`service.instance_name`も渡される。
一方だけを公開するミドルウェアでは、必要な側のファクトリだけを登録すればよい。

`corba`は従来の接続方式へ戻す予約値である。標準CORBAアダプターも
FactoryInitで登録され、明示的な`service.endpoint`にIOR等を渡すコンシューマーにも使用できる。

## CorbaPortからの選択

既存と同様にサービスを登録した後、ポート初期化時に設定する。

```cpp
port.registerConsumer("echo", "Interop::EchoService", consumer);
coil::Properties options;
options["service.interface_type"] = "example";
options["service.endpoint"] = "middleware-specific-service-address";
port.init(options);
```

`service.endpoint`の書式はアダプターが決める。コアはアドレスやメッセージ形式を解釈しない。
同じポートに複数のインターフェースがある場合、共通設定を役割・インスタンス別に上書きできる。

```text
service.interface_type: corba
service.consumer.echo.interface_type: example
service.consumer.echo.endpoint: remote_echo
service.provider.echo.interface_type: another_middleware
service.provider.echo.endpoint: local_echo
```

`init()`と設定APIは生成条件を保存するだけであり、ファクトリを呼び出さず、Consumerの参照も変更しない。
生成は接続先ポートなしのコネクタを`connect()`したときに行う。

```cpp
RTC::ConnectorProfile connector;
connector.name = "external_service";
connector.connector_id = "";
connector.ports.length(0);  // 接続先ポートなし。connect()が自ポートを1件設定する。
// optionsをコネクタに指定する場合は以下を使う（initの設定より優先）。
NVUtil::copyFromProperties(connector.properties, options);
RTC::ReturnCode_t result = port.connect(connector);
// 成功した場合、connector.connector_idで切断する。
if (result == RTC::RTC_OK) { port.disconnect(connector.connector_id); }
```

呼び出し側で`ports`を1件にして自ポートの参照を設定してもよい。
CORBAのPortService参照経由の`connect()`でも同じ処理を行う。
2件以上のポートを指定した通常の接続では、これらの生成条件を適用せず、従来のCORBA接続を行う。

接続時は、各インターフェースの型別キー、汎用キーの順にファクトリを検索する。
RTC側Consumerには生成したProviderの参照を設定し、RTC側Providerの参照を生成したConsumerに渡す。
ポートが稼働中なら、生成したConsumerの外部受付も接続時に開始する。
停止中のポートに接続した場合は、後の`activateInterfaces()`で受付を開始する。
`deactivateInterfaces()`は受付を停止し、コネクタと生成物は切断まで保持する。

切断は、そのコネクタの外部受付を停止し、実行中要求の終了を待ってから、
RTC側Consumerの参照を接続前の状態（未設定ならnil）へ戻し、生成物をファクトリ経由で破棄する。
`disconnect_all()`とポート破棄時にも後始末を行う。
生成、初期化、型の照合、接続時の受付開始のいずれかが失敗した場合は、接続を失敗として返し、
その接続で生成済みの全オブジェクトを停止・破棄し、参照とコネクタ登録を元に戻す。

複数のサービスインターフェースは同じコネクタで個別に生成する。
Consumerの参照の上書きを防ぐため、ファクトリ接続中のポートへの追加接続と、
従来接続中のポートへのファクトリ接続は拒否する。独立した複数コネクタや併用にはポートを分ける。

## 実行時の変更

呼び出し元を停止してコネクタを切断し、生成条件を変更してから再接続する。

```cpp
port.disconnect(connector.connector_id);
bool changed = port.setConsumerInterface("echo", "Interop::EchoService", "example", options);
// RTC側Providerの生成条件はsetProviderInterface()を使う。
if (changed)
{
  connector.connector_id = "";
  connector.properties.length(0); // 前回のコネクタ設定より、保存した生成条件を使う。
  port.connect(connector);
}
```

接続が残っている場合、未登録インターフェース、空の通信方式の指定は`false`となる。
ファクトリの存在、初期化、CORBAの型は接続時に検証し、失敗は`connect()`の戻り値で通知する。
`getConsumerInterface`、`getProviderInterface`で選択結果を確認できる。
`corba`と空の`service.endpoint`を指定すると、次回は通常のCORBA接続を選択する。

これらは接続設定APIであり、処理中の呼び出しを横取りするホットスワップAPIではない。
登録、初期化、接続・切断、起動・停止、通信方式変更、破棄は呼び出し側で直列化する。
特にConsumerを変更する前は、そのCORBA参照を使うRTCの処理を停止する必要がある。
アダプターの初期化・停止処理から同じポートの設定APIへ再入しない。

## アダプターの所有権と型変換

- Providerは`init()`で外部クライアントと型付きのローカルCORBA Servantを準備する。
  `getObject()`は呼び出し側が所有する複製参照を返す。
- `init()`に渡されるPropertiesへの参照は保持せず、必要な設定値をコピーして保持する。
- Consumerは`init()`で受け取った既存サービスのCORBA参照を複製して保持する。
  外部ミドルウェアのサーバー受付は`activate()`まで開始しない。
- Consumerの`deactivate()`は新規要求を停止し、実行中要求の終了まで待つ。
  CORBA Servantはその後に停止される。
- `shutdown()`は初期化途中の失敗にも対応し、再呼び出し可能・例外を送出しない実装とする。
  デストラクタからも呼ぶ。CorbaPortはファクトリ経由でアダプターを破棄する。
- アダプターを持つポートと処理中の呼び出しをすべて終了してからモジュールをアンロードする。
  ファクトリに登録した関数ポインターも、モジュールのアンロード前に解除する。
- 動的モジュールとホストは同じRTC共有ライブラリを使用し、ファクトリを共有する。
- omniORBの生成Stubをアンロードするモジュール内に含める場合は、
  `OMNI_UNLOADABLE_STUBS`をモジュール全体に定義する。通常のStubが登録するnil参照は
  プロセス終了まで保持されるため、設定せずにDLLをアンロードすると終了時に無効な
  仮想関数を呼び出すことがある。サンプルと動的ロードのテストではこの設定を使用する。
- タイムアウト、キャンセル、例外・エラー応答の対応、IDL型とミドルウェア型の変換は
  各アダプターで定義する。コアに特定ミドルウェアのライブラリはリンクしない。

IDLとミドルウェアの型定義から橋渡しコードを生成する場合も、この2つの基底クラスを実装し、
同じファクトリへ登録する。ミドルウェアごとに型定義と呼び出し規約が異なるため、
この共通層は万能なIDL/メッセージ変換器を提供しない。

## サンプル

`examples/ServiceTransport`には、型変換の実装箇所を示す小さなループバック型要求・応答
ミドルウェアを用意した。ROS等への依存はなく、同一プロセス内で外部サーバー相当の
受付処理とクライアント相当の送信処理を分離している。ネットワーク通信は行わない。
`Interop::EchoService`のIDL Stub/Skeletonはomniidlで生成する。

omniORB版の本体ビルドでは、次の指定で動的モジュールをビルドできる。

```sh
cmake -S . -B build -DBUILD_SERVICE_TRANSPORT_SAMPLE=ON
cmake --build build --target LoopbackServiceTransport
```

モジュール初期化関数は`LoopbackServiceTransportInit`である。
`loopback:Interop::EchoService`と`loopback_alt:Interop::EchoService`が両方のファクトリに登録される。
対になるProviderとConsumerに同じ`service.endpoint`を設定して使用する。
具体的な外部ミドルウェアへ接続するには、このサンプルの要求・応答処理をその
ミドルウェアのクライアント／サーバーAPIと型変換に置き換える。

## ROS 2 AddTwoInts用アダプター

`examples/ServiceTransport/ROS2`に、実際のROS 2 AddTwoIntsクライアント／サーバーへ接続する
Provider・Consumerを用意した。OpenRTM本体と独立した動的モジュールであり、ROS 2の依存は本体へ追加しない。
ビルドと接続設定は[ROS 2 AddTwoIntsサンプル](../examples/ServiceTransport/ROS2/README.md)を参照する。

## アダプター実装の共通基底クラス

`<rtm/ServiceTransportSupport.h>`は外部ミドルウェアに依存しないテンプレート基底クラスを提供する。

| クラス | 本体が処理する内容 | 派生クラスが処理する内容 |
|---|---|---|
| `RTC::ServiceProviderBase<Servant>` | shortcut POAへの登録・解除、Servant所有権、CORBA参照の複製・解放、繰り返し終了 | クライアント作成、型固有Servant、処理中要求の停止・完了待ち |
| `RTC::ServiceConsumerBase<Interface>` | `_narrow`による型検証、RTC参照の保持、deactivate後の参照解放 | 外部受付のactivate/deactivate、型固有のオペレーション転送 |

Provider側の最小形は次のとおり。

```cpp
class Provider : public RTC::ServiceProviderBase<ClientServant>
{
public:
  bool init(const coil::Properties& properties) override
  {
    activateServant(new ClientServant(properties.getProperty("service.endpoint")));
    return true;
  }
};
```

`activateServant()`は渡されたServantの初期参照を引き取る。登録済みなら`BAD_INV_ORDER`で拒否し、渡された新規Servantも解放する。getObject/shutdown/POAメンバーを派生クラスに再実装する必要はない。
外部通信を所有するProviderは、派生デストラクタとshutdownで受付停止・完了待ちを行ってから基底shutdownを呼ぶ。

Consumerは`init()`で共通の`bindTarget(target)`を呼び、要求ハンドラーで`this->target()`から型付きRTC参照を使う。型付きvarが必要なら`this->targetReference()`を使う。どちらも所有権を移さない。
`activate()`と`deactivate()`はミドルウェア側で実装し、派生デストラクタから`this->shutdown()`を呼ぶ。共通shutdownは派生deactivateを呼んでから参照を解放する。基底デストラクタから派生の停止処理を仮想呼び出ししない点に注意する。

基底クラスはヘッダーのみで実装し、既存ServiceProvider/ServiceConsumerの仮想関数とファクトリABIを変更しない。SDK固有のDDS/CAO処理をRTC本体へ持ち込まない。
Loopback、ROS 2、ORiN2の試作をこの基底クラスへ移行した。
