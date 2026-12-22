/*!
 * @file PeriodicEchoConsumer.cpp
 * @if jp
 * @brief 周期スレッドからRTCを呼び出す生成Consumerのサンプル
 * @else
 * @brief Sample generated consumer invoking RTC from a periodic thread.
 * @endif
 */
#include <rtm/ServiceTransportSupport.h>
#include "MinimalEcho.hh"
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>
namespace {
/*!
 * @if jp
 * @brief RTC Providerを呼び出す生成Consumer
 * @else
 * @brief Generated consumer invoking an RTC provider.
 * @endif
 */
class Consumer : public RTC::ServiceConsumerBase<Minimal::EchoService> {
  std::chrono::milliseconds interval{500};
  std::mutex mutex;
  std::condition_variable changed;
  bool running{false};
  std::thread worker;
public:
  /*!
   * @if jp
   * @brief スレッドを停止してから参照を解放する
   * @else
   * @brief Stop the thread before releasing the target reference.
   * @endif
   */
  ~Consumer() override { shutdown(); }
  /*!
   * @if jp
   * @brief RTC参照と呼び出し周期を設定する
   * @else
   * @brief Set the RTC target and invocation interval.
   * @endif
   */
  bool init(CORBA::Object_ptr object, const coil::Properties& properties) override {
    const auto text = properties.getProperty("service.interval_ms", "500");
    std::size_t end = 0;
    const auto value = std::stoll(text, &end);
    if (end != text.size() || value < 1 || value > 60000) { return false; }
    interval = std::chrono::milliseconds(value);
    return bindTarget(object);
  }
  /*!
   * @if jp
   * @brief 周期スレッドを開始する
   * @else
   * @brief Start the periodic thread.
   * @endif
   */
  bool activate() override {
    std::lock_guard<std::mutex> lock(mutex);
    if (worker.joinable()) { return true; }
    if (CORBA::is_nil(target())) { return false; }
    running = true;
    try { worker = std::thread([this] { run(); }); }
    catch (...) { running = false; throw; }
    return true;
  }
  /*!
   * @if jp
   * @brief 待機を解除し処理中の呼び出しとスレッドの終了を待つ
   * @else
   * @brief Wake the wait and join the thread after the active call completes.
   * @endif
   */
  void deactivate() noexcept override {
    { std::lock_guard<std::mutex> lock(mutex); running = false; }
    changed.notify_all();
    if (worker.joinable()) { worker.join(); }
  }
private:
  /*!
   * @if jp
   * @brief 周期的にRTC Providerのechoを呼ぶ
   * @else
   * @brief Periodically call echo on the RTC provider.
   * @endif
   */
  void run() noexcept {
    std::unique_lock<std::mutex> lock(mutex);
    while (running) {
      lock.unlock();
      try {
        CORBA::String_var reply = target()->echo("tick");
        std::cout << "Periodic Consumer received: " << reply.in() << std::endl;
      } catch (const CORBA::Exception& error) {
        std::cerr << "Periodic Consumer: " << error._name() << std::endl;
      } catch (const std::exception& error) {
        std::cerr << "Periodic Consumer: " << error.what() << std::endl;
      }
      lock.lock();
      changed.wait_for(lock, interval, [this] { return !running; });
    }
  }
};
}
/*!
 * @if jp
 * @brief 周期Consumerをファクトリへ登録する
 * @else
 * @brief Register the periodic consumer factory.
 * @endif
 */
void RegisterPeriodicEchoConsumer() {
  RTC::ServiceConsumerFactory::instance().addFactory("minimal:Minimal::EchoService",
    coil::Creator<RTC::ServiceConsumer, Consumer>, coil::Destructor<RTC::ServiceConsumer, Consumer>);
}
