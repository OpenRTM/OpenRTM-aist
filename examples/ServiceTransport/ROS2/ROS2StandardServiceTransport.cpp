/*!
 * @file ROS2StandardServiceTransport.cpp
 * @if jp
 * @brief SetBool・TriggerサービスのRTC・ROS 2間アダプター
 * @else
 * @brief RTC-to-ROS 2 adapters for SetBool and Trigger services.
 * @endif
 */
#include <ROS2Transport/ROS2ServiceTransport.h>
#include <fastcdr/Cdr.h>
#include <fastcdr/FastBuffer.h>
#include <array>
#include "StandardServices.hh"
namespace
{
/*!
 * @if jp
 * @brief 動的バッファにROS互換CDRを符号化する
 * @else
 * @brief Encode ROS-compatible CDR in a growable buffer.
 * @endif
 */
template<class F> RTC::ByteData encode(F fields)
{
  eprosima::fastcdr::FastBuffer buffer;
  eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::LITTLE_ENDIANNESS,
                            eprosima::fastcdr::CdrVersion::XCDRv1);
  cdr.serialize_encapsulation(); fields(cdr);
  RTC::ByteData data;
  data.writeData(reinterpret_cast<const unsigned char*>(buffer.getBuffer()), cdr.get_serialized_data_length());
  return data;
}
/*!
 * @if jp
 * @brief 状態応答を復号する
 * @else
 * @brief Decode a status response.
 * @endif
 */
ROS2Interop::StatusResponse* response(const RTC::ByteData& data)
{
  eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(data.getBuffer()), data.getDataLength());
  eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN, eprosima::fastcdr::CdrVersion::XCDRv1);
  cdr.read_encapsulation();
  bool success; std::string message; cdr >> success >> message;
  auto result = std::make_unique<ROS2Interop::StatusResponse>();
  result->success = success; result->message = message.c_str(); return result.release();
}
/*!
 * @if jp
 * @brief 状態応答を符号化する
 * @else
 * @brief Encode a status response.
 * @endif
 */
RTC::ByteData encodeResponse(const ROS2Interop::StatusResponse& value)
{ return encode([&](auto& cdr) { cdr << bool(value.success) << std::string(value.message.in()); }); }
/*!
 * @if jp
 * @brief RTCの真偽値設定要求をROSサービスへ転送する
 * @else
 * @brief Forward RTC boolean-setting requests to the ROS service.
 * @endif
 */
class SetBoolServant : public POA_ROS2Interop::SetBoolService
{
public:
/*!
 * @if jp
 * @brief DDS状態を共有する
 * @else
 * @brief Share the DDS client state.
 * @endif
 */
explicit SetBoolServant(std::shared_ptr<ROS2Service::ClientState> state) : state(std::move(state)) {}
/*!
 * @if jp
 * @brief RTC要求をDDSへ転送する
 * @else
 * @brief Forward an RTC request over DDS.
 * @endif
 */
ROS2Interop::StatusResponse* set(CORBA::Boolean value) override
  { return response(state->call(encode([&](auto& cdr) { cdr << bool(value); }))); }
private:
  std::shared_ptr<ROS2Service::ClientState> state;
};
/*!
 * @if jp
 * @brief SetBoolサービスの型と要求・応答の変換を定義する
 * @else
 * @brief Define SetBool service types and request/reply conversions.
 * @endif
 */
struct SetBoolTraits
{
  using Interface = ROS2Interop::SetBoolService;
  using Reference = ROS2Interop::SetBoolService_var;
  using Servant = SetBoolServant;
  static constexpr const char* requestType = "std_srvs::srv::dds_::SetBool_Request_";
  static constexpr const char* responseType = "std_srvs::srv::dds_::SetBool_Response_";
/*!
 * @if jp
 * @brief DDS要求をRTCへ転送し応答を符号化する
 * @else
 * @brief Invoke the RTC service and encode its response.
 * @endif
 */
static RTC::ByteData invoke(const Reference& reference, const RTC::ByteData& data)
  {
      eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(data.getBuffer()), data.getDataLength());
      eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN, eprosima::fastcdr::CdrVersion::XCDRv1);
      cdr.read_encapsulation(); bool value; cdr >> value;
      ROS2Interop::StatusResponse_var result = reference->set(value);
      return encodeResponse(result.in());
  }
};
/*!
 * @if jp
 * @brief RTCのトリガー要求をROSサービスへ転送する
 * @else
 * @brief Forward RTC trigger requests to the ROS service.
 * @endif
 */
class TriggerServant : public POA_ROS2Interop::TriggerService
{
public:
/*!
 * @if jp
 * @brief DDS状態を共有する
 * @else
 * @brief Share the DDS client state.
 * @endif
 */
explicit TriggerServant(std::shared_ptr<ROS2Service::ClientState> state) : state(std::move(state)) {}
/*!
 * @if jp
 * @brief RTC要求をDDSへ転送する
 * @else
 * @brief Forward an RTC request over DDS.
 * @endif
 */
ROS2Interop::StatusResponse* trigger() override
  { return response(state->call(encode([&](auto& cdr) { cdr << std::uint8_t(0); }))); }
private:
  std::shared_ptr<ROS2Service::ClientState> state;
};
/*!
 * @if jp
 * @brief Triggerサービスの型と要求・応答の変換を定義する
 * @else
 * @brief Define Trigger service types and request/reply conversions.
 * @endif
 */
struct TriggerTraits
{
  using Interface = ROS2Interop::TriggerService;
  using Reference = ROS2Interop::TriggerService_var;
  using Servant = TriggerServant;
  static constexpr const char* requestType = "std_srvs::srv::dds_::Trigger_Request_";
  static constexpr const char* responseType = "std_srvs::srv::dds_::Trigger_Response_";
/*!
 * @if jp
 * @brief DDS要求をRTCへ転送し応答を符号化する
 * @else
 * @brief Invoke the RTC service and encode its response.
 * @endif
 */
static RTC::ByteData invoke(const Reference& reference, const RTC::ByteData& data)
  {
      // ROS 2 represents an empty request with a dummy uint8 field.
      eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(data.getBuffer()), data.getDataLength());
      eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN, eprosima::fastcdr::CdrVersion::XCDRv1);
      cdr.read_encapsulation(); std::uint8_t dummy; cdr >> dummy;
      ROS2Interop::StatusResponse_var result = reference->trigger();
      return encodeResponse(result.in());
  }
};
}
#ifdef _WIN32
#define ROS2_SERVICE_EXPORT __declspec(dllexport)
#else
#define ROS2_SERVICE_EXPORT
#endif
/*!
 * @if jp
 * @brief SetBoolとTriggerのファクトリを登録する
 * @else
 * @brief Register SetBool and Trigger factories.
 * @endif
 */
extern "C" ROS2_SERVICE_EXPORT void ROS2StandardServiceTransportInit(RTC::Manager* manager)
{
  RTC::DDSServiceEndpoint::initialize(*manager);
  RTC::ServiceProviderFactory::instance().addFactory("ros2:ROS2Interop::SetBoolService",
    coil::Creator<RTC::ServiceProvider, ROS2Service::Provider<SetBoolTraits>>,
    coil::Destructor<RTC::ServiceProvider, ROS2Service::Provider<SetBoolTraits>>);
  RTC::ServiceConsumerFactory::instance().addFactory("ros2:ROS2Interop::SetBoolService",
    coil::Creator<RTC::ServiceConsumer, ROS2Service::Consumer<SetBoolTraits>>,
    coil::Destructor<RTC::ServiceConsumer, ROS2Service::Consumer<SetBoolTraits>>);
  RTC::ServiceProviderFactory::instance().addFactory("ros2:ROS2Interop::TriggerService",
    coil::Creator<RTC::ServiceProvider, ROS2Service::Provider<TriggerTraits>>,
    coil::Destructor<RTC::ServiceProvider, ROS2Service::Provider<TriggerTraits>>);
  RTC::ServiceConsumerFactory::instance().addFactory("ros2:ROS2Interop::TriggerService",
    coil::Creator<RTC::ServiceConsumer, ROS2Service::Consumer<TriggerTraits>>,
    coil::Destructor<RTC::ServiceConsumer, ROS2Service::Consumer<TriggerTraits>>);
}
