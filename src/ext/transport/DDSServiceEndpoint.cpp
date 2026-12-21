/*!
 * @file DDSServiceEndpoint.cpp
 * @if jp
 * @brief 共有DDS参加者のサービス・トピック端点の実装
 * @else
 * @brief Implementation of service and topic endpoints on the shared DDS participant.
 * @endif
 */
#include "DDSServiceEndpoint.h"
#include <rtm/Manager.h>
#include <rtm/ManagerActionListener.h>
#include <algorithm>
#include <atomic>
#include <coil/OS.h>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>
#include "CORBACdrDataPubSubTypes.h"
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
#include "FastDDSManager.h"
#include <fastdds/dds/domain/DomainParticipant.hpp>
#include <fastdds/dds/publisher/Publisher.hpp>
#include <fastdds/dds/publisher/DataWriter.hpp>
#include <fastdds/dds/subscriber/Subscriber.hpp>
#include <fastdds/dds/subscriber/DataReader.hpp>
#include <fastdds/dds/topic/Topic.hpp>
#include <fastdds/rtps/common/WriteParams.hpp>
namespace native = eprosima::fastdds::rtps;
using Backend = RTC::FastDDSManager;
#else
#include "FastRTPSManager.h"
#include <fastrtps/Domain.h>
#include <fastrtps/participant/Participant.h>
#include <fastrtps/publisher/Publisher.h>
#include <fastrtps/subscriber/Subscriber.h>
#include <fastrtps/subscriber/SampleInfo.h>
#include <fastrtps/publisher/PublisherListener.h>
#include <fastrtps/subscriber/SubscriberListener.h>
#include <fastrtps/attributes/PublisherAttributes.h>
#include <fastrtps/attributes/SubscriberAttributes.h>
#include <fastdds/rtps/common/WriteParams.h>
namespace native = eprosima::fastrtps::rtps;
using Backend = RTC::FastRTPSManager;
#endif
namespace RTC
{
  namespace
  {
    /*!
     * @if jp
     * @brief DDSのGUIDと連番を移植可能な要求IDへ変換する
     * @else
     * @brief Convert a DDS GUID and sequence to a portable request identity.
     * @endif
     */
    DDSServiceIdentity identityFor(const native::SampleIdentity& sample)
    {
      DDSServiceIdentity result;
      std::copy_n(sample.writer_guid().guidPrefix.value, 12, result.guid.begin());
      std::copy_n(sample.writer_guid().entityId.value, 4, result.guid.begin() + 12);
      result.sequence = static_cast<std::int64_t>((static_cast<std::uint64_t>(static_cast<std::uint32_t>(sample.sequence_number().high)) << 32) | sample.sequence_number().low);
      return result;
    }
    /*!
     * @if jp
     * @brief 移植可能な要求IDをDDSの相関IDへ変換する
     * @else
     * @brief Convert a portable request identity to a DDS correlation identity.
     * @endif
     */
    native::SampleIdentity nativeIdentity(const DDSServiceIdentity& identity)
    {
      native::SampleIdentity sample;
      std::copy_n(identity.guid.begin(), 12, sample.writer_guid().guidPrefix.value);
      std::copy_n(identity.guid.begin() + 12, 4, sample.writer_guid().entityId.value);
      sample.sequence_number().high = static_cast<std::int32_t>(static_cast<std::uint64_t>(identity.sequence) >> 32);
      sample.sequence_number().low = static_cast<std::uint32_t>(identity.sequence);
      return sample;
    }
    /*!
     * @if jp
     * @brief Manager終了時に共有DDSバックエンドを終了するリスナー
     * @else
     * @brief Listener shutting down the shared DDS backend when Manager terminates.
     * @endif
     */
    class Cleanup : public RTM::ManagerActionListener
    {
    public:
      /*!
       * @if jp
       * @brief 他のManager終了処理を変更しない
       * @else
       * @brief Leave the other Manager shutdown phases unchanged.
       * @endif
       */
      void preShutdown() override {}
      /*!
       * @if jp
       * @brief 全コネクタ解放後に既存DDS参加者を終了する
       * @else
       * @brief Shut down the existing participant after connectors are released.
       * @endif
       */
      void postShutdown() override { Backend::shutdown_global(); }
      /*!
       * @if jp
       * @brief 再初期化前の処理を変更しない
       * @else
       * @brief Leave pre-reinitialization unchanged.
       * @endif
       */
      void preReinit() override {}
      /*!
       * @if jp
       * @brief 再初期化後の処理を変更しない
       * @else
       * @brief Leave post-reinitialization unchanged.
       * @endif
       */
      void postReinit() override {}
    };
    /*!
     * @if jp
     * @brief 生のROS CDRを保持する型を既存DDSマネージャへ登録する
     * @else
     * @brief Register a raw ROS CDR type with the existing DDS manager.
     * @endif
     */
    void registerType(const std::string& name)
    {
      static std::mutex mutex;
      std::lock_guard<std::mutex> guard(mutex);
      auto& manager = Backend::instance();
      if (manager.registeredType(name.c_str())) { return; }
      auto type = std::unique_ptr<CORBACdrDataPubSubType>(new CORBACdrDataPubSubType());
      type->init(name, true);
      type->setEndian(true);
      if (!manager.registerType(type.get())) { throw std::runtime_error("Cannot register service type"); }
      type.release();  // Ownership follows the existing transport's type registry.
    }
  }
  /*!
   * @if jp
   * @brief DDS端点の内部資源と所有権を管理する実装
   * @else
   * @brief Implementation managing native DDS endpoint resources and ownership.
   * @endif
   */
  class DDSServiceEndpoint::Impl
  {
  public:
    bool server{false};
#ifndef OPENRTM_DDS_SERVICE_FASTDDS3
    /*!
     * @if jp
     * @brief DDS Writerの接続先数を監視するリスナー
     * @else
     * @brief Listener tracking the number of matched DDS readers.
     * @endif
     */
    struct WriterMatch : eprosima::fastrtps::PublisherListener
    {
      std::atomic<int> count{0};
      /*!
       * @if jp
       * @brief Writerの接続先数を記録する
       * @else
       * @brief Track matched reader count.
       * @endif
       */
      void onPublicationMatched(eprosima::fastrtps::Publisher*, native::MatchingInfo& info) override
        { if (info.status == native::MATCHED_MATCHING) { ++count; } else { --count; } }
    } writerMatch;
    /*!
     * @if jp
     * @brief DDS Readerの接続元数を監視するリスナー
     * @else
     * @brief Listener tracking the number of matched DDS writers.
     * @endif
     */
    struct ReaderMatch : eprosima::fastrtps::SubscriberListener
    {
      std::atomic<int> count{0};
      /*!
       * @if jp
       * @brief Readerの接続元数を記録する
       * @else
       * @brief Track matched writer count.
       * @endif
       */
      void onSubscriptionMatched(eprosima::fastrtps::Subscriber*, native::MatchingInfo& info) override
        { if (info.status == native::MATCHED_MATCHING) { ++count; } else { --count; } }
    } readerMatch;
#endif
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    eprosima::fastdds::dds::DomainParticipant* participant{nullptr};
    eprosima::fastdds::dds::Publisher* publisher{nullptr};
    eprosima::fastdds::dds::Subscriber* subscriber{nullptr};
    eprosima::fastdds::dds::Topic* writeTopic{nullptr};
    eprosima::fastdds::dds::Topic* readTopic{nullptr};
    eprosima::fastdds::dds::DataWriter* writer{nullptr};
    eprosima::fastdds::dds::DataReader* reader{nullptr};
#else
    eprosima::fastrtps::Participant* participant{nullptr};
    eprosima::fastrtps::Publisher* writer{nullptr};
    eprosima::fastrtps::Subscriber* reader{nullptr};
#endif
    /*!
     * @if jp
     * @brief 参加者を停止せず自サービスの端点を解放する
     * @else
     * @brief Release local endpoints without stopping the shared participant.
     * @endif
     */
    ~Impl()
    {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
      if (reader) { subscriber->delete_datareader(reader); }
      if (writer) { publisher->delete_datawriter(writer); }
      if (subscriber) { participant->delete_subscriber(subscriber); }
      if (publisher) { participant->delete_publisher(publisher); }
      if (readTopic) { participant->delete_topic(readTopic); }
      if (writeTopic) { participant->delete_topic(writeTopic); }
#else
      if (reader) { eprosima::fastrtps::Domain::removeSubscriber(reader); }
      if (writer) { eprosima::fastrtps::Domain::removePublisher(writer); }
#endif
    }
    /*!
     * @if jp
     * @brief DDSの送信端点へCDRを渡す
     * @else
     * @brief Pass CDR data to the DDS writer.
     * @endif
     */
    bool write(ByteData& data, native::WriteParams& params)
    {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
      return writer->write(&data, params) == eprosima::fastdds::dds::RETCODE_OK;
#else
      return writer->write(&data, params);
#endif
    }
  };
  /*!
   * @if jp
   * @brief 使用中のDDSバックエンド名を返す
   * @else
   * @brief Return the active DDS backend name.
   * @endif
   */
  const char* DDSServiceEndpoint::backend()
  {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    return "FastDDSTransport";
#else
    return "FastRTPSTransport (Fast DDS 2.x)";
#endif
  }
  /*!
   * @if jp
   * @brief 共有DDS参加者とManager終了リスナーを初期化する
   * @else
   * @brief Initialize the shared DDS participant and Manager shutdown listener.
   * @endif
   */
  void DDSServiceEndpoint::initialize(Manager& manager)
  {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    auto& properties = manager.getConfig().getNode("fast-dds");
#else
    auto& properties = manager.getConfig().getNode("fast-rtps");
#endif
    if (properties.getProperty("domain.id").empty())
      {
        std::string domain;
        properties["domain.id"] = coil::getenv("ROS_DOMAIN_ID", domain) ? domain : "0";
      }
    Backend::init(properties);
    static std::once_flag once;
    std::call_once(once, [&manager] { manager.addManagerActionListener(new Cleanup()); });
  }
  /*!
   * @if jp
   * @brief 共有DDS参加者へ要求・応答端点を作る
   * @else
   * @brief Create request/reply endpoints on the shared DDS participant.
   * @endif
   */
  DDSServiceEndpoint::DDSServiceEndpoint(bool server, const std::string& service,
                                        const std::string& requestType, const std::string& responseType)
    : impl(new Impl())
  {
    if (service.size() < 2 || service.front() != '/' || service.back() == '/')
      { throw std::invalid_argument("Use an absolute ROS service name"); }
    impl->server = server;
    impl->participant = Backend::instance().getParticipant();
    if (!impl->participant) { throw std::runtime_error("DDS transport is not initialized"); }
    registerType(requestType); registerType(responseType);
    const auto request = "rq" + service + "Request";
    const auto response = "rr" + service + "Reply";
    const auto writeTopic = server ? response : request;
    const auto readTopic = server ? request : response;
    const auto writeType = server ? responseType : requestType;
    const auto readType = server ? requestType : responseType;
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    using namespace eprosima::fastdds::dds;
    // find_topic acquires a reference balanced by delete_topic in ~Impl.
    // Serialize lookup/create so concurrent connectors share the same topic.
    static std::mutex topicMutex;
    {
      std::lock_guard<std::mutex> guard(topicMutex);
      impl->writeTopic = impl->participant->find_topic(writeTopic, eprosima::fastdds::dds::Duration_t(0, 0));
      if (!impl->writeTopic)
        { impl->writeTopic = impl->participant->create_topic(writeTopic, writeType, TOPIC_QOS_DEFAULT); }
      impl->readTopic = impl->participant->find_topic(readTopic, eprosima::fastdds::dds::Duration_t(0, 0));
      if (!impl->readTopic)
        { impl->readTopic = impl->participant->create_topic(readTopic, readType, TOPIC_QOS_DEFAULT); }
    }
    impl->publisher = impl->participant->create_publisher(PUBLISHER_QOS_DEFAULT);
    impl->subscriber = impl->participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT);
    if (!impl->writeTopic || !impl->readTopic || !impl->publisher || !impl->subscriber)
      { throw std::runtime_error("Cannot create DDS service endpoints"); }
    DataWriterQos wqos = DATAWRITER_QOS_DEFAULT;
    DataReaderQos rqos = DATAREADER_QOS_DEFAULT;
    wqos.reliability().kind = RELIABLE_RELIABILITY_QOS;
    rqos.reliability().kind = RELIABLE_RELIABILITY_QOS;
    wqos.history().kind = KEEP_ALL_HISTORY_QOS; rqos.history().kind = KEEP_ALL_HISTORY_QOS;
    impl->writer = impl->publisher->create_datawriter(impl->writeTopic, wqos);
    impl->reader = impl->subscriber->create_datareader(impl->readTopic, rqos);
#else
    // DDS attributes can exceed the permitted stack-frame size in Release builds.
    std::unique_ptr<eprosima::fastrtps::PublisherAttributes> wattr(new eprosima::fastrtps::PublisherAttributes());
    std::unique_ptr<eprosima::fastrtps::SubscriberAttributes> rattr(new eprosima::fastrtps::SubscriberAttributes());
    wattr->topic.topicName = writeTopic; wattr->topic.topicDataType = writeType;
    rattr->topic.topicName = readTopic; rattr->topic.topicDataType = readType;
    wattr->topic.topicKind = native::NO_KEY; rattr->topic.topicKind = native::NO_KEY;
    wattr->qos.m_reliability.kind = eprosima::fastrtps::RELIABLE_RELIABILITY_QOS;
    rattr->qos.m_reliability.kind = eprosima::fastrtps::RELIABLE_RELIABILITY_QOS;
    wattr->topic.historyQos.kind = eprosima::fastrtps::KEEP_ALL_HISTORY_QOS;
    rattr->topic.historyQos.kind = eprosima::fastrtps::KEEP_ALL_HISTORY_QOS;
    impl->writer = eprosima::fastrtps::Domain::createPublisher(impl->participant, *wattr, &impl->writerMatch);
    impl->reader = eprosima::fastrtps::Domain::createSubscriber(impl->participant, *rattr, &impl->readerMatch);
#endif
    if (!impl->writer || !impl->reader) { throw std::runtime_error("Cannot create DDS service writer/reader"); }
  }
  /*!
   * @if jp
   * @brief 自分のDDS端点だけを破棄する
   * @else
   * @brief Destroy only the owned DDS endpoints.
   * @endif
   */
  DDSServiceEndpoint::~DDSServiceEndpoint() = default;
  /*!
   * @if jp
   * @brief 共有DDS参加者の識別子を返す
   * @else
   * @brief Return the identity of the shared DDS participant.
   * @endif
   */
  const void* DDSServiceEndpoint::participant() const { return impl->participant; }
  /*!
   * @if jp
   * @brief 期限内にReaderとWriterの通信相手が発見されるまで待つ
   * @else
   * @brief Wait for reader and writer peers within a timeout.
   * @endif
   */
  bool DDSServiceEndpoint::waitMatched(std::chrono::milliseconds timeout)
  {
    const auto end = std::chrono::steady_clock::now() + timeout;
    do
      {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
        eprosima::fastdds::dds::PublicationMatchedStatus ws;
        eprosima::fastdds::dds::SubscriptionMatchedStatus rs;
        impl->writer->get_publication_matched_status(ws);
        impl->reader->get_subscription_matched_status(rs);
#else
        if (impl->writerMatch.count.load() > 0 && impl->readerMatch.count.load() > 0) { return true; }
#endif
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
        if (ws.current_count > 0 && rs.current_count > 0) { return true; }
#endif
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
    while (std::chrono::steady_clock::now() < end);
    return false;
  }
  /*!
   * @if jp
   * @brief 相関IDを付けてサービス要求を送る
   * @else
   * @brief Send a service request with a correlation identity.
   * @endif
   */
  bool DDSServiceEndpoint::request(ByteData& data, DDSServiceIdentity& identity)
  {
    native::WriteParams params;
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    const auto responseGuid = impl->reader->guid();
#else
    const auto responseGuid = impl->reader->getGuid();
#endif
    params.related_sample_identity().writer_guid() = responseGuid;
    if (!impl->write(data, params)) { return false; }
    auto sample = params.sample_identity();
    sample.writer_guid() = responseGuid;
    identity = identityFor(sample);
    std::string trace;
    if (coil::getenv("OPENRTM_DDS_TRACE", trace)) { std::cerr << "DDS request seq=" << identity.sequence << " guid=" << sample.writer_guid() << std::endl; }
    return true;
  }
  /*!
   * @if jp
   * @brief 要求に対応する相関IDでサービス応答を送る
   * @else
   * @brief Send a service reply correlated to the request identity.
   * @endif
   */
  bool DDSServiceEndpoint::reply(ByteData& data, const DDSServiceIdentity& identity)
  {
    native::WriteParams params;
    params.related_sample_identity() = nativeIdentity(identity);
    return impl->write(data, params);
  }
  /*!
   * @if jp
   * @brief 期限内に受信したCDRを取得する
   * @else
   * @brief Take received CDR data within the timeout.
   * @endif
   */
  bool DDSServiceEndpoint::take(ByteData& data, DDSServiceIdentity& identity, std::chrono::milliseconds timeout)
  {
    const auto end = std::chrono::steady_clock::now() + timeout;
    do
      {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
        eprosima::fastdds::dds::SampleInfo info;
        bool received = impl->reader->take_next_sample(&data, &info) == eprosima::fastdds::dds::RETCODE_OK && info.valid_data;
#else
        eprosima::fastrtps::SampleInfo_t info;
        bool received = impl->reader->takeNextData(&data, &info) && info.sampleKind == native::ALIVE;
#endif
        if (received)
          {
            auto sample = impl->server ? info.sample_identity : info.related_sample_identity;
            if (impl->server && info.related_sample_identity.writer_guid() != native::GUID_t::unknown())
              { sample.writer_guid() = info.related_sample_identity.writer_guid(); }
            identity = identityFor(sample);
            std::string trace;
            if (coil::getenv("OPENRTM_DDS_TRACE", trace)) { std::cerr << "DDS take server=" << impl->server << " seq=" << identity.sequence << " guid=" << sample.writer_guid() << " bytes=" << data.getDataLength() << std::endl; }
            return true;
          }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
    while (std::chrono::steady_clock::now() < end);
    return false;
  }
  /*!
   * @if jp
   * @brief DDS端点の内部資源と所有権を管理する実装
   * @else
   * @brief Implementation managing native DDS endpoint resources and ownership.
   * @endif
   */
  class DDSSubscriptionEndpoint::Impl
  {
  public:
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    eprosima::fastdds::dds::DomainParticipant* participant{nullptr};
    eprosima::fastdds::dds::Subscriber* subscriber{nullptr};
    eprosima::fastdds::dds::Topic* topic{nullptr};
    eprosima::fastdds::dds::DataReader* reader{nullptr};
#else
    eprosima::fastrtps::Participant* participant{nullptr};
    eprosima::fastrtps::Subscriber* reader{nullptr};
#endif
    /*!
     * @if jp
     * @brief 所有する受信端点とトピック参照を解除する
     * @else
     * @brief Release the owned reader and topic reference.
     * @endif
     */
    ~Impl()
    {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
      if (reader) { subscriber->delete_datareader(reader); }
      if (subscriber) { participant->delete_subscriber(subscriber); }
      if (topic) { participant->delete_topic(topic); }
#else
      if (reader) { eprosima::fastrtps::Domain::removeSubscriber(reader); }
#endif
    }
  };
  /*!
   * @if jp
   * @brief 共有DDS参加者へCDR受信端点を作る
   * @else
   * @brief Create a CDR subscription on the shared DDS participant.
   * @endif
   */
  DDSSubscriptionEndpoint::DDSSubscriptionEndpoint(const std::string& topic, const std::string& type)
    : impl(new Impl())
  {
    if (topic.empty() || type.empty()) { throw std::invalid_argument("DDS topic and type are required"); }
    impl->participant = Backend::instance().getParticipant();
    if (!impl->participant) { throw std::runtime_error("DDS transport is not initialized"); }
    registerType(type);
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    using namespace eprosima::fastdds::dds;
    static std::mutex topicMutex;
    {
      std::lock_guard<std::mutex> guard(topicMutex);
      impl->topic = impl->participant->find_topic(topic, Duration_t(0, 0));
      if (!impl->topic) { impl->topic = impl->participant->create_topic(topic, type, TOPIC_QOS_DEFAULT); }
    }
    impl->subscriber = impl->participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT);
    if (!impl->topic || !impl->subscriber) { throw std::runtime_error("Cannot create DDS topic subscriber"); }
    DataReaderQos qos = DATAREADER_QOS_DEFAULT;
    qos.reliability().kind = RELIABLE_RELIABILITY_QOS;
    qos.history().kind = KEEP_ALL_HISTORY_QOS;
    impl->reader = impl->subscriber->create_datareader(impl->topic, qos);
#else
    auto attributes = std::unique_ptr<eprosima::fastrtps::SubscriberAttributes>(new eprosima::fastrtps::SubscriberAttributes());
    attributes->topic.topicName = topic;
    attributes->topic.topicDataType = type;
    attributes->topic.topicKind = native::NO_KEY;
    attributes->qos.m_reliability.kind = eprosima::fastrtps::RELIABLE_RELIABILITY_QOS;
    attributes->topic.historyQos.kind = eprosima::fastrtps::KEEP_ALL_HISTORY_QOS;
    impl->reader = eprosima::fastrtps::Domain::createSubscriber(impl->participant, *attributes);
#endif
    if (!impl->reader) { throw std::runtime_error("Cannot create DDS topic reader"); }
  }
  /*!
   * @if jp
   * @brief 自分のDDS端点だけを破棄する
   * @else
   * @brief Destroy only the owned DDS endpoints.
   * @endif
   */
  DDSSubscriptionEndpoint::~DDSSubscriptionEndpoint() = default;
  /*!
   * @if jp
   * @brief 共有DDS参加者の識別子を返す
   * @else
   * @brief Return the identity of the shared DDS participant.
   * @endif
   */
  const void* DDSSubscriptionEndpoint::participant() const { return impl->participant; }
  /*!
   * @if jp
   * @brief 期限内に受信したCDRを取得する
   * @else
   * @brief Take received CDR data within the timeout.
   * @endif
   */
  bool DDSSubscriptionEndpoint::take(ByteData& data, std::chrono::milliseconds timeout)
  {
    const auto end = std::chrono::steady_clock::now() + timeout;
    do
    {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
      eprosima::fastdds::dds::SampleInfo info;
      if (impl->reader->take_next_sample(&data, &info) == eprosima::fastdds::dds::RETCODE_OK && info.valid_data)
#else
      eprosima::fastrtps::SampleInfo_t info;
      if (impl->reader->takeNextData(&data, &info) && info.sampleKind == native::ALIVE)
#endif
      { return true; }
      if (std::chrono::steady_clock::now() >= end) { break; }
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    } while (std::chrono::steady_clock::now() < end);
    return false;
  }

/*!
 * @if jp
 * @brief DDS端点の内部資源と所有権を管理する実装
 * @else
 * @brief Implementation managing native DDS endpoint resources and ownership.
 * @endif
 */
class DDSPublicationEndpoint::Impl
{
public:
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
  eprosima::fastdds::dds::DomainParticipant* participant{nullptr};
  eprosima::fastdds::dds::Publisher* publisher{nullptr};
  eprosima::fastdds::dds::Topic* topic{nullptr};
  eprosima::fastdds::dds::DataWriter* writer{nullptr};
#else
  eprosima::fastrtps::Participant* participant{nullptr};
  eprosima::fastrtps::Publisher* writer{nullptr};
#endif
  /*!
   * @if jp
   * @brief 共有参加者を残して送信資源を解放する
   * @else
   * @brief Release publication resources while retaining the participant.
   * @endif
   */
  ~Impl()
  {
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
    if (writer) { publisher->delete_datawriter(writer); }
    if (publisher) { participant->delete_publisher(publisher); }
    if (topic) { participant->delete_topic(topic); }
#else
    if (writer) { eprosima::fastrtps::Domain::removePublisher(writer); }
#endif
  }
};
/*!
 * @if jp
 * @brief 共有DDS参加者へCDR送信端点を作る
 * @else
 * @brief Create a CDR publication on the shared DDS participant.
 * @endif
 */
DDSPublicationEndpoint::DDSPublicationEndpoint(const std::string& topic, const std::string& type, bool durable)
  : impl(new Impl())
{
  if (topic.empty() || type.empty()) { throw std::invalid_argument("DDS topic and type are required"); }
  impl->participant = Backend::instance().getParticipant();
  if (!impl->participant) { throw std::runtime_error("DDS transport is not initialized"); }
  registerType(type);
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
  using namespace eprosima::fastdds::dds;
  static std::mutex topicMutex;
  {
    std::lock_guard<std::mutex> guard(topicMutex);
    impl->topic = impl->participant->find_topic(topic, Duration_t(0, 0));
    if (!impl->topic) { impl->topic = impl->participant->create_topic(topic, type, TOPIC_QOS_DEFAULT); }
  }
  impl->publisher = impl->participant->create_publisher(PUBLISHER_QOS_DEFAULT);
  if (!impl->topic || !impl->publisher) { throw std::runtime_error("Cannot create DDS topic publisher"); }
  DataWriterQos qos = DATAWRITER_QOS_DEFAULT;
  qos.reliability().kind = RELIABLE_RELIABILITY_QOS;
  qos.history().kind = KEEP_LAST_HISTORY_QOS;
  qos.history().depth = 10;
  if (durable) { qos.durability().kind = TRANSIENT_LOCAL_DURABILITY_QOS; }
  impl->writer = impl->publisher->create_datawriter(impl->topic, qos);
#else
  auto attributes = std::unique_ptr<eprosima::fastrtps::PublisherAttributes>(new eprosima::fastrtps::PublisherAttributes());
  attributes->topic.topicName = topic; attributes->topic.topicDataType = type;
  attributes->topic.topicKind = native::NO_KEY;
  attributes->qos.m_reliability.kind = eprosima::fastrtps::RELIABLE_RELIABILITY_QOS;
  attributes->topic.historyQos.kind = eprosima::fastrtps::KEEP_LAST_HISTORY_QOS;
  attributes->topic.historyQos.depth = 10;
  if (durable) { attributes->qos.m_durability.kind = eprosima::fastrtps::TRANSIENT_LOCAL_DURABILITY_QOS; }
  impl->writer = eprosima::fastrtps::Domain::createPublisher(impl->participant, *attributes);
#endif
  if (!impl->writer) { throw std::runtime_error("Cannot create DDS topic writer"); }
}
/*!
 * @if jp
 * @brief 自分のDDS端点だけを破棄する
 * @else
 * @brief Destroy only the owned DDS endpoints.
 * @endif
 */
DDSPublicationEndpoint::~DDSPublicationEndpoint() = default;
/*!
 * @if jp
 * @brief 共有DDS参加者からCDRトピックを送信する
 * @else
 * @brief Publish a CDR topic sample through the shared DDS participant.
 * @endif
 */
bool DDSPublicationEndpoint::write(ByteData& data)
{
#ifdef OPENRTM_DDS_SERVICE_FASTDDS3
  return impl->writer->write(&data) == eprosima::fastdds::dds::RETCODE_OK;
#else
  return impl->writer->write(&data);
#endif
}

}
