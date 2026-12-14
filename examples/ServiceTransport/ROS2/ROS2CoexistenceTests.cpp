#include <rtm/CorbaPort.h>
#include <rtm/idl/BasicDataTypeSkel.h>
#include <rtm/InPort.h>
#include <rtm/OutPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include <DDSServiceEndpoint.h>
#ifdef OPENRTM_TEST_FASTDDS3
#include <FastDDSMessageInfo.h>
#include <FastDDSManager.h>
using DataBackend = RTC::FastDDSManager;
using InfoRegistry = RTC::GlobalFastDDSMessageInfoList;
#else
#include <FastRTPSMessageInfo.h>
#include <FastRTPSManager.h>
using DataBackend = RTC::FastRTPSManager;
using InfoRegistry = RTC::GlobalFastRTPSMessageInfoList;
#endif
#include <vector>
#include "AddTwoInts.hh"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
  /*!
   * @if jp
   * @brief 条件に反した場合にテストを失敗させる
   * @else
   * @brief Fail the test if a condition is not satisfied.
   * @endif
   */
  void require(bool condition, const char* message)
    { if (!condition) { throw std::runtime_error(message); } }

  /*!
   * @if jp
   * @brief 同じプロセスへモジュールを読み込みファクトリを登録する
   * @else
   * @brief Load a module and register its factories in this process.
   * @endif
   */
  void initialize(coil::DynamicLib& module, const char* symbol, RTC::Manager* manager)
  {
    auto init = reinterpret_cast<void (*)(RTC::Manager*)>(module.symbol(symbol));
    require(init != nullptr, symbol);
    init(manager);
  }

  /*!
   * @if jp
   * @brief ROS 2サービス用の接続プロファイルを作る
   * @else
   * @brief Build a connector profile for a ROS service.
   * @endif
   */
  RTC::ConnectorProfile serviceProfile(const std::string& endpoint)
  {
    RTC::ConnectorProfile profile;
    profile.name = "coexistence_service";
    profile.connector_id = "";
    profile.ports.length(0);
    coil::Properties properties;
    properties["service.interface_type"] = "ros2";
    properties["service.endpoint"] = endpoint;
    properties["service.timeout_ms"] = "5000";
    NVUtil::copyFromProperties(profile.properties, properties);
    return profile;
  }

  /*!
   * @if jp
   * @brief アンロード前に試験で登録したROS型情報を解除する
   * @else
   * @brief Remove test-owned ROS type information before unloading the module.
   * @endif
   */
  void removeRosTypeInfo()
  {
    auto& registry = InfoRegistry::instance();
    std::vector<std::string> keys;
    for (const auto& item : registry.m_data)
      { if (item.first.compare(0, 5, "ros2:") == 0) { keys.push_back(item.first); } }
    for (const auto& key : keys) { registry.removeInfo(key); }
    std::cout << "PASS deregistered " << keys.size() << " ROS type entries before module unload" << std::endl;
  }

  class DataSession
  {
  public:
    /*!
     * @if jp
     * @brief 実際のOutPortとInPortをROS 2トピックへ接続する
     * @else
     * @brief Connect real OutPort and InPort instances to ROS topics.
     * @endif
     */
    explicit DataSession(const std::string& stem)
      : output("coexistence_out", outgoing), input("coexistence_in", incoming)
    {
      coil::Properties settings;
      settings["buffer.length"] = "256";
      settings["buffer.read.empty_policy"] = "do_nothing";
      output.init(settings);
      input.init(settings);
      auto outProfile = dataProfile(output.getPortRef(), stem + "/out");
      auto inProfile = dataProfile(input.getPortRef(), stem + "/in");
      require(output.connect(outProfile) == RTC::RTC_OK, "OutPort DDS connect");
      require(input.connect(inProfile) == RTC::RTC_OK, "InPort DDS connect");
      output.activateInterfaces();
      input.activateInterfaces();
      worker = std::thread([this] { pump(); });
    }
    /*!
     * @if jp
     * @brief データ処理を停止してコネクタを解放する
     * @else
     * @brief Stop data processing and release the connectors.
     * @endif
     */
    ~DataSession()
    {
      running.store(false);
      if (worker.joinable()) { worker.join(); }
      try
        {
          output.deactivateInterfaces(); input.deactivateInterfaces();
          output.disconnect_all(); input.disconnect_all();
        }
      catch (...) {}
    }
    /*!
     * @if jp
     * @brief 双方向の転送件数とエラー件数を報告する
     * @else
     * @brief Report bidirectional transfer counts and errors.
     * @endif
     */
    void report(const std::string& label) const
    {
      std::cout << "STATE " << label << " " << sent.load() << " " << received.load()
                << " " << last.load() << " " << errors.load() << std::endl;
    }
    /*!
     * @if jp
     * @brief データ経路のエラーがないことを確認する
     * @else
     * @brief Verify that the data path has no errors.
     * @endif
     */
    void verify() const { require(errors.load() == 0, "data write/read or ordering error"); }
  private:
    /*!
     * @if jp
     * @brief ROS 2シリアライザーを使う単一ポート接続を構成する
     * @else
     * @brief Configure a single-port connection using the ROS serializer.
     * @endif
     */
    static RTC::ConnectorProfile dataProfile(RTC::PortService_ptr port, const std::string& topic)
    {
      RTC::ConnectorProfile profile;
      profile.name = "coexistence_data";
      profile.connector_id = "";
      profile.ports.length(1);
      profile.ports[0] = RTC::PortService::_duplicate(port);
      coil::Properties properties;
      #ifdef OPENRTM_TEST_FASTDDS3
      properties["dataport.interface_type"] = "fast-dds";
#else
      properties["dataport.interface_type"] = "fast-rtps";
#endif
      properties["dataport.dataflow_type"] = "push";
      properties["dataport.subscription_type"] = "flush";
      properties["dataport.marshaling_type"] = "ros2:std_msgs/Int32";
      properties["dataport.fast-rtps.topic"] = topic;
      properties["dataport.fast-dds.topic"] = topic;
      NVUtil::copyFromProperties(profile.properties, properties);
      return profile;
    }
    /*!
     * @if jp
     * @brief サービスの接続状態と独立して100Hzで送受信する
     * @else
     * @brief Send and receive at 100 Hz independently of service connections.
     * @endif
     */
    void pump() noexcept
    {
      try
        {
          while (running.load())
            {
              ++outgoing.data;
              if (output.write()) { ++sent; } else { ++errors; }
              for (unsigned int i = 0; i < 256 && input.isNew(); ++i)
                {
                  if (!input.read()) { ++errors; break; }
                  if (incoming.data <= last.load()) { ++errors; }
                  last.store(incoming.data);
                  ++received;
                }
              std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
      catch (...) { ++errors; }
    }
    RTC::TimedLong outgoing{}, incoming{};
    RTC::OutPort<RTC::TimedLong> output;
    RTC::InPort<RTC::TimedLong> input;
    std::atomic<bool> running{true};
    std::atomic<unsigned long> sent{0}, received{0}, errors{0};
    std::atomic<CORBA::Long> last{0};
    std::thread worker;
  };

  class Adder : public POA_ROS2Interop::AddTwoIntsService
  {
  public:
    /*!
     * @if jp
     * @brief ROSクライアントから届いた要求の合計を返す
     * @else
     * @brief Return the sum requested by the ROS client.
     * @endif
     */
    CORBA::LongLong add(CORBA::LongLong a, CORBA::LongLong b) override
      {
        if (a == -1000000 && b == 17)
          {
            std::cout << "REQUEST_STARTED" << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
          }
        return a + b;  // The test uses small, representable values.
      }
  };

  /*!
   * @if jp
   * @brief データ通信中に両方向のサービス接続と切断を繰り返す
   * @else
   * @brief Repeatedly connect and disconnect both service directions during data transfer.
   * @endif
   */
  void exercise(const std::string& stem)
  {
    DataSession data(stem);
    {
      RTC::DDSServiceEndpoint probe(false, "/" + stem + "/probe",
          "example_interfaces::srv::dds_::AddTwoInts_Request_",
          "example_interfaces::srv::dds_::AddTwoInts_Response_");
      require(probe.participant() == DataBackend::instance().getParticipant(), "data and service use different DDS participants");
      std::cout << "PASS shared DDS participant: " << RTC::DDSServiceEndpoint::backend() << std::endl;
    }
    PortableServer::Servant_var<Adder> implementation = new Adder();
    RTC::CorbaConsumer<ROS2Interop::AddTwoIntsService> caller;
    RTC::CorbaPort clientPort("coexistence_service_client"), serverPort("coexistence_service_server");
    require(clientPort.registerConsumer("add", "ROS2Interop::AddTwoIntsService", caller), "register Consumer");
    require(serverPort.registerProvider("add", "ROS2Interop::AddTwoIntsService", *implementation), "register Provider");
    clientPort.activateInterfaces(); serverPort.activateInterfaces();
    const auto providerCount = RTC::ServiceProviderFactory::instance().createdObjects().size();
    const auto consumerCount = RTC::ServiceConsumerFactory::instance().createdObjects().size();
    RTC::ConnectorProfile clientProfile, serverProfile;
    bool connected = false;
    unsigned int cycle = 0;
    std::cout << "READY" << std::endl;
    std::string command;
    while (std::getline(std::cin, command))
      {
        if (command == "quit") { break; }
        if (command == "connect")
          {
            require(!connected, "services already connected");
            clientProfile = serviceProfile("/" + stem + "/ros_add");
            serverProfile = serviceProfile("/" + stem + "/rtc_add");
            require(clientPort.connect(clientProfile) == RTC::RTC_OK, "service Provider connect");
            require(serverPort.connect(serverProfile) == RTC::RTC_OK, "service Consumer connect");
            connected = true;
            ++cycle;
            require(caller->add(100 + cycle, 23) == 123 + cycle, "RTC to ROS service result");
            require(RTC::ServiceProviderFactory::instance().createdObjects().size() == providerCount + 1 &&
                    RTC::ServiceConsumerFactory::instance().createdObjects().size() == consumerCount + 1,
                    "service factory count after connect");
            std::cout << "CONNECTED " << cycle << std::endl;
          }
        else if (command == "disconnect")
          {
            require(connected, "services already disconnected");
            require(clientPort.disconnect(clientProfile.connector_id) == RTC::RTC_OK, "service Provider disconnect");
            require(serverPort.disconnect(serverProfile.connector_id) == RTC::RTC_OK, "service Consumer disconnect");
            connected = false;
            require(CORBA::is_nil(caller.getObject()), "generated Provider reference retained");
            require(RTC::ServiceProviderFactory::instance().createdObjects().size() == providerCount &&
                    RTC::ServiceConsumerFactory::instance().createdObjects().size() == consumerCount,
                    "service objects retained after disconnect");
            std::cout << "DISCONNECTED " << cycle << std::endl;
          }
        else if (command.compare(0, 6, "stats ") == 0) { data.report(command.substr(6)); }
        else { throw std::runtime_error("unknown coexistence command"); }
        data.verify();
      }
    if (connected) { clientPort.disconnect_all(); serverPort.disconnect_all(); }
    clientPort.deactivateInterfaces(); serverPort.deactivateInterfaces();
    data.verify();
    data.report("final");
    std::cout << "PASS data ports and services coexist in one process" << std::endl;
  }
}

/*!
 * @if jp
 * @brief 既存ROS2Transportとサービス拡張を同一プロセスで検証する
 * @else
 * @brief Verify the existing ROS transport and service adapters in one process.
 * @endif
 */
int main(int argc, char** argv)
{
  if (argc != 5) { std::cerr << "usage: test fast_rtps_module ros2_module service_module topic_stem\n"; return 1; }
  // Keep module code resident through Manager shutdown, including its listeners.
  coil::DynamicLib dds(argv[1]), ros(argv[2]), service(argv[3]);
  const char* args[] = {"ROS2CoexistenceTests", "-o", "manager.corba_servant:NO", "-o", "naming.enable:NO",
    "-o", "logger.enable:NO", "-o", "manager.shutdown_auto:NO", "-o", "manager.shutdown_on_nortcs:NO",
    "-o", "manager.termination_waittime:0", "-o", "corba.endpoints:127.0.0.1:0"};
  auto* manager = RTC::Manager::init(static_cast<int>(sizeof(args) / sizeof(args[0])), const_cast<char**>(args));
  manager->activateManager(); manager->runManager(true);
  int result = 0;
  try
    {
      const char* domain = std::getenv("ROS_DOMAIN_ID");
#ifdef OPENRTM_TEST_FASTDDS3
      manager->getConfig()["fast-dds.domain.id"] = domain == nullptr ? "0" : domain;
      initialize(dds, "FastDDSTransportInit", manager);
#else
      manager->getConfig()["fast-rtps.domain.id"] = domain == nullptr ? "0" : domain;
      initialize(dds, "FastRTPSTransportInit", manager);
#endif
      initialize(ros, "ROS2TransportInit", manager);
      initialize(service, "ROS2AddTwoIntsServiceTransportInit", manager);
      exercise(argv[4]);
    }
  catch (const CORBA::Exception& error) { std::cerr << error._name() << std::endl; result = 1; }
  catch (const std::exception& error) { std::cerr << error.what() << std::endl; result = 1; }
  RTC::ServiceProviderFactory::instance().removeFactory("ros2:ROS2Interop::AddTwoIntsService");
  RTC::ServiceConsumerFactory::instance().removeFactory("ros2:ROS2Interop::AddTwoIntsService");
  RTC::Manager::terminate(); manager->join();
  removeRosTypeInfo();
  return result;
}
