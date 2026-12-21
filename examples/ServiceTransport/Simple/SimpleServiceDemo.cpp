/*!
 * @file SimpleServiceDemo.cpp
 * @if jp
 * @brief ループバックサービス相互運用のデモ
 * @else
 * @brief Loopback service interoperability demo.
 * @endif
 */
#include <rtm/CorbaPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include "ServiceInterop.hh"
#include <iostream>
#include <stdexcept>

namespace {
/*!
 * @if jp
 * @brief 失敗時に説明付きの例外を送出する
 * @else
 * @brief Throw an explanatory exception on failure.
 * @endif
 */
void check(bool ok, const char* message) {
  if (!ok) { throw std::runtime_error(message); }
}

// This is the business service that would normally belong to an RTC.
/*!
 * @if jp
 * @brief 文字列応答を返すRTCサービス実装
 * @else
 * @brief RTC service implementation returning a string response.
 * @endif
 */
class Echo : public POA_Interop::EchoService {
public:
  /*!
   * @if jp
   * @brief 受信文字列に接頭辞を付けて返す
   * @else
   * @brief Return the received string with a prefix.
   * @endif
   */
  char* echo(const char* value) override {
    std::cout << "RTC Provider: echo(" << value << ")" << std::endl;
    return CORBA::string_dup((std::string("Hello, ") + value).c_str());
  }
};

/*!
 * @if jp
 * @brief 相手ポートを指定せずアダプターを選択する
 * @else
 * @brief Select adapters without specifying a peer port.
 * @endif
 */
RTC::ConnectorProfile profile(const char* name) {
  RTC::ConnectorProfile p;
  p.name = name;
  p.connector_id = "";
  p.ports.length(0);
  coil::Properties options;
  options["service.interface_type"] = "loopback";
  options["service.endpoint"] = "hello_service";
  NVUtil::copyFromProperties(p.properties, options);
  return p;
}

/*!
 * @if jp
 * @brief 接続・要求・切断による生成ProviderとConsumerの動作を示す
 * @else
 * @brief Demonstrate generated providers and consumers through connect, call and disconnect.
 * @endif
 */
void demonstrate() {
  PortableServer::Servant_var<Echo> implementation = new Echo;
  RTC::CorbaConsumer<Interop::EchoService> client;
  RTC::CorbaPort serverPort("server"), clientPort("client");
  check(serverPort.registerProvider("echo", "Interop::EchoService", *implementation), "register RTC Provider");
  check(clientPort.registerConsumer("echo", "Interop::EchoService", client), "register RTC Consumer");
  serverPort.activateInterfaces();

  auto& providers = RTC::ServiceProviderFactory::instance();
  auto& consumers = RTC::ServiceConsumerFactory::instance();
  const auto initialProviders = providers.createdObjects().size();
  const auto initialConsumers = consumers.createdObjects().size();
  check(CORBA::is_nil(client.getObject()), "Consumer must be unbound before connect");

  // The server-side connector creates a Consumer that invokes the RTC Provider.
  auto server = profile("generated_consumer");
  check(serverPort.connect(server) == RTC::RTC_OK, "server connect");
  check(consumers.createdObjects().size() == initialConsumers + 1, "Consumer was not generated");
  std::cout << "Connected server: generated Consumer registered hello_service" << std::endl;

  // A separate local connector creates a Provider for the RTC Consumer.
  // The two CorbaPorts are NOT connected to each other.
  auto caller = profile("generated_provider");
  check(clientPort.connect(caller) == RTC::RTC_OK, "client connect");
  check(providers.createdObjects().size() == initialProviders + 1, "Provider was not generated");
  std::cout << "Connected client: generated Provider bound to RTC Consumer" << std::endl;

  CORBA::String_var reply = client->echo("OpenRTM");
  check(std::string(reply.in()) == "Hello, OpenRTM", "incorrect response");
  std::cout << "RTC Consumer received: " << reply.in() << std::endl;

  check(clientPort.disconnect(caller.connector_id) == RTC::RTC_OK, "client disconnect");
  check(CORBA::is_nil(client.getObject()), "Consumer reference was not restored");
  check(serverPort.disconnect(server.connector_id) == RTC::RTC_OK, "server disconnect");
  serverPort.deactivateInterfaces();
  check(providers.createdObjects().size() == initialProviders &&
        consumers.createdObjects().size() == initialConsumers, "adapters were not destroyed");
  std::cout << "Disconnected: generated Provider and Consumer destroyed" << std::endl;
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
    std::cerr << "Usage: SimpleServiceDemo <LoopbackServiceTransport module>" << std::endl;
    return 2;
  }
  const char* args[] = {"SimpleServiceDemo", "-o", "manager.corba_servant:NO", "-o", "naming.enable:NO",
    "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(sizeof(args) / sizeof(args[0]), const_cast<char**>(args));
  manager->activateManager();
  manager->runManager(true);
  int result = 0;
  {
    coil::DynamicLib module(argv[1]);
    try {
      auto init = reinterpret_cast<void (*)(RTC::Manager*)>(module.symbol("LoopbackServiceTransportInit"));
      check(init != nullptr, "cannot load LoopbackServiceTransportInit");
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
    for (const char* type : {"loopback", "loopback_alt"}) {
      const auto key = std::string(type) + ":Interop::EchoService";
      RTC::ServiceProviderFactory::instance().removeFactory(key);
      RTC::ServiceConsumerFactory::instance().removeFactory(key);
    }
  }
  RTC::Manager::terminate();
  manager->join();
  return result;
}
