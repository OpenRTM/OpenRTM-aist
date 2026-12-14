#include "CobottaSession.h"
#include "ManipulatorCommonInterface_Common.hh"
#include "ManipulatorCommonInterface_Middle.hh"
#include <rtm/CorbaPort.h>
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>
#include <rtm/NVUtil.h>
#include <coil/DynamicLib.h>
#include <cmath>
#include <iostream>
#include <limits>
/*! @if jp @brief 検証条件を確認する @else @brief Check a verification condition. @endif */
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
/*! @if jp @brief 共通戻り値を検証し解放する @else @brief Check and release a common-interface result. @endif */
void expect(JARA_ARM::RETURN_ID* value,long code){JARA_ARM::RETURN_ID_var r=value;if(r->id!=code)throw std::runtime_error(r->comment.in());}
/*! @if jp @brief 模擬接続のコネクタを生成する @else @brief Create a simulated connector profile. @endif */
RTC::ConnectorProfile profile(bool motion=true){
 RTC::ConnectorProfile p;p.name="orin_arm";p.connector_id="";p.ports.length(0);
 coil::Properties options;options["service.interface_type"]="orin2";options["service.orin.backend"]="mock";
 options["service.orin.server"]="mock-cobotta";options["service.orin.allow_motion"]=motion?"true":"false";
 NVUtil::copyFromProperties(p.properties,options);return p;
}
/*! @if jp @brief 共有接続と単位変換・設定検証を確認する @else @brief Verify session sharing, units and configuration validation. @endif */
void sessionTests(){
 coil::Properties p;p["service.orin.backend"]="mock";p["service.orin.server"]="session-test";
 auto a=OrinArm::CobottaSession::acquire(p);auto b=OrinArm::CobottaSession::acquire(p);
 require(a==b,"session not shared");
 bool rejected=false;try{a->servo(true);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"motion must default to disabled");
 p["service.orin.allow_motion"]="true";rejected=false;try{OrinArm::CobottaSession::acquire(p);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"conflicting session settings");
 std::weak_ptr<OrinArm::CobottaSession> weak=a;a.reset();b.reset();require(weak.expired(),"session lifetime leak");
 auto c=OrinArm::CobottaSession::acquire(p);c->servo(true);c->speed(5);c->move({0.1,-0.2,0.3,-0.4,0.5,-0.6});
 auto joints=c->joints();require(std::abs(joints[5]+0.6)<1e-12,"rad/degree conversion");
 std::cout<<"PASS shared session, policy conflict, teardown and radians/degrees"<<std::endl;
}
/*! @if jp @brief CommonとMiddleの生成Providerを同じポートで検証する @else @brief Verify generated Common/Middle providers on one port. @endif */
void portTests(){
 RTC::CorbaConsumer<JARA_ARM::ManipulatorCommonInterface_Common> common,second;
 RTC::CorbaConsumer<JARA_ARM::ManipulatorCommonInterface_Middle> middle;
 RTC::CorbaPort port("arm"),observer("observer");
 require(port.registerConsumer("common","JARA_ARM::ManipulatorCommonInterface_Common",common),"register common");
 require(port.registerConsumer("middle","JARA_ARM::ManipulatorCommonInterface_Middle",middle),"register middle");
 require(observer.registerConsumer("common","JARA_ARM::ManipulatorCommonInterface_Common",second),"register observer");
 auto& factory=RTC::ServiceProviderFactory::instance();auto before=factory.createdObjects().size();
 for(int cycle=0;cycle<3;++cycle){
 auto cp=profile();require(port.connect(cp)==RTC::RTC_OK,"connect");require(factory.createdObjects().size()==before+2,"two Providers expected");
 JARA_ARM::JointPos target;target.length(6);for(CORBA::ULong i=0;i<6;++i)target[i]=(i+1)*0.1;
 expect(common->servoOFF(),JARA_ARM::OK);expect(middle->movePTPJointAbs(target),JARA_ARM::NOT_SV_ON_ERR);
 expect(common->servoON(),JARA_ARM::OK);expect(middle->setSpeedJoint(5),JARA_ARM::OK);
 expect(middle->movePTPJointAbs(target),JARA_ARM::OK);
 JARA_ARM::JointPos_var actual;expect(common->getFeedbackPosJoint(actual.out()),JARA_ARM::OK);
 require(actual->length()==6 && std::abs(actual[5]-target[5])<1e-12,"feedback mismatch");
 auto observerCp=profile();require(observer.connect(observerCp)==RTC::RTC_OK,"observer connect");
 expect(second->getFeedbackPosJoint(actual.out()),JARA_ARM::OK);require(std::abs(actual[5]-target[5])<1e-12,"Common and Middle do not share session");
 JARA_ARM::ULONG state=999;expect(common->getState(state),JARA_ARM::NOT_IMPLEMENTED);require(state==0,"uninitialized output");
 JARA_ARM::DoubleSeq_var speeds;expect(middle->getMaxSpeedJoint(speeds.out()),JARA_ARM::NOT_IMPLEMENTED);require(speeds->length()==0,"uninitialized sequence");
 expect(middle->setSpeedJoint(101),JARA_ARM::VALUE_ERR);
 expect(middle->setSpeedJoint(0),JARA_ARM::OK);expect(middle->movePTPJointAbs(target),JARA_ARM::VALUE_ERR);
 expect(middle->setSpeedJoint(5),JARA_ARM::OK);target[0]=std::numeric_limits<double>::quiet_NaN();expect(middle->movePTPJointAbs(target),JARA_ARM::VALUE_ERR);
 target.length(5);expect(middle->movePTPJointAbs(target),JARA_ARM::VALUE_ERR);
 expect(middle->stop(),JARA_ARM::OK);
 require(port.disconnect(cp.connector_id)==RTC::RTC_OK,"disconnect");
 require(CORBA::is_nil(common.getObject()) && CORBA::is_nil(middle.getObject()),"consumer reference not restored");
 expect(second->getFeedbackPosJoint(actual.out()),JARA_ARM::OK);
 require(observer.disconnect(observerCp.connector_id)==RTC::RTC_OK,"last disconnect");require(factory.createdObjects().size()==before,"factory leaked");
 }
 std::cout<<"PASS Common/Middle calls, shared connection, validation, unsupported operations, 3 reconnect cycles"<<std::endl;
}
/*! @if jp @brief 実機を操作せずファクトリからの呼出しを検証する @else @brief Verify factory calls without operating hardware. @endif */
int main(int argc,char** argv){
 if(argc!=2)return 2;
 const char* args[]={"OrinTests","-o","manager.corba_servant:NO","-o","naming.enable:NO","-o","logger.enable:NO","-o","manager.shutdown_auto:NO","-o","manager.shutdown_on_nortcs:NO","-o","manager.termination_waittime:0","-o","corba.endpoints:127.0.0.1:0"};
 auto* manager=RTC::Manager::init(sizeof(args)/sizeof(args[0]),const_cast<char**>(args));manager->activateManager();manager->runManager(true);
 int code=0;
 {coil::DynamicLib module(argv[1]);try{
 auto init=reinterpret_cast<void(*)(RTC::Manager*)>(module.symbol("OrinArmServiceTransportInit"));require(init!=nullptr,"module symbol");init(manager);
 sessionTests();portTests();
 }catch(const CORBA::Exception& e){std::cerr<<e._name()<<std::endl;code=1;}
 catch(const std::exception& e){std::cerr<<e.what()<<std::endl;code=1;}
 for(const auto* name:{"Common","Middle"})RTC::ServiceProviderFactory::instance().removeFactory(std::string("orin2:JARA_ARM::ManipulatorCommonInterface_")+name);
 }
 RTC::Manager::terminate();manager->join();return code;
}
