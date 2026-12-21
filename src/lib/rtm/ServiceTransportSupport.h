/*!
 * @file ServiceTransportSupport.h
 * @if jp
 * @brief 生成サービスアダプターのCORBA参照とServantの共通管理
 * @else
 * @brief Common CORBA reference and servant management for generated service adapters.
 * @endif
 */
// -*- C++ -*-
#ifndef RTC_SERVICETRANSPORTSUPPORT_H
#define RTC_SERVICETRANSPORTSUPPORT_H
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>

namespace RTC {
/*!
 * @if jp
 * @brief 生成Providerに共通するServant所有とPOA登録を管理する
 * @else
 * @brief Manage servant ownership and POA registration for generated providers.
 * @endif
 *
 * @details
 * @if jp
 * 派生クラスはinitでactivateServantを呼ぶ。外部通信を保持する場合は派生クラスの
 * デストラクタとshutdownで要求を停止・完了待ちしてから本クラスのshutdownを呼ぶ。
 * ライフサイクル操作の排他は呼び出し側で行う。
 * @else
 * Derived init calls activateServant. When holding external communication resources,
 * the derived destructor and shutdown must stop and drain requests before calling
 * this class's shutdown. Lifecycle operations require caller synchronization.
 * @endif
 */
template<class Servant>
class ServiceProviderBase : public ServiceProvider {
public:
  /*!
   * @if jp
   * @brief 未登録のProviderを作る
   * @else
   * @brief Construct an unregistered provider.
   * @endif
   */
  ServiceProviderBase() = default;
  /*!
   * @if jp
   * @brief 残存するPOA登録とServantを解放する
   * @else
   * @brief Release remaining POA registration and servant ownership.
   * @endif
   */
  ~ServiceProviderBase() override { releaseServant(); }
  /*!
   * @if jp
   * @brief Servant所有権の複製を禁止する
   * @else
   * @brief Prevent copying servant ownership.
   * @endif
   */
  ServiceProviderBase(const ServiceProviderBase&) = delete;
  /*!
   * @if jp
   * @brief Servant所有権の代入を禁止する
   * @else
   * @brief Prevent assigning servant ownership.
   * @endif
   */
  ServiceProviderBase& operator=(const ServiceProviderBase&) = delete;
  /*!
   * @if jp
   * @brief 呼び出し側が所有するCORBA参照を返す
   * @else
   * @brief Return a duplicated CORBA reference owned by the caller.
   * @endif
   */
  CORBA::Object_ptr getObject() override { return CORBA::Object::_duplicate(m_reference); }
  /*!
   * @if jp
   * @brief POA登録とServantを冪等に解放する
   * @else
   * @brief Release POA registration and servant ownership idempotently.
   * @endif
   */
  void shutdown() noexcept override { releaseServant(); }
protected:
  /*!
   * @if jp
   * @brief Servantの初期参照を引き取りshortcut POAへ登録する
   * @else
   * @brief Take the initial servant reference and activate it in the shortcut POA.
   * @endif
   */
  void activateServant(Servant* value) {
    PortableServer::Servant_var<Servant> incoming(value);
    if (!value) { throw CORBA::BAD_PARAM(); }
    if (m_servant.in()) { throw CORBA::BAD_INV_ORDER(); }
    m_poa = Manager::instance().getShortCutPOA();
    m_servant = incoming._retn();
    try {
      m_id = m_poa->activate_object(m_servant);
      m_active = true;
      m_reference = m_poa->id_to_reference(m_id);
    } catch (...) { releaseServant(); throw; }
  }
  /*!
   * @if jp
   * @brief 所有権を移さずServantを参照する
   * @else
   * @brief Access the servant without transferring ownership.
   * @endif
   */
  Servant* getServant() const noexcept { return m_servant.in(); }
  /*!
   * @if jp
   * @brief Servantの所有権を維持してPOAから解除する
   * @else
   * @brief Deactivate the servant while retaining ownership.
   * @endif
   */
  void deactivateServant() noexcept {
    if (m_active) {
      try { m_poa->deactivate_object(m_id); } catch (...) {}
      m_active = false;
    }
  }
  /*!
   * @if jp
   * @brief 登録解除後に参照とServantを解放する
   * @else
   * @brief Release references and servant ownership after deactivation.
   * @endif
   */
  void releaseServant() noexcept {
    deactivateServant();
    m_reference = CORBA::Object::_nil();
    m_servant = nullptr;
    m_poa = PortableServer::POA::_nil();
  }
private:
  PortableServer::POA_var m_poa;
  PortableServer::ObjectId_var m_id;
  PortableServer::Servant_var<Servant> m_servant;
  CORBA::Object_var m_reference;
  bool m_active{false};
};

/*!
 * @if jp
 * @brief 生成Consumerに共通する型検証とRTCサービス参照の所有を管理する
 * @else
 * @brief Manage typed RTC reference validation and ownership for generated consumers.
 * @endif
 * @details
 * @if jp
 * activate/deactivateはミドルウェア側で実装する。派生クラスのデストラクタはshutdownを
 * 呼んで要求を停止する。基底デストラクタから仮想のdeactivateは呼び出さない。
 * @else
 * Implement activate/deactivate for the middleware. The derived destructor must call
 * shutdown to stop requests. The base destructor does not invoke virtual deactivate.
 * @endif
 */
template<class Interface>
class ServiceConsumerBase : public ServiceConsumer {
public:
  /*!
   * @if jp
   * @brief 未接続のConsumerを作る
   * @else
   * @brief Construct an unbound consumer.
   * @endif
   */
  ServiceConsumerBase() = default;
  /*!
   * @if jp
   * @brief 保持するCORBA参照を解放する
   * @else
   * @brief Release the retained CORBA reference.
   * @endif
   */
  ~ServiceConsumerBase() override = default;
  /*!
   * @if jp
   * @brief 通信ライフサイクルの複製を禁止する
   * @else
   * @brief Prevent copying the communication lifecycle.
   * @endif
   */
  ServiceConsumerBase(const ServiceConsumerBase&) = delete;
  /*!
   * @if jp
   * @brief 通信ライフサイクルの代入を禁止する
   * @else
   * @brief Prevent assigning the communication lifecycle.
   * @endif
   */
  ServiceConsumerBase& operator=(const ServiceConsumerBase&) = delete;
  /*!
   * @if jp
   * @brief RTC参照を型検証して複製保持する
   * @else
   * @brief Narrow and retain a duplicated RTC reference.
   * @endif
   */
  bool init(CORBA::Object_ptr object, const coil::Properties&) override { return bindTarget(object); }
  /*!
   * @if jp
   * @brief 受付停止と処理完了後にRTC参照を解放する
   * @else
   * @brief Stop and drain requests before releasing the RTC reference.
   * @endif
   */
  void shutdown() noexcept override { this->deactivate(); m_target = Interface::_nil(); }
protected:
  /*!
   * @if jp
   * @brief RTC参照を型検証し保持する（受付停止中に呼ぶ）
   * @else
   * @brief Narrow and retain the RTC reference while request reception is stopped.
   * @endif
   */
  bool bindTarget(CORBA::Object_ptr object) {
    m_target = Interface::_narrow(object);
    return !CORBA::is_nil(m_target);
  }
  /*!
   * @if jp
   * @brief 所有権を移さず対象RTC参照を返す
   * @else
   * @brief Return the target RTC reference without transferring ownership.
   * @endif
   */
  typename Interface::_ptr_type target() const noexcept { return m_target.in(); }
  /*!
   * @if jp
   * @brief 所有権を保持したまま型付き参照変数を参照する
   * @else
   * @brief Access the typed reference variable without transferring ownership.
   * @endif
   */
  const typename Interface::_var_type& targetReference() const noexcept { return m_target; }
private:
  typename Interface::_var_type m_target;
};
}
#endif
