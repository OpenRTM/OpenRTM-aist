/*!
 * @file DDSServiceEndpoint.h
 * @if jp
 * @brief 共有DDS参加者の要求・応答とCDRトピック端点
 * @else
 * @brief Request/reply and raw CDR topic endpoints on the shared DDS participant.
 * @endif
 */
#ifndef RTC_DDS_SERVICE_ENDPOINT_H
#define RTC_DDS_SERVICE_ENDPOINT_H
#include <rtm/ByteData.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#if defined(_WIN32)
#if defined(DDS_SERVICE_BUILD)
#define DDS_SERVICE_API __declspec(dllexport)
#else
#define DDS_SERVICE_API __declspec(dllimport)
#endif
#else
#define DDS_SERVICE_API
#endif
namespace RTC
{
  class Manager;
  /*!
   * @if jp
   * @brief DDSの要求と応答を照合する識別子
   * @else
   * @brief Identity correlating DDS requests and replies.
   * @endif
   */
  struct DDSServiceIdentity
  {
    std::array<std::uint8_t, 16> guid{};
    std::int64_t sequence{0};
    /*!
     * @if jp
     * @brief 同じ要求への応答かを判定する
     * @else
     * @brief Check whether identities refer to the same request.
     * @endif
     */
    bool operator==(const DDSServiceIdentity& rhs) const { return guid == rhs.guid && sequence == rhs.sequence; }
  };
  /*!
   * @if jp
   * @brief 共有DDS参加者を使用する要求・応答端点
   * @else
   * @brief Request/reply endpoint using the shared DDS participant.
   * @endif
   */
  class DDSServiceEndpoint
  {
  public:
    /*!
     * @if jp
     * @brief 既存DDS通信モジュールの参加者を初期化する
     * @else
     * @brief Initialize the existing DDS transport participant.
     * @endif
     */
    static DDS_SERVICE_API void initialize(Manager& manager);
    /*!
     * @if jp
     * @brief 使用する既存DDS通信モジュール名を返す
     * @else
     * @brief Return the existing DDS backend module name.
     * @endif
     */
    static DDS_SERVICE_API const char* backend();
    /*!
     * @if jp
     * @brief 既存参加者へサービスの要求・応答端点を追加する
     * @else
     * @brief Add request/reply endpoints to the existing participant.
     * @endif
     */
    DDS_SERVICE_API DDSServiceEndpoint(bool server, const std::string& service,
                       const std::string& requestType, const std::string& responseType);
    /*!
     * @if jp
     * @brief 自サービスの端点だけを削除する
     * @else
     * @brief Remove only this service's endpoints.
     * @endif
     */
    DDS_SERVICE_API ~DDSServiceEndpoint();
    /*!
     * @if jp
     * @brief ReaderとWriterの両方の相手が発見されるまで待つ
     * @else
     * @brief Wait until peers match both reader and writer.
     * @endif
     */
    DDS_SERVICE_API bool waitMatched(std::chrono::milliseconds timeout);
    /*!
     * @if jp
     * @brief 要求IDを付けて要求を送信する
     * @else
     * @brief Send a request and return its correlation identity.
     * @endif
     */
    DDS_SERVICE_API bool request(ByteData& data, DDSServiceIdentity& identity);
    /*!
     * @if jp
     * @brief 対応する要求IDを付けて応答を送信する
     * @else
     * @brief Send a response with its request correlation identity.
     * @endif
     */
    DDS_SERVICE_API bool reply(ByteData& data, const DDSServiceIdentity& identity);
    /*!
     * @if jp
     * @brief 要求または応答と対応IDを受信する
     * @else
     * @brief Receive a request or reply with its correlation identity.
     * @endif
     */
    DDS_SERVICE_API bool take(ByteData& data, DDSServiceIdentity& identity, std::chrono::milliseconds timeout);
    /*!
     * @if jp
     * @brief 共有しているDDS参加者を識別する
     * @else
     * @brief Identify the shared DDS participant.
     * @endif
     */
    DDS_SERVICE_API const void* participant() const;
    /*!
     * @if jp
     * @brief 端点資源のコピー構築を禁止する
     * @else
     * @brief Prevent copy construction of endpoint resources.
     * @endif
     */
    DDSServiceEndpoint(const DDSServiceEndpoint&) = delete;
    /*!
     * @if jp
     * @brief 端点資源のコピー代入を禁止する
     * @else
     * @brief Prevent copy assignment of endpoint resources.
     * @endif
     */
    DDSServiceEndpoint& operator=(const DDSServiceEndpoint&) = delete;
  private:
    class Impl;
    std::unique_ptr<Impl> impl;
  };
  /*!
   * @if jp
   * @brief 既存DDS参加者を共有して生のCDRトピックを受信する
   * @else
   * @brief Receive raw CDR topics using the existing DDS participant.
   * @endif
   */
  class DDSSubscriptionEndpoint
  {
  public:
    /*!
     * @if jp
     * @brief 指定したDDSトピック名と型名で受信端点を作る
     * @else
     * @brief Create a reader for the specified DDS topic and type names.
     * @endif
     */
    DDS_SERVICE_API DDSSubscriptionEndpoint(const std::string& topic, const std::string& type);
    /*!
     * @if jp
     * @brief 共有参加者を停止せず、この受信端点だけを解放する
     * @else
     * @brief Release this reader without stopping the shared participant.
     * @endif
     */
    DDS_SERVICE_API ~DDSSubscriptionEndpoint();
    /*!
     * @if jp
     * @brief 期限内に受信したCDRを取得する（ゼロは非待機）
     * @else
     * @brief Take CDR data within the timeout; zero means nonblocking.
     * @endif
     */
    DDS_SERVICE_API bool take(ByteData& data, std::chrono::milliseconds timeout);
    /*!
     * @if jp
     * @brief 共有するDDS参加者の識別子を返す
     * @else
     * @brief Return the identity of the shared DDS participant.
     * @endif
     */
    DDS_SERVICE_API const void* participant() const;
    /*!
     * @if jp
     * @brief 端点資源のコピー構築を禁止する
     * @else
     * @brief Prevent copy construction of endpoint resources.
     * @endif
     */
    DDSSubscriptionEndpoint(const DDSSubscriptionEndpoint&) = delete;
    /*!
     * @if jp
     * @brief 端点資源のコピー代入を禁止する
     * @else
     * @brief Prevent copy assignment of endpoint resources.
     * @endif
     */
    DDSSubscriptionEndpoint& operator=(const DDSSubscriptionEndpoint&) = delete;
  private:
    class Impl;
    std::unique_ptr<Impl> impl;
  };

/*!
 * @if jp
 * @brief 共有DDS参加者でCDRトピックを送信する
 * @else
 * @brief Publish raw CDR topics on the shared DDS participant.
 * @endif
 */
class DDSPublicationEndpoint
{
public:
  /*!
   * @if jp
   * @brief 送信端点を作る。statusには永続性を指定する
   * @else
   * @brief Create a publisher; enable durability for status topics.
   * @endif
   */
  DDS_SERVICE_API DDSPublicationEndpoint(const std::string& topic, const std::string& type, bool durable = false);
  /*!
   * @if jp
   * @brief 自分の送信端点だけを破棄する
   * @else
   * @brief Destroy only the owned publication endpoint.
   * @endif
   */
  DDS_SERVICE_API ~DDSPublicationEndpoint();
  /*!
   * @if jp
   * @brief CDRを送信する
   * @else
   * @brief Publish a CDR sample.
   * @endif
   */
  DDS_SERVICE_API bool write(ByteData& data);
  /*!
   * @if jp
   * @brief 端点資源のコピー構築を禁止する
   * @else
   * @brief Prevent copy construction of endpoint resources.
   * @endif
   */
  DDSPublicationEndpoint(const DDSPublicationEndpoint&) = delete;
  /*!
   * @if jp
   * @brief 端点資源のコピー代入を禁止する
   * @else
   * @brief Prevent copy assignment of endpoint resources.
   * @endif
   */
  DDSPublicationEndpoint& operator=(const DDSPublicationEndpoint&) = delete;
private:
  class Impl;
  std::unique_ptr<Impl> impl;
};

}
#endif
