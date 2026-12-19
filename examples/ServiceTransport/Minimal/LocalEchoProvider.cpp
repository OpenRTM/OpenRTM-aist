#include <rtm/ServiceTransportSupport.h>
#include "MinimalEcho.hh"
#include <string>
namespace {
class Echo : public POA_Minimal::EchoService {
public:
  /*!
   * @if jp
   * @brief 外部と通信せず文字列を返す
   * @else
   * @brief Return a string without external communication.
   * @endif
   */
  char* echo(const char* value) override {
    return CORBA::string_dup((std::string("local: ") + value).c_str());
  }
};
class Provider : public RTC::ServiceProviderBase<Echo> {
public:
  /*!
   * @if jp
   * @brief ローカルのecho実装を登録する
   * @else
   * @brief Register the local echo implementation.
   * @endif
   */
  bool init(const coil::Properties&) override {
    activateServant(new Echo);
    return true;
  }
};
}
/*!
 * @if jp
 * @brief ローカルProviderをファクトリへ登録する
 * @else
 * @brief Register the local provider factory.
 * @endif
 */
void RegisterLocalEchoProvider() {
  RTC::ServiceProviderFactory::instance().addFactory("minimal:Minimal::EchoService",
    coil::Creator<RTC::ServiceProvider, Provider>, coil::Destructor<RTC::ServiceProvider, Provider>);
}
