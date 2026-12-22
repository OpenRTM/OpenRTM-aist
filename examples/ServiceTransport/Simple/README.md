# 生成Provider・Consumerの最小実行サンプル

外部ミドルウェアやネームサーバーを使わず、1プロセス内で生成Provider・Consumerの両方を動かす。
既存の`LoopbackServiceTransport.cpp`をアダプターの実装例として再利用し、`SimpleServiceDemo.cpp`から接続・呼び出し・切断を実行する。
RTCコンポーネントの周期実行や登録処理を省略し、実際のCorbaPortとCORBA Servant/Consumerで構成した最小例である。

```mermaid
sequenceDiagram
  participant RC as RTC Consumer
  participant GP as 生成Provider
  participant MW as 模擬ミドルウェア（同一プロセス）
  participant GC as 生成Consumer
  participant RP as RTC Provider
  Note over GC,RP: サーバー側のローカルコネクタ接続でConsumerを生成
  GC->>MW: hello_serviceを登録
  Note over RC,GP: クライアント側のローカルコネクタ接続でProviderを生成
  RC->>GP: echo("OpenRTM")
  GP->>MW: request("hello_service", "OpenRTM")
  MW->>GC: 登録したハンドラーを呼ぶ
  GC->>RP: echo("OpenRTM")
  RP-->>RC: Hello, OpenRTM（同じ経路で戻る）
  Note over RC,RP: 両コネクタの切断で生成物を破棄
```

## 読むファイル

| ファイル・クラス | 内容 |
|---|---|
| `SimpleServiceDemo.cpp` | RTC側のサービス実装、Consumer登録、コネクタ接続、echo呼び出し、切断 |
| `ServiceInterop.idl` | `Interop::EchoService::echo(string)`の定義 |
| `LoopbackServiceTransport.cpp`の`Provider` | `RTC::ServiceProvider`実装。`init()`で`ClientServant`をPOA登録し、`getObject()`でRTC Consumerへ渡す |
| 同ファイルの`ClientServant` | RTC Consumerからのechoを模擬ミドルウェアの`request()`へ転送 |
| 同ファイルの`Consumer` | `RTC::ServiceConsumer`実装。`init()`でRTC Provider参照を取得し、`activate()`で要求ハンドラーを登録 |
| 同ファイルの`request()` | ハンドラーを呼ぶ、同一プロセス限定の模擬ミドルウェア |

`LoopbackServiceTransportInit()`でProvider・Consumerを両ファクトリへ登録する。
`loopback:Interop::EchoService`がファクトリキーになる。

## コネクタ設定

両側のコネクタに同じpropertiesを指定する。

```properties
service.interface_type: loopback
service.endpoint: hello_service
```

それぞれの`ConnectorProfile.ports`を空にして`port.connect(profile)`を呼ぶ。
フレームワークがそのポート自身をコネクタへ登録する。**2つのサービスポート同士をコネクタで結ぶ例ではない。**
生成Consumerが公開する`hello_service`を、生成Providerが模擬ミドルウェア経由で呼ぶ。

RTC側がConsumerのポートを接続すると生成Providerが作られ、RTC側がProviderのポートを接続すると生成Consumerが作られる。
設定を作成しただけでは生成しない。生成Consumerの停止時は受付を解除し、処理中要求を待ってからCORBA参照を解放する。

## ビルドと実行

ServiceTransport機能を含むOpenRTMのCMakeターゲットまたはパッケージを使用する。ライブラリ名・SDKバージョンは本体の検出結果から取得する。

```powershell
$env:PYTHONPATH = "$ORB_ROOT/lib/python"
cmake -S <OpenRTMソース>/examples/ServiceTransport/Simple -B build/simple-service -A x64 `
  -DOPENRTM_SOURCE_DIR=<OpenRTMソース> `
  -DOPENRTM_BUILD_DIR=<OpenRTMビルド> -DORB_ROOT=<omniORBのSDK>
cmake --build build/simple-service --config Release
```

RTC、RTCSkel、omniORBのDLLをPATHへ追加する。直接起動する場合はReleaseフォルダーで次を実行する。

```powershell
.\SimpleServiceDemo.exe .\LoopbackServiceTransport.dll
```

Linuxの場合は`ORB_ROOT`と`-A x64`を省略し、`cmake --build`の`--config Release`も省略する。
実行コマンドは`./SimpleServiceDemo ./LoopbackServiceTransport.so`。

単体テストとサンプルのスモークテスト登録は本体に含めず、`openrtm-test/ServiceTransport`で管理する。ビルド後は上記の実行コマンドでサンプルを直接起動できる。

出力例：

```text
Connected server: generated Consumer registered hello_service
Connected client: generated Provider bound to RTC Consumer
RTC Provider: echo(OpenRTM)
RTC Consumer received: Hello, OpenRTM
Disconnected: generated Provider and Consumer destroyed
```

この模擬ミドルウェアはネットワークを使わないため、別プロセス間では通信しない。
実ミドルウェアへ置き換えるときは、Provider側の`request()`をクライアントAPIへ、Consumer側のハンドラー登録をサーバーAPIへ置き換える。

## 本体側の共通処理

`rtm/ServiceTransportSupport.h`の`RTC::ServiceProviderBase<Servant>`でPOA登録と所有権を管理する。Consumerがあるアダプターは`RTC::ServiceConsumerBase<Interface>`でRTC参照を管理する。通信方式固有の受付停止・処理完了待ちはアダプター側に残す。詳細は`docs/ServiceTransport.md`を参照する。

より単純な例として、外部通信なしのProviderと周期スレッドを持つConsumerを`../Minimal`に追加した。Loopbackの実装と動作は維持している。


ビルド時の本体・omniORB依存情報はCMakeパッケージから取得する。
[本体同時ビルド・別ビルドの共通手順](../../../docs/ServiceTransportBuild.md)を参照する。
