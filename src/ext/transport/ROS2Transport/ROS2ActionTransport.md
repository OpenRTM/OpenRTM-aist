# ROS 2 Action共通アダプター

`ROS2ActionTransport.h`はActionの型に依存しないクライアント・サーバー処理を提供する。
FastDDSTransport（DDS 3）またはFastRTPSTransport（DDS 2）の参加者をROS2Transportと共有し、rclcpp・RMW・ROSノードは使用しない。
C++17とFast CDRを使用する。通信バックエンドはホストとアダプターで一致させる。

## 共用するRTCインターフェース

サーバー側・クライアント側で同じ2個のインターフェースを使用する。

| Action | 要求インターフェース | 通知インターフェース |
| --- | --- | --- |
| Fibonacci | `boolean send_goal(long order)`、`boolean cancel()` | `feedback(IntSequence)`、`result(long status, IntSequence)` |
| RotateAbsolute | `boolean rotate(float theta)`、`boolean cancel()` | `feedback(float remaining)`、`result(long status, float delta)` |

UUIDはRTCの引数・返値に含めない。1ペアの実行中処理は1件に制限し、現在の要求と通知を対応付ける。
クライアントでは内部でUUIDを生成し、受信UUIDとDDS要求IDを照合してRTCへ通知する。
サーバーでは受信UUID・時刻・型固有の検証・重複・実行中状態を用いて、アダプター自身が受理・拒否を判断する。
受理後にRTCの共通要求操作を呼ぶ。RTC側の処理開始がfalseまたは例外なら、ROSへABORTED=6と既定値の結果を返す。
この場合、受理済みゴールを拒否に変更しない。

既存のUUID付きIDLから署名が変わるため、omniidlによるスタブ再生成と利用RTC・モジュールの再ビルドが必要となる。
`FibonacciServerCommands`と`RotateServerCommands`は廃止した。通常のCORBAポート間接続方式は変更しない。

## 構成

```mermaid
classDiagram
  class Session~Traits~
  class ServerSession~Traits~
  class CommandServant~Traits_Skeleton~
  class ServerNotificationServant~Traits_Skeleton~
  class Provider~Traits~
  class Consumer~Traits~
  class ServerProvider~Traits~
  class ServerConsumer~Traits~
  Provider --> CommandServant
  CommandServant --> Session
  Consumer --> Session
  ServerProvider --> ServerNotificationServant
  ServerNotificationServant --> ServerSession
  ServerConsumer --> ServerSession
```

### RTCクライアント

RTC Consumerが生成Providerの要求操作を呼ぶ。ROSサーバーから届いた通知は、生成ConsumerがRTC Providerへ渡す。
`service.interface_type=ros2_action`を使用する。

```mermaid
sequenceDiagram
  participant RTC as RTC Consumer
  participant A as クライアントアダプター
  participant ROS as ROS Actionサーバー
  participant N as RTC Provider
  RTC->>A: send_goal(order) / rotate(theta)
  A->>ROS: UUID付きsend_goal
  ROS-->>A: 受理・拒否
  A-->>RTC: boolean
  ROS-->>A: UUID付きfeedback / result
  A->>N: feedback(value) / result(status, value)
```

`Session`はUUID、受理・キャンセル応答、結果要求ID、受信ワーカーとRTC通知キューを管理する。
要求操作は受理時true、不正入力・ROS拒否時falseを返す。
停止中はBAD_INV_ORDER、同時要求・サーバー未発見はTRANSIENT、サービス応答時間切れはTIMEOUT、通信エラーはCOMM_FAILUREとなる。
`cancel()`は現在の内部UUIDについてキャンセル受付を確認する。実際の終了はresultで確認する。

### RTCサーバー

ROSから届いた要求は生成ConsumerがRTC Providerへ渡す。
RTC Consumerが生成Providerの通知操作を呼ぶと、アダプターが内部UUIDを付けてROSへ送信する。
`service.interface_type=ros2_action_server`を使用する。

```mermaid
sequenceDiagram
  participant ROS as ROS ActionClient
  participant A as サーバーアダプター
  participant RTC as RTC Provider
  participant N as RTC Consumer
  ROS->>A: UUID付きsend_goal
  Note over A: 型・UUID・実行中状態から受理判断
  A-->>ROS: 受理・拒否
  A->>RTC: send_goal(order) / rotate(theta)
  RTC-->>A: 処理開始の可否
  N->>A: feedback(value)
  A-->>ROS: 内部UUID付きfeedback
  ROS->>A: get_result(UUID)
  N->>A: result(status, value)
  A-->>ROS: 対応するget_result応答
```

`ServerSession`はsend_goal・get_result・cancel_goal、UUIDと時刻によるキャンセル対象選択、
フィードバック、TRANSIENT_LOCALのGoalStatusArray、保留中結果要求を処理する。
完了結果は最大128件、1ゴールの保留中結果要求は最大128件とする。永続化や保持期限は保証しない。
未保持UUIDの結果はUNKNOWN=0となる。

## 新規ActionのTraits

### クライアントTraits

| メンバー | 契約 |
| --- | --- |
| `Goal` | ゴールのC++型 |
| `Notifications` | RTC通知インターフェース |
| `Servant` | 共通要求IDLを実装するServant |
| `actionType` | DDS Action型の接頭辞 |
| `validGoal(goal)` | 入力検証 |
| `writeGoal(Cdr&, goal)` | UUIDの後のゴール本体を符号化 |
| `readFeedback(Cdr&)`, `readResult(Cdr&)` | 型固有の通知・結果を復号 |
| `notifyFeedback(target, value)` | UUIDを渡さずRTCへ通知 |
| `notifyResult(target, status, value)` | UUIDを渡さずRTCへ結果通知 |

要求Servantは`CommandServant<Traits, Skeleton>`を継承し、`sendGoal(goal)`と`cancelGoal()`へ委譲する。
通知・結果の型はコピー可能である必要がある。配列・文字列の長さ検証はTraits側で行う。

### サーバーTraits

| メンバー | 契約 |
| --- | --- |
| `Goal`, `Feedback`, `Result` | 要求・通知・結果型。Resultは既定構築可能 |
| `Commands` | クライアント側と同じRTC要求インターフェース |
| `Servant` | RTC Consumerが呼ぶ通知Servant |
| `actionType` | DDS Action型の接頭辞 |
| `readGoal(Cdr&)`, `validGoal(goal)` | ゴールの復号・検証。受理判断は共通アダプター内 |
| `start(target, goal)` | UUIDなしのRTC要求操作を呼び処理開始可否を返す |
| `cancel(target)` | UUIDなしでRTC処理を停止する |
| `writeFeedback(Cdr&, value)`, `writeResult(Cdr&, value)` | 型固有部分を符号化 |

通知Servantは`ServerNotificationServant<Traits, Skeleton>`を継承し、
`state->publishFeedback(value)`、`state->finish(status, value)`へ委譲する。
最終状態は成功4、キャンセル5、中止6である。

## 設定・ライフサイクル

- `service.endpoint`：`/`で始まるROS Action名
- `service.action_pair`：同じ要求・通知で共有する識別子
- `service.timeout_ms`：クライアントの探索・サービス応答待ち上限（既定5000、1～60000）。Action実行時間の締切ではない

接続時にアダプターを生成し、activateで受信を開始する。同じ型・ペア・Action名の重複接続を拒否する。
クライアント切断時は新規要求を止め、実行中UUIDのキャンセルを要求し、受信・通知ワーカーの終了を待つ。
サーバー切断時はRTC処理を停止し、保留中結果要求へABORTED=6と既定値を返信して自分の端点だけを解放する。
相手停止・ネットワーク切断時の応答喪失は補償しない。データポートと共有するDDS参加者は維持する。

RTCサーバー実装は処理を非同期ワーカーへ委譲し、終端resultを最後の通知とする。
RTC実装のcancelは処理を停止し通知ワーカーをjoinしてから戻る。これにより停止・再接続後の古い通知の混入を防ぐ。
通知実装や要求操作内から同じポートを停止・切断してはならない。終了しないRTC呼び出しがある場合は切断も待ち続ける。
UUIDなしの契約では、同一ペアで複数ゴールを同時実行しない。

例は`examples/ServiceTransport/ROS2Action`のFibonacci・RotateAbsoluteのクライアント／サーバーを参照する。
