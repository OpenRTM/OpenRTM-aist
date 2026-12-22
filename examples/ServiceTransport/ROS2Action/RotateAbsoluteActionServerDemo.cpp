/*!
 * @file RotateAbsoluteActionServerDemo.cpp
 * @if jp
 * @brief ROSクライアントから要求を受けるRTCサーバーデモ
 * @else
 * @brief RTC server demo receiving requests from ROS clients.
 * @endif
 */
#include <rtm/CorbaPort.h>
#include <rtm/Manager.h>
#include <rtm/ServiceTransport.h>
#include <rtm/NVUtil.h>
#include "RotateAbsoluteActionServer.h"
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stdexcept>

/*!
 * @if jp
 * @brief 1つのサービスポートでAction要求と通知を実行する
 * @else
 * @brief Exchange action commands and notifications through one service port.
 * @endif
 */
int main(int argc, char** argv)
{
  if (argc != 2) { std::cerr << "Usage: RotateAbsoluteActionServerDemo <module>" << std::endl; return 2; }
  const char* args[] = {"RotateAbsoluteActionServerDemo", "-o", "naming.enable:NO", "-o", "manager.corba_servant:NO",
    "-o", "manager.modules.abs_path_allowed:YES", "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(sizeof(args)/sizeof(args[0]), const_cast<char**>(args));
  manager->activateManager(); manager->runManager(true);
  int result = 0;
  try
  {
    if (manager->load(argv[1], "ROS2RotateAbsoluteActionServerTransportInit") != RTC::RTC_OK)
    { throw std::runtime_error("module load failed (use a module name in the load path)"); }
    PortableServer::Servant_var<RotateAbsoluteActionServer> server = new RotateAbsoluteActionServer;
    RTC::CorbaPort port("action");
    port.registerConsumer("notifications", "ROS2ActionInterop::RotateNotifications", server->notifications);
    port.registerProvider("commands", "ROS2ActionInterop::RotateCommands", *server);
    port.activateInterfaces();
    RTC::ConnectorProfile profile;
    profile.name = "rotation"; profile.connector_id = ""; profile.ports.length(0);
    coil::Properties options;
    options["service.interface_type"] = "ros2_action_server";
    options["service.endpoint"] = "/openrtm_rotate_absolute";
    options["service.action_pair"] = "demo_action";
    NVUtil::copyFromProperties(profile.properties, options);
    if (port.connect(profile) != RTC::RTC_OK) { throw std::runtime_error("connect failed"); }
    std::cout << "READY /openrtm_rotate_absolute" << std::endl;
    std::string line;
    while (std::getline(std::cin,line) && line!="quit") {}
    server->stop();
    port.disconnect(profile.connector_id);
    port.deactivateInterfaces();
  }
  catch (const CORBA::Exception& error) { std::cerr << error._name() << std::endl; result = 1; }
  catch (const std::exception& error) { std::cerr << error.what() << std::endl; result = 1; }
  RTC::ServiceProviderFactory::instance().removeFactory("ros2_action_server:ROS2ActionInterop::RotateNotifications");
  RTC::ServiceConsumerFactory::instance().removeFactory("ros2_action_server:ROS2ActionInterop::RotateCommands");
  // All ports and factory callbacks are gone before Manager unloads the module.
  RTC::Manager::terminate(); manager->join();
  return result;
}
