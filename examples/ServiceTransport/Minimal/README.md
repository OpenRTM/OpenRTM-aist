# 外部通信を使わない最小Provider・Consumer

Loopbackサンプルは`../Simple`に維持し、このフォルダに独立した最小例を追加した。
ProviderとConsumerは同じサービス型を使うが、相互に接続・通信せず、別々に動く。

```mermaid
flowchart LR
  RC[RTC Consumer] -->|echo| GP[生成Provider]
  GP --> R[その場で文字列を作成して返す]
  T[生成Consumerの周期スレッド] -->|echoを周期呼び出し| RP[RTC Provider]
```

## ファイル

| ファイル | 内容 |
|---|---|
| `MinimalEcho.idl` | `Minimal::EchoService::echo(string)` |
| `LocalEchoProvider.cpp` | 外部通信を行わず`local: `と引数を連結して返す生成Provider |
| `PeriodicEchoConsumer.cpp` | 専用スレッドでRTC Providerのechoへ`tick`を渡す生成Consumer |
| `MinimalServiceTransport.cpp` | 両クラスをファクトリへ登録する初期化関数 |
| `MinimalServiceDemo.cpp` | Providerの呼び出し、Consumerの周期実行、切断を示す実行例 |

POA登録とCORBA参照管理には本体の共通基底クラスを使う。
模擬ミドルウェア、受付レジストリ、DDS、ROS、ORiN2は使用しない。

## 動作

1. モジュールをロードし`MinimalServiceTransportInit()`を呼ぶ。
2. RTC Consumerを登録したポートへ、相手ポートなしのコネクタを接続する。
3. 生成Providerが関連付けられる。`echo("OpenRTM")`は`local: OpenRTM`を返す。
4. 上記を切断する。
5. RTC Providerを登録した別ポートを有効化し、相手ポートなしで接続する。
6. 生成Consumerの周期スレッドが、そのRTC Providerの`echo("tick")`を呼ぶ。
7. 切断時は待機を解除し、実行中のechoが戻るまで待ってスレッドをjoinする。

Providerだけ、Consumerだけでも動作する。デモでは順番に両方を実行する。
RTCの周期実行ループは省略し、CorbaPortとServant/Consumerを直接使う。

コネクタのproperties：

```properties
service.interface_type: minimal
service.interval_ms: 200
```

`service.interval_ms`は生成Consumerの呼び出し周期（1〜60000ms、既定500ms）。生成Providerでは使用しない。
周期はechoの処理終了から次回呼び出しまでの待機時間であり、リアルタイム周期を保証しない。
`service.endpoint`は不要。サービス型は登録した`Minimal::EchoService`を使用する。

同じキー`minimal:Minimal::EchoService`をProvider/Consumerそれぞれのファクトリへ登録する。
RTC Consumer側には生成Provider、RTC Provider側には生成Consumerを関連付ける。

Consumerの`deactivate()`は停止とjoinを行い、再度`activate()`すれば新しいスレッドで再開できる。
`shutdown()`は共通基底クラスがdeactivateを呼んでからRTC参照を解放する。
呼び出したRTCサービス自体が戻らない場合はjoinも待機する。呼び出しの強制中断は実装しない。

## ビルドと実行

ServiceTransport対応のOpenRTMを先にビルドする。

```sh
cmake -S OpenRTM-aist/examples/ServiceTransport/Minimal -B build/minimal-service \
  -DOPENRTM_SOURCE_DIR=/path/to/OpenRTM-aist \
  -DOPENRTM_BUILD_DIR=/path/to/prebuilt-openrtm
cmake --build build/minimal-service --parallel 3
./build/minimal-service/MinimalServiceDemo ./build/minimal-service/MinimalServiceTransport.so
```

Windowsのライブラリ名とSDKバージョンは本体パッケージから取得する。
`ORB_ROOT`とomniidlの`PYTHONPATH`を指定し、Release構成でビルドする。
RTC/RTCSkel/omniORBのDLLをPATHへ追加してから次を実行する。

```powershell
.\MinimalServiceDemo.exe .\MinimalServiceTransport.dll
```

出力例：

```text
Local Provider returned: local: OpenRTM
RTC Provider called: tick
Periodic Consumer received: rtc: tick
RTC Provider called: tick
Periodic Consumer received: rtc: tick
...
Periodic Consumer stopped
```

単体テストのソースと登録は本体に置かず、`openrtm-test/ServiceTransport/Adapters/Minimal`で管理する。


ビルド時の本体・omniORB依存情報はCMakeパッケージから取得する。
[本体同時ビルド・別ビルドの共通手順](../../../docs/ServiceTransportBuild.md)を参照する。
