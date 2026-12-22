# サービスポートのミドルウェア相互運用

本書は、この作業ツリーに実装したサービスアダプター機構の利用・開発手順をまとめる。
対象は、既存RTCのIDLサービスと、サービス要求・応答機能を持つ外部ミドルウェアの相互運用である。
API・設定・図はこの実装に対応し、未変更のOpenRTMリリースに同じAPIがあることを意味しない。

- [構造](#構造)
- [ファクトリへの追加](#ファクトリへの追加)
- [CorbaPortからの選択](#corbaportからの選択)
- [実行時の変更](#実行時の変更)
- [アダプターの所有権と型変換](#アダプターの所有権と型変換)
- [アダプター実装の共通基底クラス](#アダプター実装の共通基底クラス)
- [ファイル構成とクラス図](#ファイル構成とクラス図)
- [新規Provider・Consumerの作成手順](#新規providerconsumerの作成手順)
- [ビルド・ロード・登録の手順](#ビルドロード登録の手順)
- [接続時・切断時の流れ](#接続時切断時の流れ)
- [RTCからオペレーションを呼び出す流れ](#rtcからオペレーションを呼び出す流れ)
- [RTC Providerの実装機能を呼び出す流れ](#rtc-providerの実装機能を呼び出す流れ)
- [複数インターフェースと設定の優先順位](#複数インターフェースと設定の優先順位)
- [実装・運用時の確認事項](#実装運用時の確認事項)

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
`getConsumerInterface(instance_name, type_name)`、`getProviderInterface(instance_name, type_name)`は、
ポート初期設定と設定APIから得られる通信方式を返す。対象が未登録なら空文字、方式未指定なら`corba`を返す。
現在のコネクタpropertiesは参照しないため、接続中のコネクタで上書きした通信方式の確認には使えない。
接続時に指定したpropertiesは、そのコネクタのプロファイルで確認する。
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

ROS 2固有の共通処理は本体拡張の`src/ext/transport/ROS2Transport/ROS2ServiceTransport.h`で提供し、各サービスアダプターから`<ROS2Transport/ROS2ServiceTransport.h>`としてincludeする。サンプル側には型固有の実装だけを置く。


## ファイル構成とクラス図

| ファイル | 役割 |
|---|---|
| [ServiceTransport.h](../src/lib/rtm/ServiceTransport.h) / [ServiceTransport.cpp](../src/lib/rtm/ServiceTransport.cpp) | アダプターの抽象インターフェース、ファクトリ、標準CORBA実装 |
| [ServiceTransportSupport.h](../src/lib/rtm/ServiceTransportSupport.h) | POA・参照管理を共通化するテンプレート基底クラス |
| [CorbaPort.h](../src/lib/rtm/CorbaPort.h) / [CorbaPort.cpp](../src/lib/rtm/CorbaPort.cpp) | 登録済みインターフェースとアダプターの関連付け、接続・切断・起動・停止 |
| [Minimal](../examples/ServiceTransport/Minimal/README.md) | 外部通信を使わないecho Providerと周期実行Consumer |
| [Simple](../examples/ServiceTransport/Simple/README.md) | 模擬ミドルウェアで要求・応答するLoopbackサンプル |
| [ROS2](../examples/ServiceTransport/ROS2/README.md) | AddTwoInts、SetBool、Triggerの型変換と登録 |
| [ROS2ServiceTransport.h](../src/ext/transport/ROS2Transport/ROS2ServiceTransport.h) | ROS 2サービス共通のProvider・Consumer・ClientState |
| [DDSServiceEndpoint.h](../src/ext/transport/DDSServiceEndpoint.h) / [DDSServiceEndpoint.cpp](../src/ext/transport/DDSServiceEndpoint.cpp) | 既存DDSバックエンドを使った要求・応答通信 |
| [ORiN2](../examples/ServiceTransport/ORiN2/README.md) | ロボットアーム共通インターフェースとCAO/ORiN2の橋渡し |

以下の`ExampleProvider`、`ClientServant`、`ExampleConsumer`、`ExampleInterface`は新規アダプターの説明用の名称である。
ファクトリは`coil::GlobalFactory`の別名であり、CorbaPortが接続単位で生成物を所有する。

```mermaid
classDiagram
  class CorbaPort {
    +registerConsumer()
    +registerProvider()
    +setConsumerInterface()
    +setProviderInterface()
    +getConsumerInterface()
    +getProviderInterface()
    +connect()
    +disconnect()
    +activateInterfaces()
    +deactivateInterfaces()
  }
  class ServiceProvider {
    <<interface>>
    +init(properties) bool
    +getObject() CORBA_Object_ptr
    +shutdown() void
  }
  class ServiceConsumer {
    <<interface>>
    +init(target, properties) bool
    +activate() bool
    +deactivate() void
    +shutdown() void
  }
  class ServiceProviderBase {
    <<template Servant>>
    +getObject()
    +shutdown()
    #activateServant(servant)
  }
  class ServiceConsumerBase {
    <<template Interface>>
    +init(target, properties)
    +shutdown()
    #bindTarget(target)
    #target()
    #targetReference()
  }
  class ServiceProviderFactory
  class ServiceConsumerFactory
  class ExampleProvider
  class ClientServant {
    +operation()
  }
  class ExampleConsumer
  class ExampleInterface {
    <<CORBA interface>>
    +operation()
  }
  ServiceProvider <|-- ServiceProviderBase
  ServiceConsumer <|-- ServiceConsumerBase
  ServiceProviderBase <|-- ExampleProvider
  ServiceConsumerBase <|-- ExampleConsumer
  ServiceProviderBase *-- ClientServant : owns
  ServiceConsumerBase --> ExampleInterface : retains typed reference
  CorbaPort ..> ServiceProviderFactory : create and delete
  CorbaPort ..> ServiceConsumerFactory : create and delete
  ServiceProviderFactory ..> ServiceProvider : creates
  ServiceConsumerFactory ..> ServiceConsumer : creates
  CorbaPort *-- ServiceProvider : RTC Consumer side
  CorbaPort *-- ServiceConsumer : RTC Provider side
```

| RTC側に登録した役割 | 生成する側の役割 | 外部ミドルウェアでの役割 |
|---|---|---|
| RTC Consumer（呼び出し元） | ServiceProvider | 外部サービスのクライアント、またはローカル処理 |
| RTC Provider（サービス実装） | ServiceConsumer | 外部サービスのサーバー、または周期呼び出し元 |

Provider/Consumerという名前は、生成アダプターがRTCに対して提供・利用する役割を示す。
生成Providerが外部ミドルウェアではクライアントになる点に注意する。

## 新規Provider・Consumerの作成手順

### 1. IDLと型の対応を決める

RTCで使用するIDL、CorbaPort登録時の`type_name`、外部サービスの要求・応答の対応を定義する。
例えば`Minimal::EchoService`の`echo(string)`に対して、要求を文字列、応答を文字列とする。
CorbaPortの`type_name`とファクトリキーの型名は同じ文字列を使う。
引数・戻り値・例外の変換はアダプターの実装責任であり、ファクトリは変換コードを自動生成しない。

### 2. 生成Providerを実装する

生成Providerは、RTC Consumerから呼ばれる型付きCORBA Servantを用意する。
最小例は次のようになる。`MinimalEcho.hh`はサンプルのIDLからomniidlで生成したヘッダーである。

```cpp
#include <rtm/ServiceTransportSupport.h>
#include "MinimalEcho.hh"
#include <string>

class LocalEcho : public POA_Minimal::EchoService
{
public:
  /*!
   * @if jp
   * @brief RTCからのecho要求に応答する
   * @else
   * @brief Respond to an echo request from the RTC.
   * @endif
   */
  char* echo(const char* value) override
  {
    return CORBA::string_dup((std::string("local: ") + value).c_str());
  }
};

class ExampleProvider : public RTC::ServiceProviderBase<LocalEcho>
{
public:
  /*!
   * @if jp
   * @brief CORBAサービス実装を登録する
   * @else
   * @brief Register the CORBA service implementation.
   * @endif
   */
  bool init(const coil::Properties&) override
  {
    activateServant(new LocalEcho);
    return true;
  }
};
```

外部通信を追加する場合は、`init()`で設定をコピーし、クライアント状態を作成してServantへ渡す。
Servantの`echo()`等から外部APIを呼び、応答をIDLの戻り値へ変換する。
共通基底クラスは`getObject()`とPOAの登録・解除を担当する。omniORBではshortcut POAを使う。

外部通信を保持する派生Providerでは、`shutdown() noexcept`とデストラクタを実装し、
新規呼び出しの停止、実行中呼び出しの完了待ち、基底クラスの`shutdown()`の順で終了する。
最小例のように外部資源を持たない場合は基底実装を使用できる。

### 3. 生成Consumerを実装する

`RTC::ServiceConsumerBase<IDLインターフェース>`から派生し、次を実装する。

| 関数 | 実装する処理 |
|---|---|
| `init(CORBA::Object_ptr, const coil::Properties&)` | 設定をコピーし、`bindTarget(object)`で既存RTC Providerの型を検証して参照を保持する。設定が不要なら基底実装を使える |
| `activate()` | 外部要求ハンドラーの登録、受付開始、または専用スレッドの開始を行う |
| 要求ハンドラー／スレッド関数 | 要求をIDL引数に変換し、`target()->operation(...)`を呼び、戻り値を外部応答へ変換する |
| `deactivate() noexcept` | 新規受付を停止し、処理中の要求やワーカースレッドの終了を待つ。RTC参照は再開用に保持する |
| デストラクタ | `shutdown()`を呼び、派生クラスのメンバーが破棄される前に通信を停止する |

基底クラスの`shutdown()`は派生クラスの`deactivate()`を呼んでからRTC参照を解放する。
`activate()`・`deactivate()`・`shutdown()`は、繰り返し呼び出しや初期化途中の終了に対応させる。
外部APIのコールバックと停止処理の排他はアダプター側に実装する。

完全な実装例は[PeriodicEchoConsumer.cpp](../examples/ServiceTransport/Minimal/PeriodicEchoConsumer.cpp)を参照する。
この例では外部サーバーの代わりに専用スレッドを使い、`target()->echo("tick")`を周期的に呼び出す。
要求ハンドラー型の実装例は[LoopbackServiceTransport.cpp](../examples/ServiceTransport/Simple/LoopbackServiceTransport.cpp)の
ハンドラー登録と停止・完了待ちの構造を参照する。ただしLoopback自体の通信は同一プロセス内に限定される。

## ビルド・ロード・登録の手順

### 1. モジュールの初期化関数を作る

前節で作成したクラスを共有ライブラリ内に置き、Cリンケージで初期化関数をエクスポートする。
以下は`ExampleProvider`と`ExampleConsumer`の定義を参照できる翻訳単位に置く登録コードである。

```cpp
#include <rtm/Manager.h>
#include <rtm/ServiceTransport.h>

#ifdef _WIN32
#define EXAMPLE_SERVICE_EXPORT __declspec(dllexport)
#else
#define EXAMPLE_SERVICE_EXPORT
#endif

/*!
 * @if jp
 * @brief サービスアダプターをファクトリに登録する
 * @else
 * @brief Register the service adapters in their factories.
 * @endif
 */
extern "C" EXAMPLE_SERVICE_EXPORT
void ExampleServiceTransportInit(RTC::Manager*)
{
  const std::string key = "example:Minimal::EchoService";
  RTC::ServiceProviderFactory::instance().addFactory(
    key,
    coil::Creator<RTC::ServiceProvider, ExampleProvider>,
    coil::Destructor<RTC::ServiceProvider, ExampleProvider>);
  RTC::ServiceConsumerFactory::instance().addFactory(
    key,
    coil::Creator<RTC::ServiceConsumer, ExampleConsumer>,
    coil::Destructor<RTC::ServiceConsumer, ExampleConsumer>);
}
```

登録するのは生成関数・破棄関数であり、この時点では接続用のアダプターは生成しない。
片方向だけを実装する場合は必要な側だけを登録する。

### 2. 共有ライブラリをビルドする

IDLからStub/Skeletonを生成し、アダプターと初期化関数を動的モジュールにまとめる。
RTC本体・CORBAライブラリ・使用する外部SDKとリンクする。ホストと同じRTC共有ライブラリを使う。
omniORBの`omniidl -bcxx -Wbshortcut`、Windowsのエクスポート・インポート設定、
`OMNI_UNLOADABLE_STUBS`の指定は[Minimal/CMakeLists.txt](../examples/ServiceTransport/Minimal/CMakeLists.txt)が具体例になる。
サンプルのWindowsライブラリ名は検証環境向けのため、別のSDKでは対応する名前に合わせる。

既存のMinimalサンプルを単独ビルドする例を示す。OpenRTMソースの親ディレクトリで実行する。

```sh
cmake -S OpenRTM-aist/examples/ServiceTransport/Minimal -B build/minimal-service \
  -DOPENRTM_SOURCE_DIR=/path/to/OpenRTM-aist \
  -DOPENRTM_BUILD_DIR=/path/to/built-openrtm
cmake --build build/minimal-service --parallel 3
```

Windowsでは`-A x64 -DORB_ROOT=<omniORBのSDK>`を追加し、ビルド時は`--config Release`を指定する。
詳細は[Minimalの手順](../examples/ServiceTransport/Minimal/README.md)を参照する。

### 3. Managerからロードする

`rtc.conf`でモジュールの検索先とプリロードを指定する。以下はLinuxの例である。

```properties
manager.modules.load_path: ./modules
manager.modules.preload: ExampleServiceTransport.so(ExampleServiceTransportInit)
```

Windowsでは拡張子を`.dll`に置き換える。依存DLLのディレクトリは`PATH`、
Linuxの依存共有ライブラリは適切なRPATHや`LD_LIBRARY_PATH`等で解決できるようにする。
絶対パスを指定する場合はManagerの`manager.modules.abs_path_allowed`の設定にも従う。

実行中のManagerから明示的にロードする場合は次を使う。

```cpp
RTC::ReturnCode_t result = manager->load(
  "ExampleServiceTransport.so", "ExampleServiceTransportInit");
if (result != RTC::RTC_OK)
{
  // 初期化関数の名前、検索パス、依存ライブラリ、Managerのログを確認する。
}
```

`load()`はモジュールをロードして初期化関数を呼ぶ。ロード済みモジュールのファクトリ登録は
RTCを使用するプロセス内で有効であり、別プロセスへ自動的に共有されない。
初期化関数を重複して呼ばない。モジュールは最初のコネクタ接続より前にロードする。

### 4. RTCへサービスを登録し、コネクタを接続する

以下はRTC Consumer側の抜粋である。`port`と`consumer`は呼び出しと切断が終わるまで保持する。
実際のRTCでは、従来どおり`addPort(port)`でコンポーネントへポートを登録する。

```cpp
RTC::CorbaPort port("service");
RTC::CorbaConsumer<Minimal::EchoService> consumer;
port.registerConsumer("echo", "Minimal::EchoService", consumer);

RTC::ConnectorProfile profile;
profile.name = "external_echo";
profile.connector_id = "";
profile.ports.length(0);
coil::Properties options;
options["service.interface_type"] = "example";
options["service.endpoint"] = "remote_echo";
NVUtil::copyFromProperties(profile.properties, options);
if (port.connect(profile) == RTC::RTC_OK)
{
  CORBA::String_var reply = consumer->echo("OpenRTM");
  port.disconnect(profile.connector_id);
}
```

必要なヘッダーは`rtm/CorbaPort.h`、`rtm/CorbaConsumer.h`、`rtm/NVUtil.h`、IDL生成ヘッダーである。
RTC Provider側では`registerProvider("echo", "Minimal::EchoService", servant)`を使い、
同じ方式で相手ポートなしのコネクタを接続する。生成Consumerへ、その`servant`のCORBA参照が渡される。
RTCの起動・停止に応じてポートが有効化・無効化される。CorbaPortを直接使うデモでは
`activateInterfaces()`を明示的に呼び、生成Consumerの受付を開始する。

## 接続時・切断時の流れ

```mermaid
sequenceDiagram
  participant App as RTC・接続操作元
  participant Port as CorbaPort
  participant PF as ServiceProviderFactory
  participant P as 生成Provider
  participant CF as ServiceConsumerFactory
  participant C as 生成Consumer
  App->>Port: connect(profile：接続先なし)
  Note over Port: 登録済みの各インターフェースについて設定を解決
  opt RTC Consumerがアダプターを選択
    Port->>PF: createObject(方式:型名、なければ方式)
    PF-->>Port: Provider
    Port->>P: init(properties)
    Port->>P: getObject()
    P-->>Port: 複製CORBA参照
    Note over Port: RTC Consumerへ参照を設定
  end
  opt RTC Providerがアダプターを選択
    Port->>CF: createObject(方式:型名、なければ方式)
    CF-->>Port: Consumer
    Port->>C: init(既存RTC Provider参照, properties)
    opt ポート有効化済み
      Port->>C: activate()
    end
  end
  Port-->>App: RTC_OK・connector_id
  Note over App,C: ポート停止中に接続したConsumerはactivateInterfaces時に起動
  App->>Port: disconnect(connector_id)
  Port->>C: deactivate()：新規受付停止・完了待ち
  Note over Port: RTC Consumer参照を接続前の状態へ復元
  Port->>P: shutdown()
  Port->>PF: deleteObject(Provider)
  Port->>C: shutdown()
  Port->>CF: deleteObject(Consumer)
  Note over Port,C: 終了処理は該当する生成物にだけ実行・破棄順は保証しない
  Port-->>App: 切断結果
```

接続時の生成・初期化・型検証・受付開始が失敗すると`RTC_ERROR`を返し、生成済み資源を後始末する。
既存接続と競合する場合は`PRECONDITION_NOT_MET`となる。
設定の保存、モジュールのロード、ファクトリへの登録、接続時のインスタンス生成はそれぞれ別の段階である。

## RTCからオペレーションを呼び出す流れ

RTC Consumerは従来のIDLオペレーションを呼ぶ。CorbaPortは接続時に参照を設定する役割を持ち、
オペレーション呼び出しごとの中継処理には入らない。

```mermaid
sequenceDiagram
  participant RTC as RTCの処理
  participant Ref as CorbaConsumer・CORBA参照
  participant Servant as 生成Providerの型付きServant
  participant Client as 外部クライアント状態
  participant MW as 外部サービス
  RTC->>Ref: operation(IDL引数)
  Ref->>Servant: operation(IDL引数)
  Servant->>Client: 引数変換・外部API呼び出し
  Client->>MW: 要求送信
  MW-->>Client: 応答
  Client-->>Servant: 応答データ
  Servant-->>Ref: IDL戻り値に変換
  Ref-->>RTC: 戻り値
```

Minimalでは、Servantの`echo()`が直接文字列を作って返し、外部通信部分は存在しない。
ROS 2 AddTwoIntsの場合は次の関数が対応する。

```text
RTC側 consumer->add(a, b)
  → ClientServant::add(a, b)
  → encode(a, b, true)                 IDL引数をROS互換CDRへ変換
  → ROS2Service::ClientState::call()
      → DDSServiceEndpoint::request()  要求送信
      → DDSServiceEndpoint::take()     対応する応答を待機
  → decode(response, false)           CDR応答を整数へ変換
  → RTCへsumを返す
```

`ClientState`は`ROS2Service::Provider<Traits>::init()`で生成され、Servantと共有する通信状態である。
本体共通の必須クラスではなくROS 2用の共通実装であり、要求・応答の対応付け、待機、停止を担当する。
ROS 2の通信は既存のFastRTPS/FastDDSバックエンドを使う。データポートのROS2Transportの基本構造は維持する。

## RTC Providerの実装機能を呼び出す流れ

外部から要求が届くと、生成ConsumerがIDL引数へ変換し、登録済みRTC Providerを呼び出す。
対象参照は接続時にCorbaPortが`ServiceConsumer::init(target, properties)`へ渡す。
Consumerが別のサービスポートを探索して取得する構造ではない。

```mermaid
sequenceDiagram
  participant External as 外部クライアント
  participant C as 生成Consumerの受付・ワーカー
  participant Target as 保持したRTC Provider参照
  participant Impl as RTCのサービス実装
  External->>C: 外部サービス要求
  Note over C: 要求データをIDL引数へ変換
  C->>Target: operation(IDL引数)
  Target->>Impl: operation(IDL引数)
  Impl-->>Target: 実装の結果
  Target-->>C: IDL戻り値
  Note over C: 外部サービスの応答形式へ変換
  C-->>External: 外部サービス応答
```

ROS 2 AddTwoIntsの場合の関数対応は次のとおり。

```text
ROS 2クライアントが要求送信
  → ROS2Service::Consumer<Traits>のワーカー
      → DDSServiceEndpoint::take()      CDR要求を受信
      → Traits::invoke(targetReference(), data)
          → decode(data, true)         CDRからa, bを取り出す
          → reference->add(a, b)       RTC側の型付きオペレーションを呼ぶ
              → RTC Provider実装のadd(a, b)
          → encode(result, 0, false)   RTCの戻り値をCDR応答へ変換
      → DDSServiceEndpoint::reply()     対応する要求へ応答送信
  → ROS 2クライアントがsumを受信
```

符号化されたCDRバイト列をそのままRTCの`add()`へ渡すわけではない。
RTCには復号したIDL型の値を渡し、戻り値を外部通信用に符号化する。
Minimalの生成Consumerでは、外部受信の代わりに周期スレッドの`run()`が
`target()->echo("tick")`を呼び、RTC Provider実装の`echo()`が実行される。

## 複数インターフェースと設定の優先順位

1つのポートに複数のProvider・Consumerを登録できる。RTC側の役割、`instance_name`、`type_name`で
対象を識別し、選択された各インターフェースに対して別のアダプターを生成する。
生成クラスの選択キーは`interface_type:type_name`であり、`instance_name`は含まない。
同型の複数インターフェースでも、エンドポイント等の設定はインスタンスごとに渡せる。

設定は次の順に重ね、後の値を優先する。

1. ポートの`init(properties)`の設定（共通値に`service.consumer.<instance>.*`等を上書き）。
2. 対象の`setConsumerInterface()`／`setProviderInterface()`で保存した設定。
3. 今回の`ConnectorProfile.properties`（共通値に役割・インスタンス別設定を上書き）。

設定例：

```properties
service.interface_type: corba
service.consumer.echo.interface_type: example
service.consumer.echo.endpoint: remote_echo
service.provider.status.interface_type: another
service.provider.status.endpoint: local_status
```

この例ではRTC Consumerの`echo`へ生成Providerを、RTC Providerの`status`へ生成Consumerを関連付ける。
`service.instance_name`と`service.type_name`はフレームワークが登録情報から設定する。
同じ役割で同じインスタンス名を複数型に使う場合、インスタンス別propertiesは共通になるため、
型ごとに値を変えるには型名も受け取る設定APIを使い、共通コネクタ設定で上書きしないようにする。

通常の複数ポート間CORBA接続ではアダプターを生成しない。
ファクトリ接続と通常接続の混在や、同一ポートへの独立した複数のファクトリ接続は拒否する。
用途ごとに独立したコネクタを持たせる場合はポートを分ける。

## 実装・運用時の確認事項

- 本体、RTC、アダプターを同じServiceTransport対応ヘッダーとRTC共有ライブラリでビルドする。
- RTCからのIDL呼び出し、外部からの呼び出し、通常のCORBAポート間接続をそれぞれ確認する。
- 起動前接続・起動後接続、停止・再開、切断・再接続、初期化失敗後の後始末を確認する。
- 呼び出し中に切断する場合の停止・完了待ちと、アダプター固有のタイムアウト方針を定義する。
  RTCサービスが戻らない場合、Consumerの完了待ちも継続する実装がある。
- オペレーションを使うRTCの処理を停止してから、切断・方式変更・再接続を行う。
- モジュールをアンロードする前に、接続・生成物・実行中呼び出しを終了し、
  両ファクトリの`removeFactory(key)`で登録した生成・破棄関数も解除する。
  コネクタ切断だけではファクトリ登録は解除されない。
- Provider単体、Consumer単体でも利用できる。外部の既存サーバー／クライアントを使う場合、
  OpenRTM側の両アダプターを必ず対で配置する必要はない。

テストのソースと登録は本体サンプルから分離し、作業フォルダの`openrtm-test/ServiceTransport`で管理する。
本書の変更は実装手順・構造の説明であり、個別の環境における試験結果や外部機器の動作保証を示すものではない。


## ROS 2 Actionとの連携

同じサービスポートに要求用Consumerと通知用Providerを登録するAction連携サンプルを追加した。
要求側の生成ProviderからROS 2へゴールを送り、ROSのフィードバックと完了結果は
通知側の生成ConsumerからRTC Providerのオペレーションを呼んで通知する。
接続時に生成し、停止・切断時には通知ワーカーを停止して処理中呼び出しを待つ。

[ROS 2 Actionサンプルの構成・設定・実行手順](../examples/ServiceTransport/ROS2Action/README.md)を参照する。
初期対象はFibonacci Actionであり、Actionクライアントはデータポートと同じDDSバックエンド・参加者を利用し、ROS RMWには依存しない。
既存のDDSによるサービス通信・データポート通信の構造は変更しない。


Action共通処理は[ROS2ActionTransport.h](../src/ext/transport/ROS2Transport/ROS2ActionTransport.h)へ分離した。
[共通APIと追加手順](../src/ext/transport/ROS2Transport/ROS2ActionTransport.md)に従ってTraitsを実装すると、
ゴール管理・キャンセル・通知スレッド・停止処理を再利用できる。Fibonacciに加えてRotateAbsoluteのサンプルを用意した。


RTCをROS 2 Actionサーバーにする逆方向のアダプターも追加した。
`service.interface_type=ros2_action_server`で、生成ConsumerがRTC Providerの実行要求・キャンセル操作を呼び、
RTC Consumerは生成Providerへフィードバック・結果を渡す。
共通の`ServerSession`がゴール状態・結果待ち・DDS要求応答・通知を管理する。
設定とデモは[Actionサンプル](../examples/ServiceTransport/ROS2Action/README.md)を参照する。


ActionのRTCインターフェースは両方向で共通化した。FibonacciはFibonacciCommandsとFibonacciNotifications、
RotateAbsoluteはRotateCommandsとRotateNotificationsを使う。サーバー専用Commandsは不要となった。
UUIDはRTC引数・返値から除き、アダプター内部で生成・照合・保存する。サーバー側のROS受理判断もアダプター内部で行う。
RTCが処理を開始できない場合は、受理済みゴールをABORTEDとして終了する。
1ペアの同時実行は1件に制限し、UUID付きの旧IDLを使うRTCはスタブ再生成・再ビルドが必要となる。
