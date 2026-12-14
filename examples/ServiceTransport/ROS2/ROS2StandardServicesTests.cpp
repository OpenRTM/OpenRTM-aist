#include <rtm/CorbaPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include "StandardServices.hh"
#include <iostream>
#include <stdexcept>
/*! @if jp @brief 成功とメッセージを返す
 * @else @brief Return success and a message. @endif */
ROS2Interop::StatusResponse* status(bool success, const char* message)
{ auto* r = new ROS2Interop::StatusResponse; r->success=success; r->message=message; return r; }
class BoolImpl : public POA_ROS2Interop::SetBoolService
{ public:
/*! @if jp @brief 指定状態を返す
 * @else @brief Return the requested state. @endif */
ROS2Interop::StatusResponse* set(CORBA::Boolean value) override
  { return status(value, value ? "有効 enabled" : "無効 disabled"); }
};
class TriggerImpl : public POA_ROS2Interop::TriggerService
{ public:
/*! @if jp @brief トリガー結果を返す
 * @else @brief Return a trigger result. @endif */
ROS2Interop::StatusResponse* trigger() override { return status(true, "実行 triggered"); }
};
/*! @if jp @brief 独立ROSプロセスとの双方向サービス通信を検証する
 * @else @brief Verify both service directions with an independent ROS process. @endif */
int main(int argc, char** argv)
{
 if(argc!=4) return 2;
 const char* args[]={"StandardTests","-o","manager.corba_servant:NO","-o","naming.enable:NO","-o","logger.enable:NO","-o","manager.shutdown_auto:NO","-o","manager.shutdown_on_nortcs:NO","-o","manager.termination_waittime:0","-o","corba.endpoints:127.0.0.1:0"};
 auto* manager=RTC::Manager::init(sizeof(args)/sizeof(args[0]),const_cast<char**>(args));
 manager->activateManager(); manager->runManager(true);
 int code=0;
 {
 coil::DynamicLib module(argv[1]);
 try {
 auto init=reinterpret_cast<void(*)(RTC::Manager*)>(module.symbol("ROS2StandardServiceTransportInit"));
 if(!init) throw std::runtime_error("missing init"); init(manager);
 RTC::CorbaPort port("standard_services");
 RTC::CorbaConsumer<ROS2Interop::SetBoolService> boolean;
 RTC::CorbaConsumer<ROS2Interop::TriggerService> trigger;
 PortableServer::Servant_var<BoolImpl> boolImpl=new BoolImpl;
 PortableServer::Servant_var<TriggerImpl> triggerImpl=new TriggerImpl;
 bool outbound=std::string(argv[2])=="outbound";
 if(outbound) { port.registerConsumer("bool","ROS2Interop::SetBoolService",boolean); port.registerConsumer("trigger","ROS2Interop::TriggerService",trigger); }
 else { port.registerProvider("bool","ROS2Interop::SetBoolService",*boolImpl); port.registerProvider("trigger","ROS2Interop::TriggerService",*triggerImpl); }
 if(!outbound) port.activateInterfaces();
 for(int cycle=0;cycle<3;++cycle) {
 RTC::ConnectorProfile cp; cp.name="standard"; cp.connector_id=""; cp.ports.length(0);
 coil::Properties options;
 options["service.interface_type"]="ros2";
 options[std::string("service.")+(outbound?"consumer":"provider")+".bool.endpoint"]=std::string(argv[3])+"/set_bool";
 options[std::string("service.")+(outbound?"consumer":"provider")+".trigger.endpoint"]=std::string(argv[3])+"/trigger";
 NVUtil::copyFromProperties(cp.properties,options);
 if(port.connect(cp)!=RTC::RTC_OK) throw std::runtime_error("connect");
 if(outbound) {
 for(bool value:{false,true}) { ROS2Interop::StatusResponse_var r=boolean->set(value);
 if(bool(r->success)!=value || std::string(r->message.in())!=(value?"有効 enabled":"無効 disabled")) throw std::runtime_error("SetBool mismatch"); }
 ROS2Interop::StatusResponse_var r=trigger->trigger();
 if(!r->success || std::string(r->message.in())!="実行 triggered") throw std::runtime_error("Trigger mismatch");
 } else { std::cout<<"READY"<<std::endl; std::string line; if(!std::getline(std::cin,line)) throw std::runtime_error("control EOF"); }
 if(port.disconnect(cp.connector_id)!=RTC::RTC_OK) throw std::runtime_error("disconnect");
 std::cout<<"DISCONNECTED"<<std::endl;
 }
 if(!outbound) port.deactivateInterfaces();
 } catch(const CORBA::Exception& e) { std::cerr<<e._name()<<std::endl;code=1; }
 catch(const std::exception& e) { std::cerr<<e.what()<<std::endl;code=1; }
 for(const auto* type:{"SetBoolService","TriggerService"}) {
 RTC::ServiceProviderFactory::instance().removeFactory(std::string("ros2:ROS2Interop::")+type);
 RTC::ServiceConsumerFactory::instance().removeFactory(std::string("ros2:ROS2Interop::")+type);
 }
 }
 RTC::Manager::terminate();manager->join();return code;
}
