// -*- C++ -*-
/*!
 * @file ROS2ActionTransport.h
 * @if jp
 * @brief DDSバックエンドを共有する型非依存のROS 2 Actionアダプター
 * @else
 * @brief Type-independent ROS 2 action adapters sharing the DDS backend.
 * @endif
 */
#ifndef RTC_ROS2ACTIONTRANSPORT_H
#define RTC_ROS2ACTIONTRANSPORT_H
#include <rtm/ServiceTransportSupport.h>
#include <DDSServiceEndpoint.h>
#include <fastcdr/Cdr.h>
#include <fastcdr/FastBuffer.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

/*!
 * @if jp
 * @brief ROS 2 Actionの型非依存通信処理を提供する名前空間
 * @else
 * @brief Namespace providing type-independent ROS 2 action transport support.
 * @endif
 */
namespace ROS2Action
{
/*!
 * @if jp
 * @brief ROS 2ゴールの128ビット識別子
 * @else
 * @brief 128-bit identifier of a ROS 2 goal.
 * @endif
 */
using UUID = std::array<std::uint8_t, 16>;
/*!
 * @if jp
 * @brief ゴールIDを16進文字列へ変換する
 * @else
 * @brief Convert a goal identifier to hexadecimal text.
 * @endif
 */
inline std::string goalId(const UUID& id)
{
  std::ostringstream out;
  for (auto byte : id) { out << std::hex << std::setw(2) << std::setfill('0') << unsigned(byte); }
  return out.str();
}
/*!
 * @if jp
 * @brief 要求ごとに新しいUUIDを生成する
 * @else
 * @brief Generate a fresh UUID for each goal.
 * @endif
 */
inline UUID newGoalId()
{
  UUID id{};
  std::random_device random;
  for (auto& byte : id) { byte = static_cast<std::uint8_t>(random()); }
  id[6] = (id[6] & 0x0f) | 0x40;
  id[8] = (id[8] & 0x3f) | 0x80;
  return id;
}
/*!
 * @if jp
 * @brief 型固有のCDR本体を可変長バッファへ書く
 * @else
 * @brief Write a CDR payload into a growable buffer.
 * @endif
 */
template<class Write>
RTC::ByteData payload(Write write)
{
  eprosima::fastcdr::FastBuffer buffer;
  eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::LITTLE_ENDIANNESS, eprosima::fastcdr::CdrVersion::XCDRv1);
  cdr.serialize_encapsulation(); write(cdr);
  const auto length = cdr.get_serialized_data_length();
  if (length > (std::numeric_limits<unsigned long>::max)()) { throw CORBA::MARSHAL(); }
  RTC::ByteData data;
  data.writeData(reinterpret_cast<const unsigned char*>(buffer.getBuffer()), static_cast<unsigned long>(length));
  return data;
}
/*!
 * @if jp
 * @brief Action型に依存しないサービス要求の種類
 * @else
 * @brief Kinds of action-type-independent service requests.
 * @endif
 */
enum class Request { Result, Cancel };
/*!
 * @if jp
 * @brief UUIDと型固有のペイロードを可変長CDRへ符号化する
 * @else
 * @brief Encode a UUID and a type-specific payload into growable CDR.
 * @endif
 */
template<class Write>
RTC::ByteData encode(const UUID& id, Write write)
{
  eprosima::fastcdr::FastBuffer buffer;
  eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::LITTLE_ENDIANNESS,
    eprosima::fastcdr::CdrVersion::XCDRv1);
  cdr.serialize_encapsulation();
  cdr.serialize_array(id.data(), id.size());
  write(cdr);
  RTC::ByteData data;
  const auto length = cdr.get_serialized_data_length();
  if (length > (std::numeric_limits<unsigned long>::max)()) { throw CORBA::MARSHAL(); }
  data.writeData(reinterpret_cast<const unsigned char*>(buffer.getBuffer()), static_cast<unsigned long>(length));
  return data;
}
/*!
 * @if jp
 * @brief Action型に依存しない結果取得・キャンセル要求を符号化する
 * @else
 * @brief Encode type-independent get-result and cancel requests.
 * @endif
 */
inline RTC::ByteData encode(Request kind, const UUID& id)
{
  return encode(id, [kind](eprosima::fastcdr::Cdr& cdr) {
    if (kind == Request::Cancel) { cdr << std::int32_t(0) << std::uint32_t(0); }
  });
}
/*!
 * @if jp
 * @brief CDR応答と通知を復号する
 * @else
 * @brief Decode CDR replies and notifications.
 * @endif
 */
struct Decoder
{
  eprosima::fastcdr::FastBuffer buffer;
  eprosima::fastcdr::Cdr cdr;
  /*!
   * @if jp
   * @brief 受信CDRのエンディアン情報を読み取る
   * @else
   * @brief Read the received CDR encapsulation and endianness.
   * @endif
   */
  explicit Decoder(const RTC::ByteData& data)
    : buffer(reinterpret_cast<char*>(data.getBuffer()), data.getDataLength()),
      cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN, eprosima::fastcdr::CdrVersion::XCDRv1)
  { cdr.read_encapsulation(); }
  /*!
   * @if jp
   * @brief UUIDを復号する
   * @else
   * @brief Decode a UUID.
   * @endif
   */
  UUID uuid() { UUID id{}; cdr.deserialize_array(id.data(), id.size()); return id; }

};

/*!
 * @if jp
 * @brief データポートと同じDDS参加者を使うAction要求・通知の状態
 * @else
 * @brief Action command and notification state using the data-port DDS participant.
 * @endif
 */
template<class Traits>
class Session
{
  /*!
   * @if jp
   * @brief 要求IDと進行状態を保持するクライアント側ゴール
   * @else
   * @brief Client goal retaining request identity and progress state.
   * @endif
   */
  struct Pending
  {
    UUID uuid{};
    RTC::DDSServiceIdentity resultIdentity;
    bool live{true}, done{false}, resultRequested{false};
  };
  using NotificationInterface = typename Traits::Notifications;
  using NotificationPtr = typename NotificationInterface::_ptr_type;
  using NotificationVar = typename NotificationInterface::_var_type;
  using Notification = std::function<void(NotificationPtr)>;
  RTC::DDSServiceEndpoint goals, results, cancellations;
  RTC::DDSSubscriptionEndpoint feedback;
  std::thread receiver, notifier;
  std::mutex commandMutex, mutex;
  std::condition_variable changed;
  NotificationVar target;
  std::deque<Notification> notifications;
  std::shared_ptr<Pending> pending;
  std::atomic<bool> accepting{false};
  bool commandClaimed{false}, notificationClaimed{false};
public:
  /*!
   * @if jp
   * @brief 既存DDS参加者へActionのサービス端点と通知Readerを作る
   * @else
   * @brief Add action service endpoints and a feedback reader to the existing DDS participant.
   * @endif
   */
  explicit Session(const std::string& name)
    : goals(false, name + "/_action/send_goal", std::string(Traits::actionType) + "SendGoal_Request_", std::string(Traits::actionType) + "SendGoal_Response_"),
      results(false, name + "/_action/get_result", std::string(Traits::actionType) + "GetResult_Request_", std::string(Traits::actionType) + "GetResult_Response_"),
      cancellations(false, name + "/_action/cancel_goal", "action_msgs::srv::dds_::CancelGoal_Request_", "action_msgs::srv::dds_::CancelGoal_Response_"),
      feedback("rt" + name + "/_action/feedback", std::string(Traits::actionType) + "FeedbackMessage_") {}
  /*!
   * @if jp
   * @brief 自分のワーカーと端点だけを終了する
   * @else
   * @brief Stop only this session's workers and endpoints.
   * @endif
   */
  ~Session() { stop(); }
  /*!
   * @if jp
   * @brief 同じペア識別子の重複利用を防止する
   * @else
   * @brief Prevent duplicate claims on the same pair identifier.
   * @endif
   */
  bool claim(bool command)
  {
    std::lock_guard<std::mutex> guard(mutex);
    auto& claimed = command ? commandClaimed : notificationClaimed;
    if (claimed) { return false; }
    claimed = true;
    return true;
  }
  /*!
   * @if jp
   * @brief DDSの受信とRTC通知を別々のワーカーで開始する
   * @else
   * @brief Start DDS reception and RTC notifications on separate workers.
   * @endif
   */
  bool start(NotificationPtr object)
  {
    std::lock_guard<std::mutex> serial(commandMutex);
    {
      std::lock_guard<std::mutex> guard(mutex);
      if (accepting.load()) { return false; }
      target = NotificationInterface::_duplicate(object);
      accepting.store(true);
    }
    try
    {
      notifier = std::thread([this] { dispatch(); });
      receiver = std::thread([this] { receive(); });
    }
    catch (...)
    {
      accepting.store(false);
      changed.notify_all();
      if (notifier.joinable()) { notifier.join(); }
      throw;
    }
    return true;
  }
  /*!
   * @if jp
   * @brief ゴール受理を待ち、結果の非同期受信を準備する
   * @else
   * @brief Wait for goal acceptance and prepare asynchronous result reception.
   * @endif
   */
  std::string send(const typename Traits::Goal& goal, std::chrono::milliseconds timeout)
  {
    if (!Traits::validGoal(goal)) { throw CORBA::BAD_PARAM(); }
    std::lock_guard<std::mutex> serial(commandMutex);
    auto current = std::make_shared<Pending>();
    current->uuid = newGoalId();
    {
      std::lock_guard<std::mutex> guard(mutex);
      if (!accepting.load()) { throw CORBA::BAD_INV_ORDER(); }
      if (pending && !pending->done) { throw CORBA::TRANSIENT(); }
      pending = current;
    }
    bool submitted = false;
    try
    {
      // Discover all service peers before submitting a goal.
      if (!results.waitMatched(timeout) || !cancellations.waitMatched(timeout)) { throw CORBA::TRANSIENT(); }
      submitted = true;
      auto response = call(goals, encode(current->uuid, [&goal](eprosima::fastcdr::Cdr& cdr) { Traits::writeGoal(cdr, goal); }), timeout);
      Decoder decoded(response);
      bool accepted = false;
      decoded.cdr >> accepted;
      if (!accepted) { submitted = false; throw CORBA::BAD_PARAM(); }
      auto request = encode(Request::Result, current->uuid);
      RTC::DDSServiceIdentity identity;
      {
        std::lock_guard<std::mutex> guard(mutex);
        if (!results.request(request, identity)) { throw CORBA::COMM_FAILURE(); }
        current->resultIdentity = identity;
        current->resultRequested = true;
      }
      return goalId(current->uuid);
    }
    catch (...)
    {
      { std::lock_guard<std::mutex> guard(mutex); current->live = false; current->done = true; }
      if (submitted) { cancelBestEffort(current->uuid); }
      throw;
    }
  }
  /*!
   * @if jp
   * @brief 指定したゴールのキャンセル受付を確認する
   * @else
   * @brief Confirm cancellation acceptance for the specified goal.
   * @endif
   */
  bool cancel(std::chrono::milliseconds timeout)
  {
    std::lock_guard<std::mutex> serial(commandMutex);
    UUID uuid;
    {
      std::lock_guard<std::mutex> guard(mutex);
      if (!accepting.load() || !pending || pending->done) { return false; }
      uuid = pending->uuid;
    }
    auto data = call(cancellations, encode(Request::Cancel, uuid), timeout);
    Decoder decoded(data);
    std::int8_t code = 0;
    std::uint32_t length = 0;
    decoded.cdr >> code >> length;
    if (length > 1024) { throw CORBA::MARSHAL(); }
    bool found = false;
    for (std::uint32_t i = 0; i < length; ++i)
    {
      if (decoded.uuid() == uuid) { found = true; }
      std::int32_t sec; std::uint32_t nsec;
      decoded.cdr >> sec >> nsec;
    }
    return code == 0 && found;
  }
  /*!
   * @if jp
   * @brief 受付停止後に受信とRTC通知の終了を待つ
   * @else
   * @brief Stop reception and drain the active RTC notification.
   * @endif
   */
  void stop() noexcept
  {
    std::unique_lock<std::mutex> serial(commandMutex);
    std::shared_ptr<Pending> active;
    bool cancelActive = false;
    {
      std::lock_guard<std::mutex> guard(mutex);
      accepting.store(false);
      notifications.clear();
      active = pending;
      if (active) { active->live = false; cancelActive = !active->done; }
    }
    if (cancelActive) { cancelBestEffort(active->uuid); }
    changed.notify_all();
    if (receiver.joinable()) { receiver.join(); }
    serial.unlock();
    if (notifier.joinable()) { notifier.join(); }
    std::lock_guard<std::mutex> guard(mutex);
    target = NotificationInterface::_nil();
    pending.reset();
  }
private:
  /*!
   * @if jp
   * @brief DDS要求IDが一致する応答を期限付きで取得する
   * @else
   * @brief Obtain a matching DDS reply within the timeout.
   * @endif
   */
  RTC::ByteData call(RTC::DDSServiceEndpoint& endpoint, RTC::ByteData data, std::chrono::milliseconds timeout)
  {
    if (!endpoint.waitMatched(timeout)) { throw CORBA::TRANSIENT(); }
    RTC::DDSServiceIdentity request, response;
    if (!endpoint.request(data, request)) { throw CORBA::COMM_FAILURE(); }
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < end)
    {
      if (endpoint.take(data, response, std::chrono::milliseconds(5)) && response == request) { return data; }
    }
    throw CORBA::TIMEOUT();
  }
  /*!
   * @if jp
   * @brief 切断時や時間切れ時に応答を待たずキャンセルを要求する
   * @else
   * @brief Request cancellation without waiting during disconnect or timeout cleanup.
   * @endif
   */
  void cancelBestEffort(const UUID& uuid) noexcept
  {
    try { auto data = encode(Request::Cancel, uuid); RTC::DDSServiceIdentity id; cancellations.request(data, id); }
    catch (...) {}
  }
  /*!
   * @if jp
   * @brief DDS受信とRTC実装の呼び出しを通知キューで分離する
   * @else
   * @brief Separate DDS reception from RTC calls using a notification queue.
   * @endif
   */
  void enqueue(Notification notification)
  {
    std::lock_guard<std::mutex> guard(mutex);
    if (!accepting.load()) { return; }
    notifications.push_back(std::move(notification));
    changed.notify_one();
  }
  /*!
   * @if jp
   * @brief UUIDと要求IDを照合してフィードバックと最終結果を受信する
   * @else
   * @brief Receive feedback and results while matching UUIDs and request identities.
   * @endif
   */
  void receive() noexcept
  {
    while (accepting.load())
    {
      try
      {
        RTC::ByteData data;
        if (feedback.take(data, std::chrono::milliseconds(0)))
        {
          Decoder decoded(data);
          const auto uuid = decoded.uuid();
          auto values = Traits::readFeedback(decoded.cdr);
          bool valid;
          { std::lock_guard<std::mutex> guard(mutex); valid = pending && pending->live && !pending->done && pending->uuid == uuid; }
          if (valid) { enqueue([values](auto object) { Traits::notifyFeedback(object, values); }); }
        }
        RTC::DDSServiceIdentity identity;
        if (results.take(data, identity, std::chrono::milliseconds(0)))
        {
          std::shared_ptr<Pending> current;
          {
            std::lock_guard<std::mutex> guard(mutex);
            if (pending && pending->live && pending->resultRequested && identity == pending->resultIdentity) { current = pending; }
          }
          if (current)
          {
            Decoder decoded(data);
            std::int8_t status = 0;
            decoded.cdr >> status;
            auto values = Traits::readResult(decoded.cdr);
            enqueue([this, current, values, status](auto object) {
              { std::lock_guard<std::mutex> guard(mutex); current->done = true; }
              Traits::notifyResult(object, status, values);
            });
          }
        }
      }
      catch (const CORBA::Exception& error) { std::cerr << "DDS Action receive: " << error._name() << std::endl; }
      catch (const std::exception& error) { std::cerr << "DDS Action receive: " << error.what() << std::endl; }
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
  /*!
   * @if jp
   * @brief 専用スレッドでRTC Providerの通知オペレーションを呼ぶ
   * @else
   * @brief Invoke RTC notification operations from a dedicated thread.
   * @endif
   */
  void dispatch() noexcept
  {
    std::unique_lock<std::mutex> guard(mutex);
    while (true)
    {
      changed.wait(guard, [this] { return !accepting.load() || !notifications.empty(); });
      if (!accepting.load()) { return; }
      auto notification = std::move(notifications.front()); notifications.pop_front();
      NotificationVar object = NotificationInterface::_duplicate(target);
      guard.unlock();
      try { notification(object); }
      catch (const CORBA::Exception& error) { std::cerr << "Action notification: " << error._name() << std::endl; }
      catch (const std::exception& error) { std::cerr << "Action notification: " << error.what() << std::endl; }
      guard.lock();
    }
  }
};

/*!
 * @if jp
 * @brief 指定したペア識別子とAction名で要求側・通知側の状態を共有する
 * @else
 * @brief Share command and notification state by explicit pair identifier and action name.
 * @endif
 */
template<class Traits>
std::shared_ptr<Session<Traits>> session(const coil::Properties& properties)
{
  const auto endpoint = properties.getProperty("service.endpoint");
  const auto pair = properties.getProperty("service.action_pair");
  if (endpoint.empty() || endpoint.front() != '/' || pair.empty()) { throw CORBA::BAD_PARAM(); }
  static std::mutex mutex;
  static std::map<std::string, std::weak_ptr<Session<Traits>>> sessions;
  std::lock_guard<std::mutex> guard(mutex);
  for (auto it = sessions.begin(); it != sessions.end(); )
  { if (it->second.expired()) { it = sessions.erase(it); } else { ++it; } }
  auto& entry = sessions[pair + "\n" + endpoint];
  auto state = entry.lock();
  if (!state) { state = std::make_shared<Session<Traits>>(endpoint); entry = state; }
  return state;
}
/*!
 * @if jp
 * @brief 型付きIDL Servantの要求送信と例外変換を共通化する
 * @else
 * @brief Share goal submission and exception translation for typed IDL servants.
 * @endif
 */
template<class Traits, class Skeleton>
class CommandServant : public Skeleton
{
  std::shared_ptr<Session<Traits>> state;
  std::chrono::milliseconds timeout;
public:
  /*!
   * @if jp
   * @brief 共有Action状態と要求待機時間を保持する
   * @else
   * @brief Retain the shared action state and request timeout.
   * @endif
   */
  CommandServant(std::shared_ptr<Session<Traits>> state, std::chrono::milliseconds timeout)
    : state(std::move(state)), timeout(timeout) {}
protected:
  /*!
   * @if jp
   * @brief 型固有のゴールを送りUUIDを内部に保持して受理可否を返す
   * @else
   * @brief Submit a typed goal, retain its UUID internally, and return admission status.
   * @endif
   */
  CORBA::Boolean sendGoal(const typename Traits::Goal& goal)
  {
    try { state->send(goal, timeout); return true; }
    catch (const CORBA::BAD_PARAM&) { return false; }
    catch (const CORBA::Exception&) { throw; }
    catch (const std::exception& error)
    { std::cerr << "Action send: " << error.what() << std::endl; throw CORBA::COMM_FAILURE(); }
  }
  /*!
   * @if jp
   * @brief 共通キャンセル要求を送り通信例外をCORBA例外へ変換する
   * @else
   * @brief Send a common cancellation request and translate transport exceptions.
   * @endif
   */
  CORBA::Boolean cancelGoal()
  {
    try { return state->cancel(timeout); }
    catch (const CORBA::Exception&) { throw; }
    catch (const std::exception& error)
    { std::cerr << "Action cancel: " << error.what() << std::endl; throw CORBA::COMM_FAILURE(); }
  }
};
/*!
 * @if jp
 * @brief RTC ConsumerへAction要求用Servantを提供する生成Provider
 * @else
 * @brief Generated provider exposing an action command servant to an RTC consumer.
 * @endif
 */
template<class Traits>
class Provider : public RTC::ServiceProviderBase<typename Traits::Servant>
{
  std::shared_ptr<Session<Traits>> state;
public:
  /*!
   * @if jp
   * @brief 生成Providerの残存資源を解放する
   * @else
   * @brief Release remaining generated provider resources.
   * @endif
   */
  ~Provider() override { shutdown(); }
  /*!
   * @if jp
   * @brief 要求側のCORBA Servantを準備する
   * @else
   * @brief Prepare the command-side CORBA servant.
   * @endif
   */
  bool init(const coil::Properties& properties) override
  {
    const auto text = properties.getProperty("service.timeout_ms", "5000");
    std::size_t end = 0;
    auto timeout = std::stoll(text, &end);
    if (end != text.size() || timeout < 1 || timeout > 60000) { return false; }
    auto candidate = session<Traits>(properties);
    if (!candidate->claim(true)) { return false; }
    state = std::move(candidate);
    this->activateServant(new typename Traits::Servant(state, std::chrono::milliseconds(timeout)));
    return true;
  }
  /*!
   * @if jp
   * @brief 要求と通知を停止してServantを解放する
   * @else
   * @brief Stop commands and notifications before releasing the servant.
   * @endif
   */
  void shutdown() noexcept override
  {
    if (state) { state->stop(); }
    RTC::ServiceProviderBase<typename Traits::Servant>::shutdown();
    state.reset();
  }
};
/*!
 * @if jp
 * @brief Action通知をRTC Providerへ渡す生成Consumer
 * @else
 * @brief Generated consumer forwarding action notifications to an RTC provider.
 * @endif
 */
template<class Traits>
class Consumer : public RTC::ServiceConsumerBase<typename Traits::Notifications>
{
  std::shared_ptr<Session<Traits>> state;
public:
  /*!
   * @if jp
   * @brief 生成Consumerの通知処理を停止する
   * @else
   * @brief Stop notification processing in the generated consumer.
   * @endif
   */
  ~Consumer() override { shutdown(); }
  /*!
   * @if jp
   * @brief RTC通知先とActionの共有状態を取得する
   * @else
   * @brief Obtain the RTC notification target and shared action state.
   * @endif
   */
  bool init(CORBA::Object_ptr object, const coil::Properties& properties) override
  {
    if (!this->bindTarget(object)) { return false; }
    auto candidate = session<Traits>(properties);
    if (!candidate->claim(false)) { return false; }
    state = std::move(candidate);
    return true;
  }
  /*!
   * @if jp
   * @brief 通知の受付とワーカーを開始する
   * @else
   * @brief Start notification reception and worker threads.
   * @endif
   */
  bool activate() override { return state && state->start(this->target()); }
  /*!
   * @if jp
   * @brief 通知を停止し処理中呼び出しの終了を待つ
   * @else
   * @brief Stop notifications and drain the active invocation.
   * @endif
   */
  void deactivate() noexcept override { if (state) { state->stop(); } }
  /*!
   * @if jp
   * @brief 通知先参照と共有状態を解放する
   * @else
   * @brief Release the notification target and shared state.
   * @endif
   */
  void shutdown() noexcept override
  {
    RTC::ServiceConsumerBase<typename Traits::Notifications>::shutdown();
    state.reset();
  }
};
/*!
 * @if jp
 * @brief RTC実装へ要求を転送しROSクライアントへ通知する共通Actionサーバー
 * @else
 * @brief Common action server forwarding requests to RTC and notifications to ROS clients.
 * @endif
 */
template<class Traits>
class ServerSession
{
  using Interface = typename Traits::Commands;
  using Result = typename Traits::Result;
  /*!
   * @if jp
   * @brief 受理時刻・状態・結果待ち要求を保持するサーバー側ゴール
   * @else
   * @brief Server goal retaining acceptance time, state, and pending result requests.
   * @endif
   */
  struct GoalState
  {
    UUID uuid{};
    std::int32_t seconds{0}; std::uint32_t nanos{0};
    std::int8_t status{1};
    Result result{};
    std::vector<RTC::DDSServiceIdentity> waiting;
  };
  RTC::DDSServiceEndpoint goals, results, cancellations;
  RTC::DDSPublicationEndpoint feedback, status;
  typename Interface::_var_type target;
  std::mutex mutex;
  std::map<std::string, GoalState> entries;
  std::string activeKey;
  std::thread worker;
  std::atomic<bool> running{false};
  bool commandClaimed{false}, notificationClaimed{false};
public:
  /*!
   * @if jp
   * @brief Actionサービスと通知Writerを共有DDS参加者へ作る
   * @else
   * @brief Create action services and notification writers on the shared DDS participant.
   * @endif
   */
  explicit ServerSession(const std::string& name)
    : goals(true,name+"/_action/send_goal",std::string(Traits::actionType)+"SendGoal_Request_",std::string(Traits::actionType)+"SendGoal_Response_"),
      results(true,name+"/_action/get_result",std::string(Traits::actionType)+"GetResult_Request_",std::string(Traits::actionType)+"GetResult_Response_"),
      cancellations(true,name+"/_action/cancel_goal","action_msgs::srv::dds_::CancelGoal_Request_","action_msgs::srv::dds_::CancelGoal_Response_"),
      feedback("rt"+name+"/_action/feedback",std::string(Traits::actionType)+"FeedbackMessage_"),
      status("rt"+name+"/_action/status","action_msgs::msg::dds_::GoalStatusArray_",true) {}
  /*!
   * @if jp
   * @brief 受信ワーカーを停止する
   * @else
   * @brief Stop the reception worker.
   * @endif
   */
  ~ServerSession() { stop(); }
  /*!
   * @if jp
   * @brief 要求側・通知側の重複接続を防ぐ
   * @else
   * @brief Prevent duplicate command or notification bindings.
   * @endif
   */
  bool claim(bool command)
  {
    std::lock_guard<std::mutex> guard(mutex);
    bool& value=command ? commandClaimed : notificationClaimed;
    if(value) {return false;} value=true; return true;
  }
  /*!
   * @if jp
   * @brief RTC要求先を保持し受信を開始する
   * @else
   * @brief Retain the RTC command target and start reception.
   * @endif
   */
  bool start(typename Interface::_ptr_type object)
  {
    if(running.exchange(true)) {return false;}
    target=Interface::_duplicate(object);
    try {worker=std::thread([this]{receive();});}
    catch(...) {running=false;target=Interface::_nil();throw;}
    return true;
  }
  /*!
   * @if jp
   * @brief 受付を停止し処理中要求とワーカーの終了を待つ
   * @else
   * @brief Stop admission and wait for active requests and the worker.
   * @endif
   */
  void stop() noexcept
  {
    running=false;
    if(worker.joinable()) {worker.join();}
    // Invoke user code without the state mutex: cancellation can reenter notifications.
    if(!CORBA::is_nil(target))
    {
      std::vector<std::string> active;
      {std::lock_guard<std::mutex> guard(mutex);for(const auto& item:entries) {if(item.second.status<4) {active.push_back(item.first);}}}
      if(!active.empty()) {try {Traits::cancel(target.in());} catch(...) {}}
    }
    std::lock_guard<std::mutex> guard(mutex);
    try
    {
      for(auto& item:entries)
      {
        auto& goal=item.second;
        if(goal.status<4)
        {
          goal.status=6; goal.result=Result{}; replyResults(goal);
        }
      }
      publishStatus();
    }
    catch(...) {}
    entries.clear(); activeKey.clear(); target=Interface::_nil();
  }
  /*!
   * @if jp
   * @brief RTCから届いたフィードバックを対応ゴールへ送信する
   * @else
   * @brief Publish RTC feedback for the corresponding goal.
   * @endif
   */
  void publishFeedback(const typename Traits::Feedback& value)
  {
    std::lock_guard<std::mutex> guard(mutex);
    auto found=entries.find(activeKey);
    if(!running || found==entries.end() || found->second.status>=4) {throw CORBA::BAD_INV_ORDER();}
    auto data=encode(found->second.uuid,[&](auto& cdr){Traits::writeFeedback(cdr,value);});
    if(!feedback.write(data)) {throw CORBA::COMM_FAILURE();}
  }
  /*!
   * @if jp
   * @brief RTCの最終結果を保存して保留中の結果要求へ返信する
   * @else
   * @brief Retain the RTC terminal result and reply to pending result requests.
   * @endif
   */
  void finish(std::int8_t code,const Result& value)
  {
    if(code<4 || code>6) {throw CORBA::BAD_PARAM();}
    std::lock_guard<std::mutex> guard(mutex);
    auto found=entries.find(activeKey);
    if(!running || found==entries.end() || found->second.status>=4) {throw CORBA::BAD_INV_ORDER();}
    found->second.status=code; found->second.result=value;
    replyResults(found->second);publishStatus();
  }
private:
  /*!
   * @if jp
   * @brief ゴール一覧の状態をROSへ送る
   * @else
   * @brief Publish goal states to ROS.
   * @endif
   */
  void publishStatus()
  {
    auto data=payload([&](auto& cdr){
      cdr << static_cast<std::uint32_t>(entries.size());
      for(const auto& item:entries)
      {
        const auto& goal=item.second;
        cdr.serialize_array(goal.uuid.data(),goal.uuid.size());
        cdr << goal.seconds << goal.nanos << goal.status;
      }
    });
    status.write(data);
  }
  /*!
   * @if jp
   * @brief 結果を要求IDへ対応付けて返す
   * @else
   * @brief Reply with a result correlated to its request identity.
   * @endif
   */
  void replyResult(const GoalState& goal,const RTC::DDSServiceIdentity& identity)
  {
    auto data=payload([&](auto& cdr){cdr << goal.status;Traits::writeResult(cdr,goal.result);});
    if(!results.reply(data,identity)) {throw CORBA::COMM_FAILURE();}
  }
  /*!
   * @if jp
   * @brief 保留している結果要求を処理する
   * @else
   * @brief Serve pending result requests.
   * @endif
   */
  void replyResults(GoalState& goal)
  {for(const auto& identity:goal.waiting) {replyResult(goal,identity);} goal.waiting.clear();}
  /*!
   * @if jp
   * @brief ゴールの受理を内部で判断してRTCへ実行を依頼する
   * @else
   * @brief Decide goal admission internally and request RTC execution.
   * @endif
   */
  void accept(RTC::ByteData& data,const RTC::DDSServiceIdentity& identity)
  {
    Decoder decoded(data);const auto uuid=decoded.uuid();const auto id=goalId(uuid);
    auto value=Traits::readGoal(decoded.cdr);
    bool accepted=false;
    GoalState candidate;candidate.uuid=uuid;
    {
      std::lock_guard<std::mutex> guard(mutex);
      bool busy=false;for(const auto& item:entries) {busy=busy || item.second.status<4;}
      if(!busy && entries.find(id)==entries.end() && Traits::validGoal(value))
      {
        // Bound the cache to 128 completed/current goals.
        if(entries.size()>=128) {entries.erase(entries.begin());}
        const auto now=std::chrono::system_clock::now().time_since_epoch();
        const auto sec=std::chrono::duration_cast<std::chrono::seconds>(now);
        candidate.seconds=static_cast<std::int32_t>(sec.count());
        candidate.nanos=static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now-sec).count());
        candidate.status=2;entries[id]=candidate;activeKey=id;accepted=true;
      }
    }
    auto response=payload([&](auto& cdr){cdr << accepted << (accepted?candidate.seconds:0) << (accepted?candidate.nanos:0U);});
    goals.reply(response,identity);
    if(accepted)
    {
      {std::lock_guard<std::mutex> guard(mutex);publishStatus();}
      bool started=false;
      try {started=Traits::start(target.in(),value);} catch(...) {}
      // Application startup failure is an execution failure, not ROS admission rejection.
      if(!started)
      {
        std::lock_guard<std::mutex> guard(mutex);auto& goal=entries.at(id);
        if(goal.status<4) {goal.status=6;goal.result=Result{};replyResults(goal);publishStatus();}
      }
    }
  }
  /*!
   * @if jp
   * @brief 結果取得要求を完了まで保留する
   * @else
   * @brief Defer get-result requests until completion.
   * @endif
   */
  void getResult(RTC::ByteData& data,const RTC::DDSServiceIdentity& identity)
  {
    Decoder decoded(data);const auto id=goalId(decoded.uuid());
    std::lock_guard<std::mutex> guard(mutex);
    auto found=entries.find(id);
    if(found==entries.end()) {GoalState unknown;unknown.status=0;replyResult(unknown,identity);}
    else if(found->second.status>=4) {replyResult(found->second,identity);}
    else if(found->second.waiting.size()<128) {found->second.waiting.push_back(identity);}
  }
  /*!
   * @if jp
   * @brief UUIDと時刻の条件で対象を選びRTCへキャンセルを依頼する
   * @else
   * @brief Select goals by UUID and timestamp and ask RTC to cancel them.
   * @endif
   */
  void cancelRequest(RTC::ByteData& data,const RTC::DDSServiceIdentity& identity)
  {
    Decoder decoded(data);const auto uuid=decoded.uuid();
    std::int32_t sec=0;std::uint32_t nanos=0;decoded.cdr >> sec >> nanos;
    const bool all=uuid==UUID{};const bool timed=sec!=0 || nanos!=0;
    const auto id=goalId(uuid);
    std::vector<std::string> selected;
    std::int8_t code=0;
    {
      std::lock_guard<std::mutex> guard(mutex);
      auto found=entries.find(id);
      if(!all && !timed) {if(found==entries.end()) {code=2;} else if(found->second.status>=4) {code=3;}}
      for(const auto& item:entries)
      {
        const auto& goal=item.second;
        const bool before=goal.seconds<sec || (goal.seconds==sec && goal.nanos<=nanos);
        if(goal.status<4 && ((all && !timed) || (!all && item.first==id) || (timed && before))) {selected.push_back(item.first);}
      }
    }
    std::vector<GoalState> accepted;
    for(const auto& key:selected)
    {
      bool ok=false;try {ok=Traits::cancel(target.in());} catch(...) {}
      std::lock_guard<std::mutex> guard(mutex);auto& goal=entries.at(key);
      if(ok) {if(goal.status<4) {goal.status=3;}accepted.push_back(goal);}
    }
    if(!selected.empty() && accepted.empty()) {code=1;}
    auto response=payload([&](auto& cdr){
      cdr << code << static_cast<std::uint32_t>(accepted.size());
      for(const auto& goal:accepted) {cdr.serialize_array(goal.uuid.data(),goal.uuid.size());cdr << goal.seconds << goal.nanos;}
    });
    cancellations.reply(response,identity);
    std::lock_guard<std::mutex> guard(mutex);publishStatus();
  }
  /*!
   * @if jp
   * @brief サービス要求を受信し例外でワーカーが終了しないようにする
   * @else
   * @brief Receive service requests while containing per-request exceptions.
   * @endif
   */
  void receive() noexcept
  {
    while(running)
    {
      try
      {
        RTC::ByteData data;RTC::DDSServiceIdentity identity;
        if(goals.take(data,identity,std::chrono::milliseconds(0))) {accept(data,identity);}
        if(results.take(data,identity,std::chrono::milliseconds(0))) {getResult(data,identity);}
        if(cancellations.take(data,identity,std::chrono::milliseconds(0))) {cancelRequest(data,identity);}
      }
      catch(const CORBA::Exception& error) {std::cerr<<"Action server: "<<error._name()<<std::endl;}
      catch(const std::exception& error) {std::cerr<<"Action server: "<<error.what()<<std::endl;}
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
};
/*!
 * @if jp
 * @brief サーバーの要求側と通知側で状態を共有する
 * @else
 * @brief Share server state between command and notification bindings.
 * @endif
 */
template<class Traits>
std::shared_ptr<ServerSession<Traits>> serverSession(const coil::Properties& properties)
{
  const auto endpoint=properties.getProperty("service.endpoint"),pair=properties.getProperty("service.action_pair");
  if(endpoint.empty() || endpoint.front()!='/' || pair.empty()) {throw CORBA::BAD_PARAM();}
  static std::mutex mutex;
  static std::map<std::string,std::weak_ptr<ServerSession<Traits>>> sessions;
  std::lock_guard<std::mutex> guard(mutex);
  for(auto it=sessions.begin();it!=sessions.end();) {if(it->second.expired()) {it=sessions.erase(it);} else {++it;}}
  auto& entry=sessions[pair+"\n"+endpoint];auto state=entry.lock();
  if(!state) {state=std::make_shared<ServerSession<Traits>>(endpoint);entry=state;}return state;
}
/*!
 * @if jp
 * @brief RTC通知Servantに共通するサーバー状態を保持する
 * @else
 * @brief Retain common server state for typed RTC notification servants.
 * @endif
 */
template<class Traits,class Skeleton>
class ServerNotificationServant : public Skeleton
{
protected:
  std::shared_ptr<ServerSession<Traits>> state;
public:
  /*!
   * @if jp
   * @brief 共有サーバー状態を保持する
   * @else
   * @brief Retain shared server state.
   * @endif
   */
  explicit ServerNotificationServant(std::shared_ptr<ServerSession<Traits>> value):state(std::move(value)) {}
};
/*!
 * @if jp
 * @brief RTC ConsumerへROS通知用Providerを提供する
 * @else
 * @brief Provide a ROS notification servant to the RTC consumer.
 * @endif
 */
template<class Traits>
class ServerProvider : public RTC::ServiceProviderBase<typename Traits::Servant>
{
  std::shared_ptr<ServerSession<Traits>> state;
public:
  /*!
   * @if jp
   * @brief 通知送信を停止する
   * @else
   * @brief Stop notification publication.
   * @endif
   */
  ~ServerProvider() override {shutdown();}
  /*!
   * @if jp
   * @brief サーバー通知Servantを生成する
   * @else
   * @brief Create the server notification servant.
   * @endif
   */
  bool init(const coil::Properties& properties) override
  {
    auto value=serverSession<Traits>(properties);if(!value->claim(false)) {return false;}
    state=std::move(value);this->activateServant(new typename Traits::Servant(state));return true;
  }
  /*!
   * @if jp
   * @brief 受付を止めServantを解放する
   * @else
   * @brief Stop reception and release the servant.
   * @endif
   */
  void shutdown() noexcept override
  {if(state) {state->stop();}RTC::ServiceProviderBase<typename Traits::Servant>::shutdown();state.reset();}
};
/*!
 * @if jp
 * @brief ROSの要求をRTC Providerへ転送する
 * @else
 * @brief Forward ROS commands to the RTC provider.
 * @endif
 */
template<class Traits>
class ServerConsumer : public RTC::ServiceConsumerBase<typename Traits::Commands>
{
  std::shared_ptr<ServerSession<Traits>> state;
public:
  /*!
   * @if jp
   * @brief 要求受付を停止する
   * @else
   * @brief Stop request reception.
   * @endif
   */
  ~ServerConsumer() override {shutdown();}
  /*!
   * @if jp
   * @brief RTC要求先と共有サーバー状態を取得する
   * @else
   * @brief Obtain the RTC command target and shared server state.
   * @endif
   */
  bool init(CORBA::Object_ptr object,const coil::Properties& properties) override
  {
    if(!this->bindTarget(object)) {return false;}auto value=serverSession<Traits>(properties);
    if(!value->claim(true)) {return false;}state=std::move(value);return true;
  }
  /*!
   * @if jp
   * @brief ROS要求受付を開始する
   * @else
   * @brief Start receiving ROS commands.
   * @endif
   */
  bool activate() override {return state && state->start(this->target());}
  /*!
   * @if jp
   * @brief ROS要求受付と実行中呼び出しを停止する
   * @else
   * @brief Stop ROS admission and drain active calls.
   * @endif
   */
  void deactivate() noexcept override {if(state) {state->stop();}}
  /*!
   * @if jp
   * @brief 要求先と共有状態を解放する
   * @else
   * @brief Release the target and shared state.
   * @endif
   */
  void shutdown() noexcept override {RTC::ServiceConsumerBase<typename Traits::Commands>::shutdown();state.reset();}
};

}
#endif
