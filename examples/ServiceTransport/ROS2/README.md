# Fast DDSを使うROS 2 AddTwoIntsサービス相互運用

データポートは従来どおりROS2SerializerとFastDDSTransportを使う。
サービス側にも同じDDS基盤を利用する端点APIを追加した。
`rclcpp::Node`、Client、Service、GenericPublisher、GenericSubscriptionは使用しない。
前の共有ノード試作は作業フォルダの`build/ros2-dds-service-20261212/before-change`へ退避した。

```mermaid
flowchart LR
  D[データポート] --> S[既存ROS2Serializer]
  S --> T[FastDDSTransport]
  C[RTC Consumer] --> P[生成Provider / CORBA Servant]
  P --> E[DDSServiceEndpoint]
  E --> T
  T --> R[外部ROS 2サービス]
  RC[外部ROS 2クライアント] --> T
  T --> E2[DDSServiceEndpoint]
  E2 --> GC[生成Consumer / CORBA Stub]
  GC --> RP[RTC Provider]
```

## 構成

- `src/ext/transport/DDSServiceEndpoint.h/.cpp`：既存DDSマネージャの参加者へ要求・応答端点を追加する共通API。
- `src/ext/transport/FastDDS`：Fast DDS 3系のFastDDSTransportに共通APIを組み込む。
- `src/ext/transport/FastRTPS`：Fast DDS 2系の互換バックエンドにも同じAPIを組み込む。
- `ROS2AddTwoIntsServiceTransport.cpp`：AddTwoInts専用の型変換とProvider・Consumer。
- `AddTwoInts.idl`：CORBA側の`ROS2Interop::AddTwoIntsService::add(a, b)`。

ROS2Transportのデータ送受信処理は変更していない。
3系ビルドでは既存のFastDDS型情報を選択するよう条件分岐とCMake依存指定を修正した。
Nodeを使う追加データ通信方式とROS2NodeRuntimeの試作は取り除いた。

## ビルド

先に既存のFastDDSTransportとROS2Transportをビルドする。Fast DDS 3系を使う場合の例：

```sh
source /opt/ros/jazzy/setup.bash
cmake -S OpenRTM-aist -B build/rtm \
  -DFASTDDS_ENABLE=ON -DFASTRTPS_ENABLE=OFF -DROS2_ENABLE=ON \
  -DCMAKE_PREFIX_PATH=/absolute/path/fastdds3/install
cmake --build build/rtm --target FastDDSTransport ROS2Transport --parallel 3

cmake -S OpenRTM-aist/examples/ServiceTransport/ROS2 -B build/ros2-service \
  -DOPENRTM_SOURCE_DIR=/absolute/path/OpenRTM-aist \
  -DOPENRTM_BUILD_DIR=/absolute/path/build/rtm \
  -DOPENRTM_DDS_BACKEND=FastDDS \
  -DCMAKE_PREFIX_PATH=/absolute/path/fastdds3/install \
  -DROS2_TRANSPORT_LIBRARY=/absolute/path/build/rtm/src/ext/transport/ROS2Transport/ROS2Transport.so \
  -DPython3_EXECUTABLE=/usr/bin/python3
cmake --build build/ros2-service --parallel 3
```

Fast DDS 2系の場合は本体で`FASTRTPS_ENABLE=ON`、`FASTDDS_ENABLE=OFF`を指定し、
サンプルでは`OPENRTM_DDS_BACKEND=FastRTPS`を指定する。
同じプロセスに2系と3系の通信モジュールを混在させず、データ側とサービス側で同じバックエンドを選ぶ。
サービスモジュールはFast CDRと既存DDSモジュールへリンクし、rclcppへはリンクしない。

## 登録と接続

モジュールの初期化関数は`ROS2AddTwoIntsServiceTransportInit(RTC::Manager*)`である。
Provider・Consumerの両ファクトリへ`ros2:ROS2Interop::AddTwoIntsService`を登録する。

```cpp
manager.load("/absolute/path/ROS2AddTwoIntsServiceTransport.so",
             "ROS2AddTwoIntsServiceTransportInit");
// RTCからROSサービスを呼ぶ場合
port.registerConsumer("add", "ROS2Interop::AddTwoIntsService", consumer);
// ROSクライアントからRTCを呼ぶ場合
port.registerProvider("add", "ROS2Interop::AddTwoIntsService", implementation);
```

接続先ポートなしのコネクタで以下の条件を指定する。

```text
service.interface_type: ros2
service.endpoint: /add_two_ints
service.timeout_ms: 5000
```

`service.endpoint`は絶対ROSサービス名である。
タイムアウトは1～60000ミリ秒で、探索と応答待ちを合わせた上限を指定する。
ノードを作らないため、`service.ros2.node.name`等のノード設定は使用しない。

DDSドメインはデータポートと共通のManager設定`fast-dds.domain.id`を使う。
2系では`fast-rtps.domain.id`を使い、未指定の場合は`ROS_DOMAIN_ID`、さらに未設定なら0を使う。
初期化後にドメインを変更せず、最初のモジュール読み込み前に設定する。

## 通信と所有権

ROS 2の`rmw_fastrtps_cpp`に合わせて要求トピック`rq/<service>Request`と
応答トピック`rr/<service>Reply`を使い、GUIDと連番によって要求・応答を対応付ける。
ペイロードはXCDRv1で、AddTwoIntsの引数と戻り値は符号付き64ビット整数である。
同じトピックの複数クライアントへ届く応答は、自分の相関IDに一致するものだけを採用する。

コネクタ接続時にサービス端点を追加し、切断時に実行中の要求を待って自身の端点だけを削除する。
サービスの切断で共有DDS参加者を停止しないため、既存データポートの通信が継続する。
参加者全体の終了はManager終了時に行う。

サービスが見つからない場合は`CORBA::TRANSIENT`、応答期限超過は`CORBA::TIMEOUT`で通知する。
RTC側Providerが例外を返した場合、AddTwoIntsにはエラー欄がないため合計値を捏造せず応答を返さない。
ROS側クライアントでタイムアウトを設定する。

これはDDS端点の相互運用であり、ROSノードの登録やROSグラフへのノード関連付けは行わない。
確認対象のRMWは`rmw_fastrtps_cpp`であり、他のRMWのサービス形式は未検証である。

## 検証

```sh
# 単体テストはopenrtm-test/ServiceTransport/Adaptersで別途構成する
```

- 独立したROS 2標準サーバーとRTC Consumerの通信。
- 独立したrclpyクライアントとRTC Providerの通信。
- 複数クライアントの同時要求と要求IDに対応する応答。
- 負数・32ビットを超える値・int64の最大値と最小値。
- 存在しないサービス、不正設定、RTC例外、停止・再開、切断・再接続。
- 実OutPortとInPortによる双方向データ通信中のサービス接続・切断10回。
- データとサービスが同じDDS参加者を使うことのポインター比較。
- 処理に500msかかる要求の完了を待って切断する間のInPort受信継続。

データQoSはBEST_EFFORTであり、全メッセージの無損失配送を保証する試験ではない。
ROS型情報はアンロード前に試験コードで解除し、正常終了も確認する。
`RTC service failed: BAD_PARAM`は例外経路の確認で意図的に出力する。

## サービス型ごとの処理と共通処理

本体拡張の`src/ext/transport/ROS2Transport/ROS2ServiceTransport.h`は型に依存しない`ClientState`と、Traitsで型を選択する
`Provider<Traits>`、`Consumer<Traits>`を提供する。DDS通信、要求ID照合、タイムアウト、
POA登録、接続・切断時の資源管理は共通である。
型ごとのTraitsはCORBAインターフェース型、Servant、DDS要求・応答型名、
RTC Providerを呼び出す`invoke()`を指定する。
CORBAのオペレーション署名とCDRフィールド変換は型ごとに実装する。
任意の`.srv`を実行時に読み込む自動変換機能ではない。

```mermaid
classDiagram
  class ClientState {
    call(ByteData) ByteData
    stop()
  }
  class Provider~Traits~ {
    init(properties)
    getObject()
    shutdown()
  }
  class Consumer~Traits~ {
    init(target, properties)
    activate()
    deactivate()
    shutdown()
  }
  Provider~Traits~ --> ClientState
  ClientState --> DDSServiceEndpoint
  Consumer~Traits~ --> DDSServiceEndpoint
  Provider~Traits~ ..> Traits
  Consumer~Traits~ ..> Traits
  Traits <|.. AddTwoIntsTraits
  Traits <|.. SetBoolTraits
  Traits <|.. TriggerTraits
```

- `ROS2AddTwoIntsServiceTransport.cpp`：既存のAddTwoInts用変換とServant。従来のモジュール名・初期化関数を維持する。
- `ROS2StandardServiceTransport.cpp`：SetBoolとTrigger用の変換とServant。`ROS2StandardServiceTransportInit`で登録する。
- `StandardServices.idl`：`SetBoolService::set(bool)`と`TriggerService::trigger()`。戻り値は`StatusResponse { success, message }`。
- `openrtm-test/ServiceTransport/Adapters/ROS2`内の`ROS2StandardServicesTests.cpp`、`test_ros2_standard_services.py`：独立したrclpyのクライアント・サーバーとの双方向通信。

定義はROS 2標準の[SetBool.srv](https://github.com/ros2/common_interfaces/blob/jazzy/std_srvs/srv/SetBool.srv)、
[Trigger.srv](https://github.com/ros2/common_interfaces/blob/jazzy/std_srvs/srv/Trigger.srv)に対応する。

同じポートに`bool`、`trigger`の2インターフェースを登録した場合のコネクタ設定例：

```properties
service.interface_type: ros2
service.consumer.bool.endpoint: /robot/set_bool
service.consumer.trigger.endpoint: /robot/trigger
```

RTC ProviderをROSへ公開する場合は`service.consumer`を`service.provider`へ変更する。
ファクトリキーは`ros2:ROS2Interop::SetBoolService`、`ros2:ROS2Interop::TriggerService`である。
標準サービス用のテストはfalse/true、UTF-8メッセージ、空要求、同じポートの複数インターフェース、
接続・切断3回を双方向で確認する。データポートの通信経路は変更していない。

## 本体側の共通処理

`rtm/ServiceTransportSupport.h`の`RTC::ServiceProviderBase<Servant>`でPOA登録と所有権を管理する。Consumerがあるアダプターは`RTC::ServiceConsumerBase<Interface>`でRTC参照を管理する。通信方式固有の受付停止・処理完了待ちはアダプター側に残す。詳細は`docs/ServiceTransport.md`を参照する。

ROS 2の検証プログラム、Pythonドライバー、CTest登録はすべて`openrtm-test/ServiceTransport/Adapters/ROS2`へ分離した。本体のCMakeはアダプターのみを生成する。

## 共通ヘッダーの利用

ROS 2サービス共通処理はサンプルから本体のROS2Transport拡張へ移動した。
各アダプターでは次のようにincludeする。

```cpp
#include <ROS2Transport/ROS2ServiceTransport.h>
```

ソースツリーで使う場合は`src/ext/transport`をincludeパスへ追加する。
インストール時は既存のROS2Transportヘッダーと同じ`rtm/ext/ROS2Transport`へ配置する。
依存する`DDSServiceEndpoint.h`は`rtm/ext`にも配置する。
サービス型ごとのIDL、Servant、符号化・復号、Traitsは各アダプターに実装する。

CMakeでインストール済み拡張を使う場合は、OpenRTMとROS2Transportの検索パスを設定したうえで
`find_package(ROS2Transport REQUIRED)`を実行する。
`OPENRTM_INCLUDE_DIRS`と`ROS2TRANSPORT_INCLUDE_DIRS`をincludeパスへ追加し、
`OPENRTM_LIBRARIES`と`ROS2TRANSPORT_LIBRARIES`をリンクする。
ROS2TRANSPORT_LIBRARIESには選択したDDSバックエンドとThreads::Threadsも含める。


ビルド時の本体・omniORB依存情報はCMakeパッケージから取得する。
[本体同時ビルド・別ビルドの共通手順](../../../docs/ServiceTransportBuild.md)を参照する。
