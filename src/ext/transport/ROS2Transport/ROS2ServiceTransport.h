// -*- C++ -*-
/*!
 * @file ROS2ServiceTransport.h
 * @if jp
 * @brief DDSを利用するROS 2サービスアダプターの共通処理
 * @else
 * @brief Common support for DDS-based ROS 2 service adapters.
 * @endif
 */
#ifndef RTC_ROS2SERVICETRANSPORT_H
#define RTC_ROS2SERVICETRANSPORT_H
#include <rtm/ServiceTransportSupport.h>
#include <rtm/Manager.h>
#include <DDSServiceEndpoint.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>
namespace ROS2Service
{
  /*!
   * @if jp
   * @brief サービス型に依存しないDDS要求・応答の状態
   * @else
   * @brief Service-independent DDS request/reply state.
   * @endif
   */
  class ClientState
  {
  public:
    /*!
     * @if jp
     * @brief 既存DDS参加者へサービス用端点を作る
     * @else
     * @brief Create service endpoints on the existing DDS participant.
     * @endif
     */
    ClientState(const std::string& name, std::chrono::milliseconds timeout,
                const char* requestType, const char* responseType)
      : endpoint(new RTC::DDSServiceEndpoint(false, name, requestType, responseType)), timeout(timeout) {}
    /*!
     * @if jp
     * @brief 処理中の要求を完了させる
     * @else
     * @brief Drain in-flight requests.
     * @endif
     */
    ~ClientState() { stop(); }
    /*!
     * @if jp
     * @brief 要求を送信し自分の要求IDに一致する応答を待つ
     * @else
     * @brief Send a request and wait for a reply matching its identity.
     * @endif
     */
    RTC::ByteData call(RTC::ByteData data)
    {
      std::lock_guard<std::mutex> guard(mutex);
      if (!accepting.load()) { throw CORBA::OBJECT_NOT_EXIST(); }
      const auto deadline = std::chrono::steady_clock::now() + timeout;
      if (!endpoint->waitMatched(timeout)) { throw CORBA::TRANSIENT(); }
      RTC::DDSServiceIdentity request;
      if (!endpoint->request(data, request)) { throw CORBA::COMM_FAILURE(); }
      while (std::chrono::steady_clock::now() < deadline)
        {
          RTC::DDSServiceIdentity response;
          auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
          if (endpoint->take(data, response, remaining) && response == request)
            { return data; }
        }
      throw CORBA::TIMEOUT();
    }
    /*!
     * @if jp
     * @brief 新規要求を拒否し処理中要求が終わった後に端点を破棄する
     * @else
     * @brief Reject new calls and destroy endpoints after the active call completes.
     * @endif
     */
    void stop() noexcept
    {
      accepting.store(false);
      std::lock_guard<std::mutex> guard(mutex);
      endpoint.reset();
    }
  private:
    std::unique_ptr<RTC::DDSServiceEndpoint> endpoint;
    std::chrono::milliseconds timeout;
    std::mutex mutex;
    std::atomic<bool> accepting{true};
  };
  /*!
   * @if jp
   * @brief RTC Consumerへ型付きサービスを公開する生成Provider
   * @else
   * @brief Generated provider exposing a typed service to an RTC consumer.
   * @endif
   */
  template<class Traits>
  class Provider : public RTC::ServiceProviderBase<typename Traits::Servant>
  {
  public:
    /*!
     * @if jp
     * @brief 残存する端点を解放する
     * @else
     * @brief Release remaining endpoints.
     * @endif
     */
    ~Provider() override { shutdown(); }
    /*!
     * @if jp
     * @brief DDSクライアントとCORBAサーバーを作る
     * @else
     * @brief Create a DDS client and CORBA servant.
     * @endif
     */
    bool init(const coil::Properties& properties) override
    {
      const auto name = properties.getProperty("service.endpoint");
      const auto text = properties.getProperty("service.timeout_ms", "5000");
      std::size_t end = 0;
      const auto timeout = std::stoll(text, &end);
      if (end != text.size() || timeout < 1 || timeout > 60000 || name.empty()) { return false; }
      state = std::make_shared<ClientState>(name, std::chrono::milliseconds(timeout), Traits::requestType, Traits::responseType);
      this->activateServant(new typename Traits::Servant(state));
      return true;
    }
    /*!
     * @if jp
     * @brief 処理中要求を待ちサービス端点だけを解放する
     * @else
     * @brief Drain calls and release only the service endpoints.
     * @endif
     */
    void shutdown() noexcept override
    {
      if (state) { state->stop(); }
      RTC::ServiceProviderBase<typename Traits::Servant>::shutdown();
      state.reset();
    }
  private:
    std::shared_ptr<ClientState> state;
  };
  /*!
   * @if jp
   * @brief RTC Providerを呼び出す生成Consumer
   * @else
   * @brief Generated consumer invoking an RTC provider.
   * @endif
   */
  template<class Traits>
  class Consumer : public RTC::ServiceConsumerBase<typename Traits::Interface>
  {
  public:
    /*!
     * @if jp
     * @brief 残存するサービス資源を解放する
     * @else
     * @brief Release remaining service resources.
     * @endif
     */
    ~Consumer() override { this->shutdown(); }
    /*!
     * @if jp
     * @brief RTCサービス参照と公開名を保持する
     * @else
     * @brief Retain the target RTC reference and service name.
     * @endif
     */
    bool init(CORBA::Object_ptr target, const coil::Properties& properties) override
    {
      name = properties.getProperty("service.endpoint");
      return !name.empty() && this->bindTarget(target);
    }
    /*!
     * @if jp
     * @brief DDS要求受付とCORBA呼び出し用ワーカーを開始する
     * @else
     * @brief Start the DDS request reader and CORBA worker.
     * @endif
     */
    bool activate() override
    {
      if (worker.joinable()) { return true; }
      endpoint.reset(new RTC::DDSServiceEndpoint(true, name, Traits::requestType, Traits::responseType));
      accepting.store(true);
      worker = std::thread([this] { run(); });
      return true;
    }
    /*!
     * @if jp
     * @brief 新規受付を止め実行中の要求に応答してから端点を削除する
     * @else
     * @brief Stop accepting requests and remove endpoints after the active reply.
     * @endif
     */
    void deactivate() noexcept override
    {
      accepting.store(false);
      if (worker.joinable()) { worker.join(); }
      endpoint.reset();
    }
  private:
    /*!
     * @if jp
     * @brief DDS要求のIDを維持してRTCの応答を返す
     * @else
     * @brief Preserve the DDS request identity when returning the RTC response.
     * @endif
     */
    void run() noexcept
    {
      while (accepting.load())
        {
          try
            {
              RTC::ByteData data;
              RTC::DDSServiceIdentity identity;
              if (!endpoint->take(data, identity, std::chrono::milliseconds(5))) { continue; }
              auto response = Traits::invoke(this->targetReference(), data);
              endpoint->reply(response, identity);
            }
          catch (const CORBA::Exception& error) { std::cerr << "RTC service failed: " << error._name() << std::endl; }
          catch (const std::exception& error) { std::cerr << "DDS service failed: " << error.what() << std::endl; }
        }
    }
    std::string name;
    std::unique_ptr<RTC::DDSServiceEndpoint> endpoint;
    std::atomic<bool> accepting{false};
    std::thread worker;
  };
}

#endif // RTC_ROS2SERVICETRANSPORT_H
