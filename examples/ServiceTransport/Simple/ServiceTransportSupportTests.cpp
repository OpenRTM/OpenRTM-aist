#include <rtm/ServiceTransportSupport.h>
#include <rtm/CorbaPort.h>
#include "ServiceInterop.hh"
#include <iostream>
#include <stdexcept>

namespace {
/*! @if jp @brief 検証条件を確認する @else @brief Check a verification condition. @endif */
void check(bool ok, const char* message) { if (!ok) { throw std::runtime_error(message); } }
class Echo : public POA_Interop::EchoService {
  int& count;
public:
  /*! @if jp @brief 生存数を記録する @else @brief Track the live servant count. @endif */
  explicit Echo(int& count) : count(count) { ++count; }
  /*! @if jp @brief 解放を記録する @else @brief Track servant destruction. @endif */
  ~Echo() override { --count; }
  /*! @if jp @brief 文字列を返す @else @brief Return the input string. @endif */
  char* echo(const char* value) override { return CORBA::string_dup(value); }
};
class Provider : public RTC::ServiceProviderBase<Echo> {
  int& count;
public:
  /*! @if jp @brief 生存数を共有する @else @brief Share the live servant counter. @endif */
  explicit Provider(int& count) : count(count) {}
  /*! @if jp @brief Servantを登録する @else @brief Register the servant. @endif */
  bool init(const coil::Properties&) override { activateServant(new Echo(count)); return true; }
};
class Consumer : public RTC::ServiceConsumerBase<Interop::EchoService> {
public:
  int stops{0};
  /*! @if jp @brief 参照解放前に受付を停止する @else @brief Stop reception before releasing the reference. @endif */
  ~Consumer() override { shutdown(); }
  /*! @if jp @brief 対象参照を確認する @else @brief Check the target reference. @endif */
  bool activate() override { return !CORBA::is_nil(target()); }
  /*! @if jp @brief 停止処理の呼び出しを記録する @else @brief Track deactivation calls. @endif */
  void deactivate() noexcept override { ++stops; }
  /*! @if jp @brief 対象を呼び出す @else @brief Invoke the target. @endif */
  std::string echo(const char* text) { CORBA::String_var reply=target()->echo(text);return reply.in(); }
};
/*! @if jp @brief 所有権・型不一致・繰り返し終了を確認する
 * @else @brief Verify ownership, type mismatches and repeated shutdown. @endif */
void verify() {
  int live=0;
  {
    Provider provider(live);
    Consumer consumer;
    coil::Properties properties;
    check(!consumer.init(CORBA::Object::_nil(),properties), "nil target accepted");
    provider.init(properties);
    check(live==1, "servant not retained");
    bool rejected=false;
    try { provider.init(properties); } catch(const CORBA::BAD_INV_ORDER&) { rejected=true; }
    check(rejected && live==1, "duplicate activation leaked the incoming servant");
    CORBA::Object_var object=provider.getObject();
    check(consumer.init(object,properties) && consumer.activate(), "typed target binding");
    check(consumer.echo("support")=="support", "typed reference call");
    RTC::CorbaPort incompatible("incompatible");
    check(!consumer.init(incompatible.getPortRef(),properties), "wrong interface accepted");
    check(!consumer.activate(), "wrong-type binding retained the previous target");
    check(consumer.init(object,properties), "rebind target");
    consumer.shutdown(); consumer.shutdown();
    check(consumer.stops==2 && !consumer.activate(), "shutdown must drain before clearing the target");
    provider.shutdown(); provider.shutdown();
    CORBA::Object_var after=provider.getObject();
    check(CORBA::is_nil(after), "provider retained its object after shutdown");
  }
  check(live==0, "servant was not destroyed");
  {
    Provider provider(live);
    provider.init(coil::Properties());
    // The base destructor also releases registration without an explicit shutdown.
  }
  check(live==0, "provider destructor did not release registration");
}
}
/*! @if jp @brief 共通基底クラスを実ORBで検証する
 * @else @brief Verify the common base classes with a real ORB. @endif */
int main() {
 const char* args[]={"SupportTests","-o","manager.corba_servant:NO","-o","naming.enable:NO","-o","logger.enable:NO","-o","manager.shutdown_auto:NO","-o","manager.shutdown_on_nortcs:NO","-o","manager.termination_waittime:0","-o","corba.endpoints:127.0.0.1:0"};
 auto* manager=RTC::Manager::init(sizeof(args)/sizeof(args[0]),const_cast<char**>(args));
 manager->activateManager();manager->runManager(true);
 int result=0;
 try {verify();std::cout<<"PASS servant ownership, type checking and idempotent shutdown"<<std::endl;}
 catch(const CORBA::Exception& e){std::cerr<<e._name()<<std::endl;result=1;}
 catch(const std::exception& e){std::cerr<<e.what()<<std::endl;result=1;}
 RTC::Manager::terminate();manager->join();return result;
}
