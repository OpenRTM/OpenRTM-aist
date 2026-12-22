/*!
 * @file RotateAbsoluteActionServer.h
 * @if jp
 * @brief 回転Actionを非同期実行するRTCサーバー実装例
 * @else
 * @brief Sample asynchronous RTC rotation action server.
 * @endif
 */
#ifndef OPENRTM_ROTATE_ABSOLUTE_ACTION_SERVER_H
#define OPENRTM_ROTATE_ABSOLUTE_ACTION_SERVER_H
#include <rtm/CorbaConsumer.h>
#include "RotateAbsoluteAction.hh"
#include <atomic>
#include <cmath>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
/*!
 * @if jp
 * @brief RTC側で回転Actionを非同期実行するサンプルサービス
 * @else
 * @brief Sample RTC service executing rotation asynchronously.
 * @endif
 */
class RotateAbsoluteActionServer : public POA_ROS2ActionInterop::RotateCommands
{
  std::mutex mutex;
  std::thread worker;
  std::atomic<bool> canceled{false};
  bool active{false};
public:
  RTC::CorbaConsumer<ROS2ActionInterop::RotateNotifications> notifications;
  std::atomic<unsigned> accepted{0},completed{0},errors{0};
  /*!
   * @if jp
   * @brief 実行中の計算を停止する
   * @else
   * @brief Stop an active computation.
   * @endif
   */
  ~RotateAbsoluteActionServer() override {stop();}
  /*!
   * @if jp
   * @brief 有効な入力をワーカーで処理する。ROS受理判断とUUID管理は行わない
   * @else
   * @brief Process valid input on a worker without ROS admission or UUID management.
   * @endif
   */
  CORBA::Boolean rotate(CORBA::Float theta) override
  {
    if(!std::isfinite(theta) || theta==7.0f) {return false;}
    std::lock_guard<std::mutex> guard(mutex);
    if(worker.joinable()) {worker.join();}
    ROS2ActionInterop::RotateNotifications_var target=ROS2ActionInterop::RotateNotifications::_narrow(notifications.getObject());
    if(CORBA::is_nil(target)) {return false;}
    active=true;canceled=false;++accepted;
    worker=std::thread([this,theta,target]() {
      try
      {
        const int steps=(std::fabs(theta)<=2.0f || theta==6.0f)?8:30;
        float delta=0;
        for(int i=0;i<steps;++i)
        {
          if(canceled) {target->result(5,delta);++completed;return;}
          delta=theta*(static_cast<float>(i+1)/static_cast<float>(steps));
          target->feedback(theta-delta);
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        // Theta 6 demonstrates application abort.
        target->result(theta==6.0f?6:4,delta);++completed;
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
