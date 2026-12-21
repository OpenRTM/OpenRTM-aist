/*!
 * @file LocalEchoProvider.cpp
 * @if jp
 * @brief 外部通信なしで応答する生成Providerのサンプル
 * @else
 * @brief Sample generated provider returning responses without external communication.
 * @endif
 */
#include <rtm/ServiceTransportSupport.h>
#include "MinimalEcho.hh"
#include <string>
namespace {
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
   * @brief 外部と通信せず文字列を返す
   * @else
   * @brief Return a string without external communication.
   * @endif
   */
  char* echo(const char* value) override {
    return CORBA::string_dup((std::string("local: ") + value).c_str());
  }
};
/*!
 * @if jp
 * @brief RTC Consumerへ型付きサービスを公開する生成Provider
 * @else
 * @brief Generated provider exposing a typed service to an RTC consumer.
 * @endif
 */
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
