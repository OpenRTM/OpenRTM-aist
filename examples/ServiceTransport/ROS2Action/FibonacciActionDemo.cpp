/*!
 * @file FibonacciActionDemo.cpp
 * @if jp
 * @brief RTCクライアントからFibonacci Actionを呼ぶデモ
 * @else
 * @brief Demo invoking the Fibonacci action from an RTC client.
 * @endif
 */
#include <rtm/CorbaPort.h>
#include <rtm/Manager.h>
#include <rtm/ServiceTransport.h>
#include <rtm/NVUtil.h>
#include "FibonacciAction.hh"
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stdexcept>

namespace
{
/*!
 * @if jp
 * @brief 型付きAction通知を処理するRTC Servant
 * @else
 * @brief RTC servant handling typed action notifications.
 * @endif
 */
class Notifications : public POA_ROS2ActionInterop::FibonacciNotifications
{
public:
  std::mutex mutex;
  std::condition_variable changed;
  bool finished{false};
  CORBA::Long status{0};
  /*!
   * @if jp
   * @brief ROSの途中経過を表示する
   * @else
   * @brief Display intermediate ROS feedback.
   * @endif
   */
  void feedback(const char* id, const ROS2ActionInterop::IntSequence& values) override
  {
    std::cout << "feedback " << id << ":";
    for (CORBA::ULong i = 0; i < values.length(); ++i) { std::cout << ' ' << values[i]; }
    std::cout << std::endl;
  }
  /*!
   * @if jp
   * @brief ROSの完了結果を表示し待機中の呼び出し元へ通知する
   * @else
   * @brief Display the ROS result and wake the waiting caller.
   * @endif
   */
  void result(const char* id, CORBA::Long code, const ROS2ActionInterop::IntSequence& values) override
  {
    std::cout << "result " << id << " status=" << code << ":";
    for (CORBA::ULong i = 0; i < values.length(); ++i) { std::cout << ' ' << values[i]; }
    std::cout << std::endl;
    std::lock_guard<std::mutex> guard(mutex);
    status = code;
    finished = true;
    changed.notify_all();
  }
};
}
/*!
 * @if jp
 * @brief 1つのサービスポートでAction要求と通知を実行する
 * @else
 * @brief Exchange action commands and notifications through one service port.
 * @endif
 */
int main(int argc, char** argv)
{
  if (argc != 2) { std::cerr << "Usage: FibonacciActionDemo <module>" << std::endl; return 2; }
  const char* args[] = {"FibonacciActionDemo", "-o", "naming.enable:NO", "-o", "manager.corba_servant:NO",
    "-o", "manager.modules.abs_path_allowed:YES", "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(sizeof(args)/sizeof(args[0]), const_cast<char**>(args));
  manager->activateManager(); manager->runManager(true);
  int result = 0;
  try
  {
    if (manager->load(argv[1], "ROS2FibonacciActionTransportInit") != RTC::RTC_OK)
    { throw std::runtime_error("module load failed (use a module name in the load path)"); }
    RTC::CorbaConsumer<ROS2ActionInterop::FibonacciCommands> commands;
    PortableServer::Servant_var<Notifications> notifications = new Notifications;
    RTC::CorbaPort port("action");
    port.registerConsumer("commands", "ROS2ActionInterop::FibonacciCommands", commands);
    port.registerProvider("notifications", "ROS2ActionInterop::FibonacciNotifications", *notifications);
    port.activateInterfaces();
    RTC::ConnectorProfile profile;
    profile.name = "fibonacci"; profile.connector_id = ""; profile.ports.length(0);
    coil::Properties options;
    options["service.interface_type"] = "ros2_action";
    options["service.endpoint"] = "/openrtm_fibonacci";
    options["service.action_pair"] = "demo_action";
    NVUtil::copyFromProperties(profile.properties, options);
    if (port.connect(profile) != RTC::RTC_OK) { throw std::runtime_error("connect failed"); }
    CORBA::String_var id = commands->send_goal(5);
    std::cout << "accepted " << id.in() << std::endl;
    {
      std::unique_lock<std::mutex> guard(notifications->mutex);
      if (!notifications->changed.wait_for(guard, std::chrono::seconds(30), [&] { return notifications->finished; }))
      { throw std::runtime_error("action result timeout"); }
      if (notifications->status != 4) { throw std::runtime_error("action did not succeed"); }
    }
    port.disconnect(profile.connector_id);
    port.deactivateInterfaces();
  }
  catch (const CORBA::Exception& error) { std::cerr << error._name() << std::endl; result = 1; }
  catch (const std::exception& error) { std::cerr << error.what() << std::endl; result = 1; }
  RTC::ServiceProviderFactory::instance().removeFactory("ros2_action:ROS2ActionInterop::FibonacciCommands");
  RTC::ServiceConsumerFactory::instance().removeFactory("ros2_action:ROS2ActionInterop::FibonacciNotifications");
  // All ports and factory callbacks are gone before Manager unloads the module.
  RTC::Manager::terminate(); manager->join();
  return result;
}
