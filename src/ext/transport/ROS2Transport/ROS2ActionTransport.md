# ROS 2 Actionアダプター共通処理

`ROS2ActionTransport.h`はActionクライアントの通信・状態管理を共通化するヘッダーである。
ROS2Transportのデータ通信構造は変更せず、選択したFastDDSTransportまたはFastRTPSTransportのDDS参加者を共有する。
rclcpp、RMW、ROSノードは使用しない。C++17とFast CDRが必要となる。

## クラス構成

```mermaid
classDiagram
  class Session~Traits~ {
    send(goal, timeout)
    cancel(id, timeout)
    start(target)
    stop()
  }
  class CommandServant~Traits_Skeleton~ {
    sendGoal(goal)
    cancelGoal(id)
  }
  class Provider~Traits~
  class Consumer~Traits~
  class DDSServiceEndpoint
  class DDSSubscriptionEndpoint
  Provider --> CommandServant : 型付きServantを生成
  CommandServant --> Session : 要求
  Consumer --> Session : RTC通知先を登録
  Session --> DDSServiceEndpoint : 受理・結果取得・キャンセル
  Session --> DDSSubscriptionEndpoint : フィードバック
```

共通SessionはUUID、DDS要求IDの照合、受理・キャンセル応答、結果取得、通知キュー、2つのワーカースレッド、停止・切断時の解放を担当する。
CDRはXCDRv1であり、要求のバッファはペイロードに応じて拡張する。

## 別のActionの追加手順

1. RTC側の要求IDLと通知IDLを定義し、omniidlでスタブを生成する。
2. Action固有の`Traits`と型付きの要求Servantを定義する。
3. `ROS2Action::Provider<Traits>`と`ROS2Action::Consumer<Traits>`をファクトリへ登録する。
4. モジュールをロードし、コネクタプロファイルでAction名と要求・通知のペアを指定する。

`Traits`は次の型・値・関数を公開する。

| メンバー | 契約 |
| --- | --- |
| `Goal` | 要求の型。構造体でもよい |
| `Notifications` | omniORB生成の通知インターフェース型 |
| `Servant` | 要求IDLのオペレーションを実装するServant型 |
| `actionType` | DDS型名の接頭辞。例：`turtlesim::action::dds_::RotateAbsolute_` |
| `validGoal(const Goal&)` | 型固有の妥当性検証。falseはBAD_PARAMとなる |
| `writeGoal(Cdr&, const Goal&)` | UUIDの直後にゴール本体をシリアライズする |
| `readFeedback(Cdr&)` | UUIDの後のフィードバック本体を復号して値を返す |
| `readResult(Cdr&)` | 状態コードの後の結果本体を復号して値を返す |
| `notifyFeedback(target, id, value)` | RTC通知Providerのオペレーションを呼ぶ |
| `notifyResult(target, id, status, value)` | RTC通知Providerへ最終結果を渡す |

フィードバックと結果は異なるC++型でもよい。返す値は通知キューへコピー可能である必要がある。
文字列・配列・入れ子構造はActionのIDLと同じ順序・CDR表現で変換し、長さと値の検証は型固有の処理に実装する。
ROSの生成型から変換コードを自動生成する機能ではない。

要求Servantは`ROS2Action::CommandServant<Traits, POA_要求インターフェース>`を継承し、
コンストラクターを`using Base::Base`で継承する。要求オペレーションから`sendGoal(goal)`、
キャンセルから`cancelGoal(id)`を呼ぶ。共通クラスはUUID文字列の所有権処理と通信例外のCORBA例外への変換も担当する。
`Servant`はProviderのインスタンス化までに完全な型にする。

実装例：
- [Fibonacci](../../../../examples/ServiceTransport/ROS2Action/ROS2FibonacciActionTransport.cpp)：整数列の通知
- [RotateAbsolute](../../../../examples/ServiceTransport/ROS2Action/ROS2RotateAbsoluteActionTransport.cpp)：float32の要求・通知・結果

上記リンクはソースツリー内の例である。実際の配置は`examples/ServiceTransport/ROS2Action`を参照する。

## 設定とライフサイクル

- `service.interface_type=ros2_action`
- `service.endpoint`：`/`から始まるROS Action名
- `service.action_pair`：同じ要求・通知で共有する識別子
- `service.timeout_ms`：探索・応答待ちの上限（既定5000、1～60000）

型ごとにペア識別子とAction名でSessionを共有する。同じ型・ペア・Action名に要求側または通知側を重複登録できない。
接続時に生成し、通知側のactivateでワーカーを開始する。1ペアが同時に保持できるゴールは1つである。
切断時は新規受付を止め、実行中ゴールのキャンセルを要求し、受信・通知ワーカーを終了して自分の端点のみを破棄する。
DDS参加者とデータポートの通信は維持する。切断時のキャンセルは応答待ちをしないため、サーバー側の停止確認には明示的なcancelと結果通知を使う。
RTC通知ハンドラーから同じポートを停止・切断してはならない。通知実装が戻らない場合は切断もその終了を待つ。


## RTCをActionサーバーにする場合

`ServerSession<Traits>`、`ServerProvider<Traits>`、`ServerConsumer<Traits>`を使用する。
RTC側のインターフェースの向きはクライアント構成と逆になる。

```mermaid
sequenceDiagram
  participant ROS as ROS 2 ActionClient
  participant SC as 生成ServerConsumer
  participant RTC as RTC Provider
  participant RC as RTC Consumer
  participant SP as 生成ServerProvider
  ROS->>SC: send_goal(UUID, goal)
  SC->>RTC: accept(UUID, goal)
  RTC-->>SC: 受理・拒否
  SC-->>ROS: 受理応答
  RC->>SP: feedback(UUID, value)
  SP-->>ROS: feedback topic
  ROS->>SC: get_result(UUID)
  Note over SC: 結果が出るまで応答を保留
  RC->>SP: result(UUID, status, value)
  SP-->>ROS: get_result応答
  ROS->>SC: cancel_goal(UUID)
  SC->>RTC: cancel(UUID)
  SC-->>ROS: キャンセル受付応答
```

サーバーTraitsは次を定義する。

| メンバー | 契約 |
| --- | --- |
| `Goal`, `Feedback`, `Result` | ゴール・通知・結果の型。結果は既定構築可能であること |
| `Commands` | RTCが実装する要求インターフェース |
| `Servant` | RTC Consumerが呼ぶ通知Servant |
| `actionType` | 標準ROS DDS Action型の接頭辞 |
| `readGoal(Cdr&)`, `validGoal(goal)` | ゴールの復号と検証 |
| `accept(target, id, goal)` | RTCに受理判断を依頼してboolを返す |
| `cancel(target, id)` | RTCに停止を依頼して受付可否をboolで返す |
| `writeFeedback(Cdr&, value)`, `writeResult(Cdr&, value)` | 型固有部分だけをCDRへ書く |

通知Servantは`ServerNotificationServant<Traits, Skeleton>`を継承し、
`state->publishFeedback(id, value)`または`state->finish(id, status, value)`へ渡す。
終了状態は成功4・キャンセル5・中止6のみを受け付ける。

受付・キャンセルのRTC操作は受信ワーカー上で呼ぶため、長時間の計算は別ワーカーへ委譲して直ちに戻る。
同じコネクタをその操作内から切断しない。受理応答をfalseにする場合は計算を開始しない。
`cancel`のtrueは停止依頼の受付であり、RTC側は計算停止後に状態5の結果を返す。
Actionの実処理と安全な停止はRTC実装の責任である。

共通処理はsend_goal・get_result・cancel_goal、UUID・時刻によるキャンセル対象選択、
フィードバック、TRANSIENT_LOCALのGoalStatusArray、結果待ち応答の保留を提供する。
1ペアにつき実行中ゴールは1件とし、結果は最大128件の有界キャッシュに保持する。永続化や期限保証はない。
保持されていないUUIDの結果はUNKNOWN=0となる。1ゴールの保留中結果要求も最大128件とする。
切断時はRTCへキャンセルを依頼し、保留中の結果要求へABORTED=6と既定値の結果を返して端点を解放する。
切断時のネットワーク切断・相手停止による応答喪失を補償する機能はない。
アプリケーションの計算ワーカーも停止・joinし、古いUUIDの通知を新しい接続へ送らない。
DDS参加者はデータポートと共有し、その通信は切断しない。

実装例は`examples/ServiceTransport/ROS2Action/ROS2FibonacciActionServerTransport.cpp`、
RTC実装例は同ディレクトリの`FibonacciActionServer.h`を参照する。
