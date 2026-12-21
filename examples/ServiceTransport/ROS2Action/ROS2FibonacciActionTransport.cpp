/*!
 * @file ROS2FibonacciActionTransport.cpp
 * @if jp
 * @brief Fibonacci Actionクライアントのファクトリ登録と型変換
 * @else
 * @brief Factory registration and conversions for the Fibonacci action client.
 * @endif
 */
#include <ROS2Transport/ROS2ActionTransport.h>
#include "FibonacciAction.hh"
namespace
{
class Commands;
/*!
 * @if jp
 * @brief Action固有のIDL型とCDR変換を定義する
 * @else
 * @brief Define action-specific IDL types and CDR conversions.
 * @endif
 */
struct Traits
{
  using Goal = std::int32_t;
  using Notifications = ROS2ActionInterop::FibonacciNotifications;
  using Servant = Commands;
  static constexpr const char* actionType = "action_tutorials_interfaces::action::dds_::Fibonacci_";
  /*!
   * @if jp
   * @brief ゴールの値を検証する
   * @else
   * @brief Validate the goal value.
   * @endif
   */
  static bool validGoal(const Goal& goal) { return goal >= 1 && goal <= 46; }
  /*!
   * @if jp
   * @brief ゴールの型固有部分をCDRへ書き込む
   * @else
   * @brief Write the type-specific goal payload into CDR.
   * @endif
   */
  static void writeGoal(eprosima::fastcdr::Cdr& cdr, const Goal& goal) { cdr << goal; }
  /*!
   * @if jp
   * @brief フィードバックの型固有部分を復号する
   * @else
   * @brief Decode the type-specific feedback payload.
   * @endif
   */
  static ROS2ActionInterop::IntSequence readFeedback(eprosima::fastcdr::Cdr& cdr)
  {
    std::uint32_t length = 0;
    cdr >> length;
    if (length > 47) { throw CORBA::MARSHAL(); }
    ROS2ActionInterop::IntSequence result;
    result.length(length);
    for (std::uint32_t i = 0; i < length; ++i) { std::int32_t value; cdr >> value; result[i] = value; }
    return result;
  }
  /*!
   * @if jp
   * @brief 最終結果の型固有部分を復号する
   * @else
   * @brief Decode the type-specific result payload.
   * @endif
   */
  static ROS2ActionInterop::IntSequence readResult(eprosima::fastcdr::Cdr& cdr) { return readFeedback(cdr); }
  /*!
   * @if jp
   * @brief RTC Providerへ途中経過を通知する
   * @else
   * @brief Notify the RTC provider of feedback.
   * @endif
   */
  static void notifyFeedback(ROS2ActionInterop::FibonacciNotifications_ptr target, const char* id, const ROS2ActionInterop::IntSequence& value)
  { target->feedback(id, value); }
  /*!
   * @if jp
   * @brief RTC Providerへ完了結果を通知する
   * @else
   * @brief Notify the RTC provider of the final result.
   * @endif
   */
  static void notifyResult(ROS2ActionInterop::FibonacciNotifications_ptr target, const char* id, std::int8_t status, const ROS2ActionInterop::IntSequence& value)
  { target->result(id, status, value); }
};
/*!
 * @if jp
 * @brief 型付きRTC要求をAction共通処理へ渡すServant
 * @else
 * @brief Servant forwarding typed RTC commands to common action handling.
 * @endif
 */
class Commands : public ROS2Action::CommandServant<Traits, POA_ROS2ActionInterop::FibonacciCommands>
{
  using Base = ROS2Action::CommandServant<Traits, POA_ROS2ActionInterop::FibonacciCommands>;
public:
  using Base::Base;
  /*!
   * @if jp
   * @brief RTCの要求を共通Action送信処理へ渡す
   * @else
   * @brief Pass the RTC request to common action submission.
   * @endif
   */
  char* send_goal(CORBA::Long order) override { return this->sendGoal(order); }
  /*!
   * @if jp
   * @brief RTCのキャンセルを共通処理へ渡す
   * @else
   * @brief Pass RTC cancellation to the common implementation.
   * @endif
   */
  CORBA::Boolean cancel(const char* id) override { return this->cancelGoal(id); }
};
using Provider = ROS2Action::Provider<Traits>;
using Consumer = ROS2Action::Consumer<Traits>;
}
#ifdef _WIN32
#define ACTION_EXPORT __declspec(dllexport)
#else
#define ACTION_EXPORT
#endif
/*!
 * @if jp
 * @brief 型固有の要求Providerと通知Consumerを登録する
 * @else
 * @brief Register the typed command provider and notification consumer.
 * @endif
 */
extern "C" ACTION_EXPORT void ROS2FibonacciActionTransportInit(RTC::Manager* manager)
{
  RTC::DDSServiceEndpoint::initialize(*manager);
  RTC::ServiceProviderFactory::instance().addFactory("ros2_action:ROS2ActionInterop::FibonacciCommands",
    coil::Creator<RTC::ServiceProvider, Provider>, coil::Destructor<RTC::ServiceProvider, Provider>);
  RTC::ServiceConsumerFactory::instance().addFactory("ros2_action:ROS2ActionInterop::FibonacciNotifications",
    coil::Creator<RTC::ServiceConsumer, Consumer>, coil::Destructor<RTC::ServiceConsumer, Consumer>);
}
