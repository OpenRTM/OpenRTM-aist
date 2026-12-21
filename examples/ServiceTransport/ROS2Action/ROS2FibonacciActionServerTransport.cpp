/*!
 * @file ROS2FibonacciActionServerTransport.cpp
 * @if jp
 * @brief Fibonacci Actionサーバーのファクトリ登録と型変換
 * @else
 * @brief Factory registration and conversions for the Fibonacci action server.
 * @endif
 */
#include <ROS2Transport/ROS2ActionTransport.h>
#include "FibonacciAction.hh"
namespace
{
class Notifications;
/*!
 * @if jp
 * @brief Fibonacciサーバーの型変換とRTC操作を定義する
 * @else
 * @brief Define Fibonacci server conversions and RTC operations.
 * @endif
 */
struct Traits
{
  using Goal=std::int32_t;
  using Feedback=ROS2ActionInterop::IntSequence;
  using Result=ROS2ActionInterop::IntSequence;
  using Commands=ROS2ActionInterop::FibonacciServerCommands;
  using Servant=Notifications;
  static constexpr const char* actionType="action_tutorials_interfaces::action::dds_::Fibonacci_";
  /*!
   * @if jp
   * @brief 整数のゴールを復号する
   * @else
   * @brief Decode an integer goal.
   * @endif
   */
  static Goal readGoal(eprosima::fastcdr::Cdr& cdr) {Goal value=0;cdr>>value;return value;}
  /*!
   * @if jp
   * @brief 整数列がオーバーフローしない要求範囲を検証する
   * @else
   * @brief Validate the goal range to avoid integer sequence overflow.
   * @endif
   */
  static bool validGoal(const Goal& goal) {return goal>=1 && goal<=46;}
  /*!
   * @if jp
   * @brief RTCへゴールの受理判断を依頼する
   * @else
   * @brief Ask RTC whether to accept a goal.
   * @endif
   */
  static bool accept(typename Commands::_ptr_type target,const char* id,const Goal& value) {return target->accept(id,value);}
  /*!
   * @if jp
   * @brief RTCへキャンセルを依頼する
   * @else
   * @brief Ask RTC to cancel a goal.
   * @endif
   */
  static bool cancel(typename Commands::_ptr_type target,const char* id) {return target->cancel(id);}
  /*!
   * @if jp
   * @brief 整数列をCDRへ書く
   * @else
   * @brief Write an integer sequence to CDR.
   * @endif
   */
  static void writeFeedback(eprosima::fastcdr::Cdr& cdr,const Feedback& value)
  {
    if(value.length()>47) {throw CORBA::BAD_PARAM();}
    cdr<<static_cast<std::uint32_t>(value.length());
    for(CORBA::ULong i=0;i<value.length();++i) {cdr<<static_cast<std::int32_t>(value[i]);}
  }
  /*!
   * @if jp
   * @brief 最終結果の整数列をCDRへ書く
   * @else
   * @brief Write the terminal result sequence to CDR.
   * @endif
   */
  static void writeResult(eprosima::fastcdr::Cdr& cdr,const Result& value) {writeFeedback(cdr,value);}
};
/*!
 * @if jp
 * @brief 型付きAction通知を処理するRTC Servant
 * @else
 * @brief RTC servant handling typed action notifications.
 * @endif
 */
class Notifications : public ROS2Action::ServerNotificationServant<Traits,POA_ROS2ActionInterop::FibonacciNotifications>
{
  using Base=ROS2Action::ServerNotificationServant<Traits,POA_ROS2ActionInterop::FibonacciNotifications>;
public:
  using Base::Base;
  /*!
   * @if jp
   * @brief RTCの途中経過をROSクライアントへ送る
   * @else
   * @brief Send RTC feedback to ROS clients.
   * @endif
   */
  void feedback(const char* id,const ROS2ActionInterop::IntSequence& values) override
  {state->publishFeedback(id,values);}
  /*!
   * @if jp
   * @brief RTCの最終結果をROSクライアントへ返す
   * @else
   * @brief Return RTC terminal results to ROS clients.
   * @endif
   */
  void result(const char* id,CORBA::Long status,const ROS2ActionInterop::IntSequence& values) override
  {if(status<4 || status>6) {throw CORBA::BAD_PARAM();}state->finish(id,static_cast<std::int8_t>(status),values);}
};
using Provider=ROS2Action::ServerProvider<Traits>;
using Consumer=ROS2Action::ServerConsumer<Traits>;
}
#ifdef _WIN32
#define ACTION_EXPORT __declspec(dllexport)
#else
#define ACTION_EXPORT
#endif
/*!
 * @if jp
 * @brief RTCをActionサーバーにする通知Providerと要求Consumerを登録する
 * @else
 * @brief Register notification provider and command consumer for an RTC action server.
 * @endif
 */
extern "C" ACTION_EXPORT void ROS2FibonacciActionServerTransportInit(RTC::Manager* manager)
{
  RTC::DDSServiceEndpoint::initialize(*manager);
  RTC::ServiceProviderFactory::instance().addFactory("ros2_action_server:ROS2ActionInterop::FibonacciNotifications",
    coil::Creator<RTC::ServiceProvider,Provider>,coil::Destructor<RTC::ServiceProvider,Provider>);
  RTC::ServiceConsumerFactory::instance().addFactory("ros2_action_server:ROS2ActionInterop::FibonacciServerCommands",
    coil::Creator<RTC::ServiceConsumer,Consumer>,coil::Destructor<RTC::ServiceConsumer,Consumer>);
}
