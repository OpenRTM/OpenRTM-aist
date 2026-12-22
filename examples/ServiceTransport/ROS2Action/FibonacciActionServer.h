/*!
 * @file FibonacciActionServer.h
 * @if jp
 * @brief Fibonacciを非同期実行するRTCサーバー実装例
 * @else
 * @brief Sample asynchronous RTC Fibonacci action server.
 * @endif
 */
#ifndef OPENRTM_FIBONACCI_ACTION_SERVER_H
#define OPENRTM_FIBONACCI_ACTION_SERVER_H
#include <rtm/CorbaConsumer.h>
#include "FibonacciAction.hh"
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
/*!
 * @if jp
 * @brief RTC側でFibonacciを非同期実行するサンプルサービス
 * @else
 * @brief Sample RTC service executing Fibonacci asynchronously.
 * @endif
 */
class FibonacciActionServer : public POA_ROS2ActionInterop::FibonacciCommands
{
  std::mutex mutex;
  std::thread worker;
  std::atomic<bool> canceled{false};
  bool active{false};
public:
  RTC::CorbaConsumer<ROS2ActionInterop::FibonacciNotifications> notifications;
  std::atomic<unsigned> accepted{0},completed{0},errors{0};
  /*!
   * @if jp
   * @brief 実行中の計算を停止する
   * @else
   * @brief Stop an active computation.
   * @endif
   */
  ~FibonacciActionServer() override {stop();}
  /*!
   * @if jp
   * @brief 有効な入力をワーカーで処理する。ROS受理判断とUUID管理は行わない
   * @else
   * @brief Process valid input on a worker without ROS admission or UUID management.
   * @endif
   */
  CORBA::Boolean send_goal(CORBA::Long order) override
  {
    if(order<1 || order>46 || order==7) {return false;}
    std::lock_guard<std::mutex> guard(mutex);
    if(worker.joinable()) {worker.join();}
    ROS2ActionInterop::FibonacciNotifications_var target=ROS2ActionInterop::FibonacciNotifications::_narrow(notifications.getObject());
    if(CORBA::is_nil(target)) {return false;}
    active=true;canceled=false;++accepted;
    worker=std::thread([this,order,target]() {
      try
      {
        ROS2ActionInterop::IntSequence values;values.length(2);values[0]=0;values[1]=1;
        for(CORBA::Long i=1;i<order;++i)
        {
          if(canceled) {target->result(5,values);++completed;return;}
          auto length=values.length();values.length(length+1);values[length]=values[length-1]+values[length-2];
          target->feedback(values);
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        // Order 6 demonstrates application abort.
        target->result(order==6?6:4,values);++completed;
      }
      catch(const CORBA::BAD_INV_ORDER&) {} // Expected if the connector was removed.
      catch(const CORBA::OBJECT_NOT_EXIST&) {} // The generated notification servant was destroyed.
      catch(...) {++errors;}
    });
    return true;
  }
  /*!
   * @if jp
   * @brief 現在の計算を停止し通知ワーカーの終了を待つ
   * @else
   * @brief Stop the current computation and drain its notification worker.
   * @endif
   */
  CORBA::Boolean cancel() override
  {std::lock_guard<std::mutex> guard(mutex);if(!active) {return false;}canceled=true;if(worker.joinable()) {worker.join();}active=false;return true;}
  /*!
   * @if jp
   * @brief ワーカーを停止して終了を待つ
   * @else
   * @brief Stop and join the worker.
   * @endif
   */
  void stop()
  {std::lock_guard<std::mutex> guard(mutex);canceled=true;if(worker.joinable()) {worker.join();}active=false;}
};
#endif
