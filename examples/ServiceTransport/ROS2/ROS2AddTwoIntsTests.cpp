#include <rtm/CorbaPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include "AddTwoInts.hh"
#include <iostream>
#include <future>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
  /*!
   * @if jp
   * @brief 検証条件に反した場合は失敗を通知する
   * @else
   * @brief Report a failed verification condition.
   * @endif
   */
  void require(bool ok, const char* message)
    { if (!ok) { throw std::runtime_error(message); } }

  /*!

   * @if jp

   * @brief ROS用のコネクタプロファイルを作る

   * @else

   * @brief Build a connector profile for the ROS adapter.

   * @endif

   */
  RTC::ConnectorProfile profileFor(const std::string& endpoint, const std::string& timeout = "5000")
  {
    RTC::ConnectorProfile profile;
    profile.name = "ros2_add_two_ints";
    profile.connector_id = "";
    profile.ports.length(0);
    coil::Properties options;
    options["service.interface_type"] = "ros2";
    options["service.endpoint"] = endpoint;
    options["service.timeout_ms"] = timeout;
    NVUtil::copyFromProperties(profile.properties, options);
    return profile;
  }

  class Adder : public POA_ROS2Interop::AddTwoIntsService
  {
  public:
    /*!
     * @if jp
     * @brief 64ビット整数を加算しオーバーフローは例外にする
     * @else
     * @brief Add signed 64-bit integers and reject overflow.
     * @endif
     */
    CORBA::LongLong add(CORBA::LongLong a, CORBA::LongLong b) override
    {
      if ((b > 0 && a > std::numeric_limits<CORBA::LongLong>::max() - b) ||
          (b < 0 && a < std::numeric_limits<CORBA::LongLong>::min() - b))
        { throw CORBA::BAD_PARAM(); }
      return a + b;
    }
  };

  /*!

   * @if jp

   * @brief 独立したROSサーバーをRTCのConsumerから呼ぶ

   * @else

   * @brief Call an independent ROS server from an RTC consumer.

   * @endif

   */
  void outbound(const std::string& endpoint)
  {
    RTC::CorbaConsumer<ROS2Interop::AddTwoIntsService> consumer, other;
    RTC::CorbaPort port("ros2_outbound");
    require(port.registerConsumer("add", "ROS2Interop::AddTwoIntsService", consumer), "register RTC Consumer");
    require(port.registerConsumer("add_other", "ROS2Interop::AddTwoIntsService", other), "register second RTC Consumer");
    port.activateInterfaces();
    auto& factory = RTC::ServiceProviderFactory::instance();
    const auto before = factory.createdObjects().size();
    auto profile = profileFor(endpoint);
    require(port.connect(profile) == RTC::RTC_OK, "outbound connect");
    require(factory.createdObjects().size() == before + 2, "Providers not created on connect");
    for (int i = 0; i < 10; ++i)
      {
        auto first = std::async(std::launch::async, [&consumer, i] { return consumer->add(100 + i, 1000); });
        auto second = std::async(std::launch::async, [&other, i] { return other->add(-100 - i, 7); });
        require(first.get() == 1100 + i && second.get() == -93 - i, "DDS response routed to the wrong client");
      }
    std::cout << "PASS concurrent RTC clients and DDS request identity routing" << std::endl;
    const std::vector<std::pair<CORBA::LongLong, CORBA::LongLong>> inputs = {
      {2, 3}, {-7, 12}, {5000000000LL, -2000000000LL},
      {std::numeric_limits<CORBA::LongLong>::max(), 0},
      {std::numeric_limits<CORBA::LongLong>::min(), 0}};
    for (const auto& input : inputs)
      {
        const auto result = consumer->add(input.first, input.second);
        require(result == input.first + input.second, "ROS server result mismatch");
        std::cout << "PASS RTC -> ROS2: " << input.first << " + " << input.second << " = " << result << std::endl;
      }
    require(port.disconnect(profile.connector_id) == RTC::RTC_OK, "outbound disconnect");
    require(factory.createdObjects().size() == before && CORBA::is_nil(consumer.getObject()) && CORBA::is_nil(other.getObject()), "outbound cleanup");
    profile = profileFor(endpoint + "_unavailable", "200");
    require(port.connect(profile) == RTC::RTC_OK, "unavailable endpoint connect");
    bool unavailable = false;
    try { consumer->add(1, 2); } catch (const CORBA::TRANSIENT&) { unavailable = true; }
    require(unavailable, "unavailable service was not reported as TRANSIENT");
    require(port.disconnect(profile.connector_id) == RTC::RTC_OK, "unavailable disconnect");
    require(factory.createdObjects().size() == before, "timeout leaked Provider");
    profile = profileFor(endpoint, "invalid");
    require(port.connect(profile) != RTC::RTC_OK, "invalid timeout accepted");
    require(factory.createdObjects().size() == before && CORBA::is_nil(consumer.getObject()), "failed connect cleanup");
    port.deactivateInterfaces();
    std::cout << "PASS timeout and failed-connect cleanup" << std::endl;
  }

  /*!

   * @if jp

   * @brief ROSクライアントからRTCのProviderを呼べるように公開する

   * @else

   * @brief Expose an RTC provider to an independent ROS client.

   * @endif

   */
  void inbound(const std::string& endpoint)
  {
    PortableServer::Servant_var<Adder> implementation = new Adder();
    RTC::CorbaPort port("ros2_inbound");
    require(port.registerProvider("add", "ROS2Interop::AddTwoIntsService", *implementation), "register RTC Provider");
    port.activateInterfaces();
    auto& factory = RTC::ServiceConsumerFactory::instance();
    const auto before = factory.createdObjects().size();
    auto profile = profileFor(endpoint);
    require(port.getPortRef()->connect(profile) == RTC::RTC_OK, "inbound connect via PortService");
    require(factory.createdObjects().size() == before + 1, "Consumer not created on connect");
    bool connected = true;
    std::cout << "READY" << std::endl;
    std::string command;
    while (std::getline(std::cin, command))
      {
        if (command == "quit") { break; }
        if (command == "disconnect")
          {
            require(connected && port.disconnect(profile.connector_id) == RTC::RTC_OK, "inbound disconnect");
            connected = false;
            require(factory.createdObjects().size() == before, "inbound Consumer leaked");
            std::cout << "DISCONNECTED" << std::endl;
          }
        else if (command == "connect")
          {
            require(!connected, "already connected");
            profile = profileFor(endpoint);
            require(port.connect(profile) == RTC::RTC_OK, "inbound reconnect");
            connected = true;
            std::cout << "READY" << std::endl;
          }
        else if (command == "pause")
          { port.deactivateInterfaces(); std::cout << "PAUSED" << std::endl; }
        else if (command == "resume")
          { port.activateInterfaces(); std::cout << "READY" << std::endl; }
      }
    if (connected) { require(port.disconnect(profile.connector_id) == RTC::RTC_OK, "final inbound disconnect"); }
    require(factory.createdObjects().size() == before, "final Consumer leaked");
    port.deactivateInterfaces();
    std::cout << "PASS inbound cleanup" << std::endl;
  }
}

/*!

 * @if jp

 * @brief ROSサービス拡張を動的ロードし実通信を検証する

 * @else

 * @brief Dynamically load the ROS adapter and exercise real service calls.

 * @endif

 */
int main(int argc, char** argv)
{
  if (argc != 4) { std::cerr << "usage: test module outbound|inbound endpoint\n"; return 1; }
  const char* args[] = {"ROS2AddTwoIntsTests", "-o", "manager.corba_servant:NO", "-o", "naming.enable:NO",
    "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(static_cast<int>(sizeof(args) / sizeof(args[0])), const_cast<char**>(args));
  manager->activateManager(); manager->runManager(true);
  int result = 0;
  {
    coil::DynamicLib module(argv[1]);
    try
      {
        auto init = reinterpret_cast<void (*)(RTC::Manager*)>(module.symbol("ROS2AddTwoIntsServiceTransportInit"));
        require(init != nullptr, "load ROS adapter");
        init(manager);
        if (std::string(argv[2]) == "outbound") { outbound(argv[3]); }
        else if (std::string(argv[2]) == "inbound") { inbound(argv[3]); }
        else { throw std::runtime_error("unknown test mode"); }
      }
    catch (const CORBA::Exception& error) { std::cerr << error._name() << std::endl; result = 1; }
    catch (const std::exception& error) { std::cerr << error.what() << std::endl; result = 1; }
    RTC::ServiceProviderFactory::instance().removeFactory("ros2:ROS2Interop::AddTwoIntsService");
    RTC::ServiceConsumerFactory::instance().removeFactory("ros2:ROS2Interop::AddTwoIntsService");
  }
  RTC::Manager::terminate(); manager->join();
  return result;
}
