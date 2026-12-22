/*!
 * @file ROS2RotateAbsoluteActionServerTransport.cpp
 * @if jp
 * @brief RotateAbsolute Actionサーバーのファクトリ登録と型変換
 * @else
 * @brief Factory registration and conversions for the RotateAbsolute action server.
 * @endif
 */
#include <ROS2Transport/ROS2ActionTransport.h>
#include "RotateAbsoluteAction.hh"
#include <cmath>
namespace
{
class Notifications;
/*!
 * @if jp
 * @brief RotateAbsoluteサーバーの型変換とRTC操作を定義する
 * @else
 * @brief Define RotateAbsolute server conversions and RTC operations.
 * @endif
 */
struct Traits
{
  using Goal=float;
  using Feedback=float;
  using Result=float;
  using Commands=ROS2ActionInterop::RotateCommands;
  using Servant=Notifications;
  static constexpr const char* actionType="turtlesim::action::dds_::RotateAbsolute_";
  /*!
   * @if jp
   * @brief 浮動小数点の回転ゴールを復号する
   * @else
   * @brief Decode a floating-point rotation goal.
   * @endif
   */
  static Goal readGoal(eprosima::fastcdr::Cdr& cdr) {Goal value=0;cdr>>value;return value;}
  /*!
   * @if jp
   * @brief 回転角が有限値であることを検証する
   * @else
   * @brief Validate that the rotation angle is finite.
   * @endif
   */
  static bool validGoal(const Goal& goal) {return std::isfinite(goal);}
  /*!
   * @if jp
   * @brief RTCへ処理の開始を依頼する
   * @else
   * @brief Request execution startup from RTC.
   * @endif
   */
  static bool start(typename Commands::_ptr_type target,const Goal& value) {return target->rotate(value);}
  /*!
   * @if jp
   * @brief RTCへキャンセルを依頼する
   * @else
   * @brief Ask RTC to cancel a goal.
   * @endif
   */
  static bool cancel(typename Commands::_ptr_type target) {return target->cancel();}
  /*!
   * @if jp
   * @brief 回転角をCDRへ書く
   * @else
   * @brief Write a rotation value to CDR.
   * @endif
   */
  static void writeFeedback(eprosima::fastcdr::Cdr& cdr,const Feedback& value)
  {
    if(!std::isfinite(value)) {throw CORBA::BAD_PARAM();}
    cdr<<value;
  }
  /*!
   * @if jp
   * @brief 最終結果の回転角をCDRへ書く
   * @else
   * @brief Write the terminal rotation result to CDR.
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
class Notifications : public ROS2Action::ServerNotificationServant<Traits,POA_ROS2ActionInterop::RotateNotifications>
{
  using Base=ROS2Action::ServerNotificationServant<Traits,POA_ROS2ActionInterop::RotateNotifications>;
public:
  using Base::Base;
  /*!
   * @if jp
   * @brief RTCの途中経過をROSクライアントへ送る
   * @else
   * @brief Send RTC feedback to ROS clients.
   * @endif
   */
  void feedback(CORBA::Float value) override
  {state->publishFeedback(value);}
  /*!
   * @if jp
   * @brief RTCの最終結果をROSクライアントへ返す
   * @else
   * @brief Return RTC terminal results to ROS clients.
   * @endif
   */
  void result(CORBA::Long status,CORBA::Float value) override
  {if(status<4 || status>6) {throw CORBA::BAD_PARAM();}state->finish(static_cast<std::int8_t>(status),value);}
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
extern "C" ACTION_EXPORT void ROS2RotateAbsoluteActionServerTransportInit(RTC::Manager* manager)
{
  RTC::DDSServiceEndpoint::initialize(*manager);
  RTC::ServiceProviderFactory::instance().addFactory("ros2_action_server:ROS2ActionInterop::RotateNotifications",
    coil::Creator<RTC::ServiceProvider,Provider>,coil::Destructor<RTC::ServiceProvider,Provider>);
  RTC::ServiceConsumerFactory::instance().addFactory("ros2_action_server:ROS2ActionInterop::RotateCommands",
    coil::Creator<RTC::ServiceConsumer,Consumer>,coil::Destructor<RTC::ServiceConsumer,Consumer>);
}
