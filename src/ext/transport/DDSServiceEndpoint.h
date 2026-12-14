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
  class DDS_SERVICE_API DDSServiceEndpoint
  {
  public:
    /*!
     * @if jp
     * @brief 既存DDS通信モジュールの参加者を初期化する
     * @else
     * @brief Initialize the existing DDS transport participant.
     * @endif
     */
    static void initialize(Manager& manager);
    /*!
     * @if jp
     * @brief 使用する既存DDS通信モジュール名を返す
     * @else
     * @brief Return the existing DDS backend module name.
     * @endif
     */
    static const char* backend();
    /*!
     * @if jp
     * @brief 既存参加者へサービスの要求・応答端点を追加する
     * @else
     * @brief Add request/reply endpoints to the existing participant.
     * @endif
     */
    DDSServiceEndpoint(bool server, const std::string& service,
                       const std::string& requestType, const std::string& responseType);
    /*!
     * @if jp
     * @brief 自サービスの端点だけを削除する
     * @else
     * @brief Remove only this service's endpoints.
     * @endif
     */
    ~DDSServiceEndpoint();
    /*!
     * @if jp
     * @brief ReaderとWriterの両方の相手が発見されるまで待つ
     * @else
     * @brief Wait until peers match both reader and writer.
     * @endif
     */
    bool waitMatched(std::chrono::milliseconds timeout);
    /*!
     * @if jp
     * @brief 要求IDを付けて要求を送信する
     * @else
     * @brief Send a request and return its correlation identity.
     * @endif
     */
    bool request(ByteData& data, DDSServiceIdentity& identity);
    /*!
     * @if jp
     * @brief 対応する要求IDを付けて応答を送信する
     * @else
     * @brief Send a response with its request correlation identity.
     * @endif
     */
    bool reply(ByteData& data, const DDSServiceIdentity& identity);
    /*!
     * @if jp
     * @brief 要求または応答と対応IDを受信する
     * @else
     * @brief Receive a request or reply with its correlation identity.
     * @endif
     */
    bool take(ByteData& data, DDSServiceIdentity& identity, std::chrono::milliseconds timeout);
    /*!
     * @if jp
     * @brief 共有しているDDS参加者を識別する
     * @else
     * @brief Identify the shared DDS participant.
     * @endif
     */
    const void* participant() const;
    DDSServiceEndpoint(const DDSServiceEndpoint&) = delete;
    DDSServiceEndpoint& operator=(const DDSServiceEndpoint&) = delete;
  private:
    class Impl;
    std::unique_ptr<Impl> impl;
  };
}
#endif
