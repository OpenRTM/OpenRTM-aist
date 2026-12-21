/*!
 * @file MinimalServiceDemo.cpp
 * @if jp
 * @brief ローカル応答と周期呼び出しを行うサービス相互運用デモ
 * @else
 * @brief Service interoperability demo with local responses and periodic calls.
 * @endif
 */
#include <rtm/CorbaPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include "MinimalEcho.hh"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace {
/*!
 * @if jp
 * @brief 操作の失敗を通知する
 * @else
 * @brief Report an operation failure.
 * @endif
 */
void check(bool ok, const char* message) { if (!ok) { throw std::runtime_error(message); } }
/*!
 * @if jp
 * @brief 文字列応答を返すRTCサービス実装
 * @else
 * @brief RTC service implementation returning a string response.
 * @endif
 */
class Echo : public POA_Minimal::EchoService {
public:
  /*!
   * @if jp
   * @brief 周期Consumerからの要求に応答する
   * @else
   * @brief Respond to requests from the periodic consumer.
   * @endif
   */
  char* echo(const char* value) override {
    std::cout << "RTC Provider called: " << value << std::endl;
    return CORBA::string_dup((std::string("rtc: ") + value).c_str());
  }
};
/*!
 * @if jp
 * @brief 相手ポートなしのコネクタ設定を作る
 * @else
 * @brief Create connector settings without a peer port.
 * @endif
 */
RTC::ConnectorProfile profile(const char* name) {
  RTC::ConnectorProfile p; p.name=name; p.connector_id=""; p.ports.length(0);
  coil::Properties options; options["service.interface_type"]="minimal";
  options["service.interval_ms"]="200";
  NVUtil::copyFromProperties(p.properties,options); return p;
}
/*!
 * @if jp
 * @brief ローカル応答と周期呼び出しを独立に実行する
 * @else
 * @brief Demonstrate the local response and periodic invocation independently.
 * @endif
 */
void demonstrate() {
  // Generated Provider: no external endpoint or generated Consumer is needed.
  {
    RTC::CorbaPort port("local_client");
    RTC::CorbaConsumer<Minimal::EchoService> client;
    check(port.registerConsumer("echo","Minimal::EchoService",client),"register Consumer");
    auto p=profile("local_echo");
    check(port.connect(p)==RTC::RTC_OK,"connect generated Provider");
    CORBA::String_var reply=client->echo("OpenRTM");
    std::cout << "Local Provider returned: " << reply.in() << std::endl;
    check(port.disconnect(p.connector_id)==RTC::RTC_OK,"disconnect generated Provider");
  }
  // Generated Consumer: its own thread calls the RTC Provider every 200 ms.
  {
    PortableServer::Servant_var<Echo> implementation=new Echo;
    RTC::CorbaPort port("periodic_server");
    check(port.registerProvider("echo","Minimal::EchoService",*implementation),"register Provider");
    port.activateInterfaces();
    auto p=profile("periodic_echo");
    check(port.connect(p)==RTC::RTC_OK,"connect generated Consumer");
    std::this_thread::sleep_for(std::chrono::seconds(1));
    check(port.disconnect(p.connector_id)==RTC::RTC_OK,"disconnect and stop thread");
    port.deactivateInterfaces();
    std::cout << "Periodic Consumer stopped" << std::endl;
  }
}
}
/*!
 * @if jp
 * @brief モジュールを動的ロードして最小サンプルを実行する
 * @else
 * @brief Load the adapter module dynamically and run the minimal sample.
 * @endif
 */
int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "Usage: MinimalServiceDemo <MinimalServiceTransport module>" << std::endl;
    return 2;
  }
  const char* args[] = {"MinimalServiceDemo", "-o", "manager.corba_servant:NO", "-o", "naming.enable:NO",
    "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(sizeof(args) / sizeof(args[0]), const_cast<char**>(args));
  manager->activateManager();
  manager->runManager(true);
  int result = 0;
  {
    coil::DynamicLib module(argv[1]);
    try {
      auto init = reinterpret_cast<void (*)(RTC::Manager*)>(module.symbol("MinimalServiceTransportInit"));
      check(init != nullptr, "cannot load MinimalServiceTransportInit");
      init(manager);
      demonstrate();
    } catch (const CORBA::Exception& error) {
      std::cerr << error._name() << std::endl;
      result = 1;
    } catch (const std::exception& error) {
      std::cerr << error.what() << std::endl;
      result = 1;
    }
    // Remove factory callbacks before unloading the dynamic library.
    RTC::ServiceProviderFactory::instance().removeFactory("minimal:Minimal::EchoService");
    RTC::ServiceConsumerFactory::instance().removeFactory("minimal:Minimal::EchoService");
  }
  RTC::Manager::terminate();
  manager->join();
  return result;
}
