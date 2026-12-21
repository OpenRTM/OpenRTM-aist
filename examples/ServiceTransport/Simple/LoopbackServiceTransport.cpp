/*!
 * @file LoopbackServiceTransport.cpp
 * @if jp
 * @brief 同一プロセス内で要求を配送するサービスアダプター
 * @else
 * @brief Service adapters routing requests within the same process.
 * @endif
 */
// -*- C++ -*-
// A deliberately small request/reply middleware used to demonstrate adapters.
#include <rtm/ServiceTransportSupport.h>
#include <rtm/Manager.h>
#include "ServiceInterop.hh"
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace
{
  /*!
   * @if jp
   * @brief ループバック要求の配送先と実行状態を保持する
   * @else
   * @brief Retain the destination and execution state of loopback requests.
   * @endif
   */
  struct Endpoint
  {
    std::function<std::string(const std::string&)> invoke;
    std::mutex mutex;
    std::condition_variable drained;
    bool accepting{true};
    unsigned int calls{0};
  };
  std::mutex registryMutex;
  std::map<std::string, std::shared_ptr<Endpoint>> registry;

  /*!
   * @if jp
   * @brief ミドルウェアの要求・応答を実行する
   * @else
   * @brief Perform a middleware request/reply operation.
   * @endif
   */
  std::string request(const std::string& name, const std::string& value)
  {
    std::shared_ptr<Endpoint> endpoint;
    {
      std::lock_guard<std::mutex> lock(registryMutex);
      auto found = registry.find(name);
      if (found == registry.end()) { throw CORBA::COMM_FAILURE(); }
      endpoint = found->second;
    }
    {
      std::lock_guard<std::mutex> lock(endpoint->mutex);
      if (!endpoint->accepting) { throw CORBA::COMM_FAILURE(); }
      ++endpoint->calls;
    }
    /*!
     * @if jp
     * @brief 処理中のループバック要求の終了を通知する
     * @else
     * @brief Signal completion of an in-flight loopback request.
     * @endif
     */
    struct Completion
    {
      std::shared_ptr<Endpoint> endpoint;
      /*!
       * @if jp
       * @brief 実行中要求数を減らして停止待ちを通知する
       * @else
       * @brief Release an in-flight call and notify shutdown waiters.
       * @endif
       */
      ~Completion()
      {
        std::lock_guard<std::mutex> lock(endpoint->mutex);
        --endpoint->calls;
        endpoint->drained.notify_all();
      }
    } completion{endpoint};
    return endpoint->invoke(value);
  }

  /*!
   * @if jp
   * @brief RTCからの型付き呼び出しを外部サービスへ転送するServant
   * @else
   * @brief Servant forwarding typed RTC calls to an external service.
   * @endif
   */
  class ClientServant : public POA_Interop::EchoService
  {
  public:
    /*!
     * @if jp
     * @brief 宛先を保持する
     * @else
     * @brief Retain the destination endpoint.
     * @endif
     */
    explicit ClientServant(std::string endpoint) : m_endpoint(std::move(endpoint)) {}
    /*!
     * @if jp
     * @brief CORBA要求をミドルウェア要求に変換する
     * @else
     * @brief Translate a CORBA request into a middleware request.
     * @endif
     */
    char* echo(const char* value) override
    {
      return CORBA::string_dup(request(m_endpoint, value).c_str());
    }
  private:
    std::string m_endpoint;
  };

  /*!
   * @if jp
   * @brief RTC Consumerへ型付きサービスを公開する生成Provider
   * @else
   * @brief Generated provider exposing a typed service to an RTC consumer.
   * @endif
   */
  class Provider : public RTC::ServiceProviderBase<ClientServant>
  {
  public:
    /*!
     * @if jp
     * @brief 残った通信資源を解放する
     * @else
     * @brief Release remaining communication resources.
     * @endif
     */
    ~Provider() override { shutdown(); }
    /*!
     * @if jp
     * @brief 橋渡しサーバーをPOAに登録する
     * @else
     * @brief Register the bridge servant in the POA.
     * @endif
     */
    bool init(const coil::Properties& properties) override
    {
      const std::string endpoint = properties.getProperty("service.endpoint");
      if (endpoint.empty()) { return false; }
      activateServant(new ClientServant(endpoint));
      return true;
    }
  };

  /*!
   * @if jp
   * @brief RTC Providerを呼び出す生成Consumer
   * @else
   * @brief Generated consumer invoking an RTC provider.
   * @endif
   */
  class Consumer : public RTC::ServiceConsumerBase<Interop::EchoService>
  {
  public:
    /*!
     * @if jp
     * @brief 残った通信資源を解放する
     * @else
     * @brief Release remaining communication resources.
     * @endif
     */
    ~Consumer() override { shutdown(); }
    /*!
     * @if jp
     * @brief 既存RTCへのCORBAクライアントを準備する
     * @else
     * @brief Prepare a CORBA client for the existing RTC.
     * @endif
     */
    bool init(CORBA::Object_ptr target, const coil::Properties& properties) override
    {
      m_name = properties.getProperty("service.endpoint");
      return !m_name.empty() && bindTarget(target);
    }
    /*!
     * @if jp
     * @brief ミドルウェアのサービス受付を登録する
     * @else
     * @brief Register the middleware service handler.
     * @endif
     */
    bool activate() override
    {
      if (m_endpoint) { return true; }
      auto endpoint = std::make_shared<Endpoint>();
      endpoint->invoke = [this](const std::string& value) {
        CORBA::String_var result = this->target()->echo(value.c_str());
        return std::string(result.in());
      };
      std::lock_guard<std::mutex> lock(registryMutex);
      if (!registry.emplace(m_name, endpoint).second) { return false; }
      m_endpoint = std::move(endpoint);
      return true;
    }
    /*!
     * @if jp
     * @brief 受付を停止し実行中の要求を待つ
     * @else
     * @brief Stop accepting requests and drain active calls.
     * @endif
     */
    void deactivate() noexcept override
    {
      if (!m_endpoint) { return; }
      {
        std::lock_guard<std::mutex> lock(registryMutex);
        auto found = registry.find(m_name);
        if (found != registry.end() && found->second == m_endpoint) { registry.erase(found); }
      }
      std::unique_lock<std::mutex> lock(m_endpoint->mutex);
      m_endpoint->accepting = false;
      m_endpoint->drained.wait(lock, [this] { return m_endpoint->calls == 0; });
      lock.unlock();
      m_endpoint.reset();
    }
  private:
    std::string m_name;
    std::shared_ptr<Endpoint> m_endpoint;
  };
}

#ifdef _WIN32
#define SERVICE_SAMPLE_EXPORT __declspec(dllexport)
#else
#define SERVICE_SAMPLE_EXPORT
#endif
extern "C"
{
  SERVICE_SAMPLE_EXPORT void LoopbackServiceTransportInit(RTC::Manager*);
  /*!
   * @if jp
   * @brief 型別のサービスアダプターを動的登録する
   * @else
   * @brief Dynamically register typed service adapters.
   * @endif
   */
  SERVICE_SAMPLE_EXPORT void LoopbackServiceTransportInit(RTC::Manager*)
  {
    for (const char* interfaceType : {"loopback", "loopback_alt"})
      {
        const std::string id = std::string(interfaceType) + ":Interop::EchoService";
        RTC::ServiceProviderFactory::instance().addFactory(id,
          coil::Creator<RTC::ServiceProvider, Provider>, coil::Destructor<RTC::ServiceProvider, Provider>);
        RTC::ServiceConsumerFactory::instance().addFactory(id,
          coil::Creator<RTC::ServiceConsumer, Consumer>, coil::Destructor<RTC::ServiceConsumer, Consumer>);
      }
  }
}
