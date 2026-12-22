/*!
 * @file ROS2AddTwoIntsServiceTransport.cpp
 * @if jp
 * @brief AddTwoIntsサービスのRTC・ROS 2間アダプター
 * @else
 * @brief RTC-to-ROS 2 adapters for the AddTwoInts service.
 * @endif
 */
#include <ROS2Transport/ROS2ServiceTransport.h>
#include <fastcdr/Cdr.h>
#include <fastcdr/FastBuffer.h>
#include <array>
#include "AddTwoInts.hh"
namespace
{
  constexpr const char* requestType = "example_interfaces::srv::dds_::AddTwoInts_Request_";
  constexpr const char* responseType = "example_interfaces::srv::dds_::AddTwoInts_Response_";
  /*!
   * @if jp
   * @brief 要求または応答をROS互換のCDRへ変換する
   * @else
   * @brief Encode a request or response as ROS-compatible CDR.
   * @endif
   */
  RTC::ByteData encode(std::int64_t a, std::int64_t b, bool request)
  {
    std::array<char, 32> bytes{};
    eprosima::fastcdr::FastBuffer buffer(bytes.data(), bytes.size());
    eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::LITTLE_ENDIANNESS,
                              eprosima::fastcdr::CdrVersion::XCDRv1);
    cdr.serialize_encapsulation();
    cdr << a;
    if (request) { cdr << b; }
    RTC::ByteData result;
    result.writeData(reinterpret_cast<const unsigned char*>(bytes.data()), cdr.get_serialized_data_length());
    return result;
  }
  /*!
   * @if jp
   * @brief ROS互換のCDRから64ビット引数を取得する
   * @else
   * @brief Decode signed 64-bit values from ROS-compatible CDR.
   * @endif
   */
  std::pair<std::int64_t, std::int64_t> decode(const RTC::ByteData& data, bool request)
  {
    eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(data.getBuffer()), data.getDataLength());
    eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN, eprosima::fastcdr::CdrVersion::XCDRv1);
    cdr.read_encapsulation();
    std::int64_t a = 0, b = 0;
    cdr >> a;
    if (request) { cdr >> b; }
    return {a, b};
  }
  /*!
   * @if jp
   * @brief RTCからの型付き呼び出しを外部サービスへ転送するServant
   * @else
   * @brief Servant forwarding typed RTC calls to an external service.
   * @endif
   */
  class ClientServant : public POA_ROS2Interop::AddTwoIntsService
  {
  public:
    /*!
     * @if jp
     * @brief DDSクライアントの状態を共有する
     * @else
     * @brief Share ownership of the DDS client state.
     * @endif
     */
    explicit ClientServant(std::shared_ptr<ROS2Service::ClientState> state) : state(std::move(state)) {}
    /*!
     * @if jp
     * @brief RTCから届いた要求をDDSへ転送する
     * @else
     * @brief Forward an RTC request over DDS.
     * @endif
     */
    CORBA::LongLong add(CORBA::LongLong a, CORBA::LongLong b) override { return decode(state->call(encode(a, b, true)), false).first; }
  private:
    std::shared_ptr<ROS2Service::ClientState> state;
  };
  /*!
   * @if jp
   * @brief サービス型と要求・応答の変換規約を定義する
   * @else
   * @brief Define service types and request/reply conversion contracts.
   * @endif
   */
  struct Traits
  {
    using Interface = ROS2Interop::AddTwoIntsService;
    using Reference = ROS2Interop::AddTwoIntsService_var;
    using Servant = ClientServant;
    static constexpr const char* requestType = ::requestType;
    static constexpr const char* responseType = ::responseType;
    /*!
     * @if jp
     * @brief DDS要求をRTCへ転送し応答を符号化する
     * @else
     * @brief Invoke the RTC service and encode its response.
     * @endif
     */
    static RTC::ByteData invoke(const Reference& reference, const RTC::ByteData& data)
    {
      const auto values = decode(data, true);
      return encode(reference->add(values.first, values.second), 0, false);
    }
  };
  using Provider = ROS2Service::Provider<Traits>;
  using Consumer = ROS2Service::Consumer<Traits>;

}
#ifdef _WIN32
#define ROS2_SERVICE_EXPORT __declspec(dllexport)
#else
#define ROS2_SERVICE_EXPORT
#endif
extern "C"
{
  ROS2_SERVICE_EXPORT void ROS2AddTwoIntsServiceTransportInit(RTC::Manager*);
  /*!
   * @if jp
   * @brief 既存DDS基盤を使うサービスProviderとConsumerを登録する
   * @else
   * @brief Register service provider and consumer factories using the existing DDS backend.
   * @endif
   */
  ROS2_SERVICE_EXPORT void ROS2AddTwoIntsServiceTransportInit(RTC::Manager* manager)
  {
    RTC::DDSServiceEndpoint::initialize(*manager);
    const std::string key = "ros2:ROS2Interop::AddTwoIntsService";
    RTC::ServiceProviderFactory::instance().addFactory(key,
      coil::Creator<RTC::ServiceProvider, Provider>, coil::Destructor<RTC::ServiceProvider, Provider>);
    RTC::ServiceConsumerFactory::instance().addFactory(key,
      coil::Creator<RTC::ServiceConsumer, Consumer>, coil::Destructor<RTC::ServiceConsumer, Consumer>);
  }
}
