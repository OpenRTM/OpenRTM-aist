// -*- C++ -*-
/*!
 * @file ServiceTransport.h
 * @if jp
 * @brief ミドルウェア非依存のサービスアダプターとファクトリ
 * @else
 * @brief Middleware-independent service transport extension points.
 * @endif
 */
#ifndef RTC_SERVICETRANSPORT_H
#define RTC_SERVICETRANSPORT_H

#include <coil/Factory.h>
#include <coil/Properties.h>
#include <rtm/idl/RTCSkel.h>

namespace RTC
{
  /*!
   * @if jp
   * @brief RTCのCORBA呼び出しを外部ミドルウェアへ橋渡しするプロバイダー
   * @else
   * @brief Bridge RTC CORBA calls to an external middleware client.
   * @endif
   */
  class ServiceProvider
  {
  public:
    /*!
     * @if jp
     * @brief 仮想デストラクタ
     * @else
     * @brief Virtual destructor.
     * @endif
     */
    virtual ~ServiceProvider();
    /*!
     * @if jp
     * @brief 設定から型に対応するローカルCORBAサーバーと外部クライアントを準備する
     * @else
     * @brief Prepare a typed local CORBA servant and an external client.
     * @endif
     */
    virtual bool init(const coil::Properties& properties) = 0;
    /*!
     * @if jp
     * @brief ローカルCORBAサーバーの複製参照を返す（呼び出し側が所有する）
     * @else
     * @brief Return a duplicated local CORBA reference owned by the caller.
     * @endif
     */
    virtual CORBA::Object_ptr getObject() = 0;
    /*!
     * @if jp
     * @brief 通信と呼び出しを停止して資源を解放する（再呼び出し可能）
     * @else
     * @brief Stop calls and communication, then release resources idempotently.
     * @endif
     */
    virtual void shutdown() noexcept = 0;
  };

  /*!
   * @if jp
   * @brief 外部サービス要求を既存RTCのCORBAサーバーへ橋渡しするコンシューマー
   * @else
   * @brief Bridge external service requests to an existing RTC CORBA server.
   * @endif
   */
  class ServiceConsumer
  {
  public:
    /*!
     * @if jp
     * @brief 仮想デストラクタ
     * @else
     * @brief Virtual destructor.
     * @endif
     */
    virtual ~ServiceConsumer();
    /*!
     * @if jp
     * @brief 対象CORBA参照を複製して保持し、外部サーバーを準備する
     * @else
     * @brief Duplicate the target CORBA reference and prepare an external server.
     * @endif
     */
    virtual bool init(CORBA::Object_ptr target,
                      const coil::Properties& properties) = 0;
    /*!
     * @if jp
     * @brief 外部サービスの受付を開始する
     * @else
     * @brief Start accepting external requests.
     * @endif
     */
    virtual bool activate() = 0;
    /*!
     * @if jp
     * @brief 受付を停止して処理中の要求の終了を待つ（再呼び出し可能）
     * @else
     * @brief Stop accepting requests and drain in-flight calls idempotently.
     * @endif
     */
    virtual void deactivate() noexcept = 0;
    /*!
     * @if jp
     * @brief 通信資源を解放する（再呼び出し可能）
     * @else
     * @brief Release communication resources idempotently.
     * @endif
     */
    virtual void shutdown() noexcept = 0;
  };

  using ServiceProviderFactory = coil::GlobalFactory<ServiceProvider>;
  using ServiceConsumerFactory = coil::GlobalFactory<ServiceConsumer>;

  /*!
   * @if jp
   * @brief 標準のCORBAサービス通信をファクトリに登録する
   * @else
   * @brief Register the standard CORBA service transports in the factories.
   * @endif
   */
  void ServiceTransportInit();
}

#if defined(_WIN32)
EXTERN template class DLL_PLUGIN coil::GlobalFactory<RTC::ServiceProvider>;
EXTERN template class DLL_PLUGIN coil::GlobalFactory<RTC::ServiceConsumer>;
#elif defined(__GNUC__)
EXTERN template class coil::GlobalFactory<RTC::ServiceProvider>;
EXTERN template class coil::GlobalFactory<RTC::ServiceConsumer>;
#endif
#endif
