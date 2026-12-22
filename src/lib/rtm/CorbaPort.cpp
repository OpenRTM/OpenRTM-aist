// -*- C++ -*-
/*!
 * @file  CorbaPort.h
 * @brief CorbaPort class
 * @date  $Date: 2007-12-31 03:08:02 $
 * @author Noriaki Ando <n-ando@aist.go.jp>
 *
 * Copyright (C) 2006-2010
 *     Noriaki Ando
 *     Task-intelligence Research Group,
 *     Intelligent Systems Research Institute,
 *     National Institute of
 *         Advanced Industrial Science and Technology (AIST), Japan
 *     All rights reserved.
 *
 * $Id$
 *
 */

#include <rtm/SystemLogger.h>
#include <rtm/CorbaPort.h>
#include <rtm/CORBA_SeqUtil.h>
#include <rtm/NVUtil.h>
#include <rtm/Manager.h>
#include <rtm/ServiceTransport.h>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>

namespace RTC
{
  /*!
   * @if jp
   * @brief コネクタ単位のサービスアダプターと設定を管理する
   * @else
   * @brief Manage per-connector service adapters and their settings.
   * @endif
   */
  class CorbaPort::ServiceState
  {
  public:
    /*!
     * @if jp
     * @brief RTC Consumer側に生成したProviderを停止・破棄する
     * @else
     * @brief Stop and destroy a provider generated for an RTC consumer.
     * @endif
     */
    struct ConsumerDeleter
    {
      /*!
       * @if jp
       * @brief 生成したプロバイダーを停止してファクトリから破棄する
       * @else
       * @brief Stop and destroy a factory-owned provider.
       * @endif
       */
      void operator()(ServiceProvider* object) const noexcept
      {
        if (object == nullptr) { return; }
        object->shutdown();
        ServiceProviderFactory::instance().deleteObject(object);
      }
    };
    /*!
     * @if jp
     * @brief RTC Provider側に生成したConsumerを停止・破棄する
     * @else
     * @brief Stop and destroy a consumer generated for an RTC provider.
     * @endif
     */
    struct ProviderDeleter
    {
      /*!
       * @if jp
       * @brief 生成したコンシューマーを停止してファクトリから破棄する
       * @else
       * @brief Stop and destroy a factory-owned consumer.
       * @endif
       */
      void operator()(ServiceConsumer* object) const noexcept
      {
        if (object == nullptr) { return; }
        object->shutdown();
        ServiceConsumerFactory::instance().deleteObject(object);
      }
    };
    using ConsumerPtr = std::unique_ptr<ServiceProvider, ConsumerDeleter>;
    using ProviderPtr = std::unique_ptr<ServiceConsumer, ProviderDeleter>;
    /*!
     * @if jp
     * @brief 生成Providerと接続前のRTC Consumer参照を保持する
     * @else
     * @brief Retain a generated provider and the original RTC consumer reference.
     * @endif
     */
    struct ConsumerEntry
    {
      ConsumerPtr object;
      CORBA::Object_var original;
      std::string interfaceType;
    };
    /*!
     * @if jp
     * @brief RTC Providerに対応する生成Consumerを保持する
     * @else
     * @brief Retain the generated consumer associated with an RTC provider.
     * @endif
     */
    struct ProviderEntry
    {
      ProviderPtr object;
      std::string interfaceType;
    };
    /*!
     * @if jp
     * @brief 1つのコネクタが所有する生成アダプター群
     * @else
     * @brief Generated adapters owned by one connector.
     * @endif
     */
    struct Connection
    {
      std::map<std::string, ConsumerEntry> consumers;
      std::map<std::string, ProviderEntry> providers;
    };
    std::map<std::string, std::unique_ptr<Connection>> connections;
    std::map<std::string, coil::Properties> consumerSettings;
    std::map<std::string, coil::Properties> providerSettings;
    mutable std::mutex mutex;
    bool active{false};
  };

  namespace
  {
    /*!
     * @if jp
     * @brief エンドポイントの一意キーを作る
     * @else
     * @brief Form an unambiguous endpoint key.
     * @endif
     */
    std::string serviceKey(const std::string& instance, const std::string& type)
    {
      return type + "\n" + instance;
    }

    /*!
     * @if jp
     * @brief 共通設定に役割・インスタンス別設定を重ねる
     * @else
     * @brief Overlay role and instance settings on common service settings.
     * @endif
     */
    coil::Properties serviceOptions(const coil::Properties& properties,
                                    const std::string& role,
                                    const std::string& instance,
                                    const std::string& type)
    {
      coil::Properties result(properties);
      const auto* scoped = properties.findNode("service." + role + "." + instance);
      if (scoped != nullptr)
        {
          for (const auto& name : scoped->propertyNames())
            { result["service." + name] = scoped->getProperty(name); }
        }
      result["service.instance_name"] = instance;
      result["service.type_name"] = type;
      return result;
    }
  }

  bool CorbaPort::setConsumerInterface(const std::string& instance_name,
                                       const std::string& type_name,
                                       const std::string& interface_type,
                                       const coil::Properties& properties)
  {
    ConnectorProfileList_var connections = get_connector_profiles();
    if (connections->length() != 0 || interface_type.empty()) { return false; }
    std::lock_guard<std::mutex> guard(m_serviceState->mutex);
    for (auto& holder : m_consumers)
      {
        if (holder.instanceName() == instance_name && holder.typeName() == type_name)
          {
            auto options = serviceOptions(properties, "consumer", instance_name, type_name);
            options["service.interface_type"] = interface_type;
            m_serviceState->consumerSettings[serviceKey(instance_name, type_name)] = options;
            return true;
          }
      }
    return false;
  }

  bool CorbaPort::setProviderInterface(const std::string& instance_name,
                                       const std::string& type_name,
                                       const std::string& interface_type,
                                       const coil::Properties& properties)
  {
    ConnectorProfileList_var connections = get_connector_profiles();
    if (connections->length() != 0 || interface_type.empty()) { return false; }
    std::lock_guard<std::mutex> guard(m_serviceState->mutex);
    for (auto& holder : m_providers)
      {
        if (holder.instanceName() == instance_name && holder.typeName() == type_name)
          {
            auto options = serviceOptions(properties, "provider", instance_name, type_name);
            options["service.interface_type"] = interface_type;
            m_serviceState->providerSettings[serviceKey(instance_name, type_name)] = options;
            return true;
          }
      }
    return false;
  }

  coil::Properties CorbaPort::serviceConnectionOptions(const ConnectorProfile& profile,
                                                       const std::string& role,
                                                       const std::string& instance,
                                                       const std::string& type) const
  {
    auto options = serviceOptions(m_properties, role, instance, type);
    const auto& settings = role == "consumer" ? m_serviceState->consumerSettings
                                             : m_serviceState->providerSettings;
    auto selected = settings.find(serviceKey(instance, type));
    if (selected != settings.end()) { options << selected->second; }
    coil::Properties connectorOptions;
    NVUtil::copyToProperties(connectorOptions, profile.properties);
    options << serviceOptions(connectorOptions, role, instance, type);
    return options;
  }

  bool CorbaPort::isServiceConnection(const ConnectorProfile& profile) const
  {
    if (profile.ports.length() != 1) { return false; }
    for (auto& holder : m_consumers)
      {
        const auto options = serviceConnectionOptions(profile, "consumer", holder.m_instanceName, holder.m_typeName);
        if (options.getProperty("service.interface_type", "corba") != "corba" ||
            !options.getProperty("service.endpoint").empty()) { return true; }
      }
    for (auto& holder : m_providers)
      {
        const auto options = serviceConnectionOptions(profile, "provider", holder.m_instanceName, holder.m_typeName);
        if (options.getProperty("service.interface_type", "corba") != "corba") { return true; }
      }
    return false;
  }

  ReturnCode_t CorbaPort::connect(ConnectorProfile& profile)
  {
    // A local-only connector still needs its owning PortService for disconnect.
    if (profile.ports.length() == 0)
      {
        profile.ports.length(1);
        profile.ports[0] = getPortRef();
      }
    return PortBase::connect(profile);
  }

  ReturnCode_t CorbaPort::connectServices(const ConnectorProfile& profile)
  {
    const std::string id = profile.connector_id.in();
    std::unique_lock<std::mutex> guard(m_serviceState->mutex);
    if (m_serviceState->connections.count(id) != 0) { return RTC::PRECONDITION_NOT_MET; }
    // Consumer bindings are exclusive. Independent connectors use separate ports.
    if (!m_serviceState->connections.empty()) { return RTC::PRECONDITION_NOT_MET; }
    auto candidate = std::unique_ptr<ServiceState::Connection>(new ServiceState::Connection());
    auto& connection = m_serviceState->connections.emplace(id, std::move(candidate)).first->second;
    try
      {
        for (auto& holder : m_consumers)
          {
            auto options = serviceConnectionOptions(profile, "consumer", holder.instanceName(), holder.typeName());
            const auto type = options.getProperty("service.interface_type", "corba");
            if (type == "corba" && options.getProperty("service.endpoint").empty()) { continue; }
            auto& entry = connection->consumers[serviceKey(holder.instanceName(), holder.typeName())];
            entry.original = CORBA::Object::_duplicate(holder.m_consumer->getObject());
            entry.interfaceType = type;
            auto& factory = ServiceProviderFactory::instance();
            entry.object.reset(factory.createObject(type + ":" + holder.typeName()));
            if (!entry.object) { entry.object.reset(factory.createObject(type)); }
            if (!entry.object || !entry.object->init(options))
              { throw std::runtime_error("Cannot initialize generated service provider"); }
            CORBA::Object_var reference = entry.object->getObject();
            if (CORBA::is_nil(reference) || !holder.m_consumer->setObject(reference))
              { throw std::runtime_error("Incompatible generated service provider"); }
          }
        for (auto& holder : m_providers)
          {
            auto options = serviceConnectionOptions(profile, "provider", holder.instanceName(), holder.typeName());
            const auto type = options.getProperty("service.interface_type", "corba");
            if (type == "corba") { continue; }
            auto& entry = connection->providers[serviceKey(holder.instanceName(), holder.typeName())];
            entry.interfaceType = type;
            auto& factory = ServiceConsumerFactory::instance();
            entry.object.reset(factory.createObject(type + ":" + holder.typeName()));
            if (!entry.object) { entry.object.reset(factory.createObject(type)); }
            CORBA::ORB_var orb = Manager::instance().getORB();
            CORBA::Object_var reference = orb->string_to_object(holder.ior().c_str());
            if (!entry.object || !entry.object->init(reference, options))
              { throw std::runtime_error("Cannot initialize generated service consumer"); }
          }
        if (m_serviceState->active)
          {
            for (auto& entry : connection->providers)
              {
                if (!entry.second.object->activate())
                  { throw std::runtime_error("Cannot activate generated service consumer"); }
              }
          }
        return RTC::RTC_OK;
      }
    catch (...)
      {
        guard.unlock();
        disconnectServices(id);
        return RTC::RTC_ERROR;
      }
  }

  bool CorbaPort::disconnectServices(const std::string& id)
  {
    std::unique_ptr<ServiceState::Connection> owned;
    {
      std::lock_guard<std::mutex> guard(m_serviceState->mutex);
      auto found = m_serviceState->connections.find(id);
      if (found == m_serviceState->connections.end()) { return false; }
      owned = std::move(found->second);
      m_serviceState->connections.erase(found);
    }
    // Do not hold the state mutex while waiting for application calls to finish.
    auto& connection = *owned;
    for (auto& entry : connection.providers)
      { if (entry.second.object) { entry.second.object->deactivate(); } }
    for (auto& holder : m_consumers)
      {
        auto entry = connection.consumers.find(serviceKey(holder.instanceName(), holder.typeName()));
        if (entry == connection.consumers.end()) { continue; }
        if (CORBA::is_nil(entry->second.original)) { holder.m_consumer->releaseObject(); }
        else { holder.m_consumer->setObject(entry->second.original); }
      }
    return true;
  }

  std::string CorbaPort::getConsumerInterface(const std::string& instance_name,
                                              const std::string& type_name) const
  {
    std::lock_guard<std::mutex> guard(m_serviceState->mutex);
    for (const auto& holder : m_consumers)
      {
        if (holder.m_instanceName == instance_name && holder.m_typeName == type_name)
          { return serviceConnectionOptions(ConnectorProfile(), "consumer", instance_name, type_name)
              .getProperty("service.interface_type", "corba"); }
      }
    return "";
  }

  std::string CorbaPort::getProviderInterface(const std::string& instance_name,
                                              const std::string& type_name) const
  {
    std::lock_guard<std::mutex> guard(m_serviceState->mutex);
    for (const auto& holder : m_providers)
      {
        if (holder.m_instanceName == instance_name && holder.m_typeName == type_name)
          { return serviceConnectionOptions(ConnectorProfile(), "provider", instance_name, type_name)
              .getProperty("service.interface_type", "corba"); }
      }
    return "";
  }

  /*!
   * @if jp
   * @brief コンストラクタ
   * @else
   * @brief Constructor
   * @endif
   */
  CorbaPort::CorbaPort(const char* name)
    : PortBase(name), m_serviceState(new ServiceState())
  {
    addProperty("port.port_type", "CorbaPort");
  }

  /*!
   * @if jp
   * @brief 仮想デストラクタ
   * @else
   * @brief Virtual destructor
   * @endif
   */
  CorbaPort::~CorbaPort()
  {
    // Restore references while the registered Consumer holders still exist.
    while (!m_serviceState->connections.empty())
      { disconnectServices(m_serviceState->connections.begin()->first); }
  }

  /*!
   * @if jp
   * @brief プロパティの初期化
   * @else
   * @brief Initializing properties
   * @endif
   */
  void CorbaPort::init(coil::Properties& prop)
  {
    RTC_TRACE(("init()"));
    RTC_PARANOID(("given properties:"));
    RTC_DEBUG_STR((prop));

    m_properties << prop;
#ifndef ORB_IS_RTORB
    NVList nv(0);
#else
    SDOPackage_NVList nv;
#endif
    NVUtil::copyFromProperties(nv, m_properties);
    CORBA_SeqUtil::push_back_list(m_profile.properties, nv);
    RTC_PARANOID(("updated properties:"));
    RTC_DEBUG_STR((m_properties));

    int num(-1);
    if (!coil::stringTo(num, m_properties.getProperty("connection_limit",
                                                      "-1").c_str()))
      {
        RTC_ERROR(("invalid connection_limit value: %s",
                   m_properties.getProperty("connection_limit").c_str()));
      }

    setConnectionLimit(num);
  }

  /*!
   * @if jp
   * @brief Provider を登録する
   * @else
   * @brief Register the provider
   * @endif
   */
  bool
  CorbaPort::registerProvider(const char* instance_name,
                              const char* type_name,
                              PortableServer::RefCountServantBase& provider)
  {
    RTC_TRACE(("registerProvider(instance=%s, type_name=%s)",
               instance_name, type_name));

    try
      {
        CorbaProviderHolder providerholder(type_name, instance_name, &provider);
        m_providers.emplace_back(std::move(providerholder));
      }
    catch (...)
      {
        RTC_ERROR(("appending provider interface failed"));
        return false;
      }

    if (!appendInterface(instance_name, type_name, RTC::PROVIDED))
      {
        RTC_ERROR(("appending provider interface failed"));
        return false;
      }

    return true;
  }

  /*!
   * @if jp
   * @brief Consumer を登録する
   * @else
   * @brief Register the consumer
   * @endif
   */
  bool
  CorbaPort::registerConsumer(const char* instance_name,
                              const char* type_name,
                              CorbaConsumerBase& consumer)
  {
    RTC_TRACE(("registerConsumer()"));

    if (!appendInterface(instance_name, type_name, RTC::REQUIRED))
      {
        return false;
      }

    m_consumers.emplace_back(CorbaConsumerHolder(type_name,
                                              instance_name,
                                              &consumer));

    return true;
  }

  //============================================================
  // Local operations
  //============================================================

  /*!
   * @if jp
   * @brief Port の全てのインターフェースを activates する
   * @else
   * @brief Activate all Port interfaces
   * @endif
   */
  void CorbaPort::activateInterfaces()
  {
    bool alreadyActive;
    {
      std::lock_guard<std::mutex> guard(m_serviceState->mutex);
      alreadyActive = m_serviceState->active;
      m_serviceState->active = true;
    }
    for(auto & provider : m_providers)
      {
        provider.activate();
      }
    if (alreadyActive) { return; }
    try
      {
        for (auto& connection : m_serviceState->connections)
          for (auto& entry : connection.second->providers)
          {
            if (!entry.second.object->activate())
              { throw std::runtime_error("Cannot activate service provider: " + entry.first); }
          }
      }
    catch (...)
      {
        deactivateInterfaces();
        throw;
      }
  }

  /*!
   * @if jp
   * @brief 全ての Port のインターフェースを deactivates する
   * @else
   * @brief Deactivate all Port interfaces
   * @endif
   */
  void CorbaPort::deactivateInterfaces()
  {
    for (auto& connection : m_serviceState->connections)
          for (auto& entry : connection.second->providers)
      { entry.second.object->deactivate(); }
    for(auto & provider : m_providers)
      {
        provider.deactivate();
      }
    std::lock_guard<std::mutex> guard(m_serviceState->mutex);
    m_serviceState->active = false;
  }

  //============================================================
  // protected functions
  //============================================================
  /*!
   * @if jp
   * @brief Interface 情報を公開する
   * @else
   * @brief Publish interface information
   * @endif
   */
  ReturnCode_t
  CorbaPort::publishInterfaces(ConnectorProfile& connector_profile)
  {
    RTC_TRACE(("publishInterfaces()"));

    ReturnCode_t returnvalue = _publishInterfaces();
    if (returnvalue != RTC::RTC_OK) { return returnvalue; }
    {
      std::lock_guard<std::mutex> guard(m_serviceState->mutex);
      if (!m_serviceState->connections.empty()) { return RTC::PRECONDITION_NOT_MET; }
    }
    if (isServiceConnection(connector_profile))
      {
        {
          std::lock_guard<std::mutex> guard(m_profile_mutex);
          if (m_profile.connector_profiles.length() != 0) { return RTC::PRECONDITION_NOT_MET; }
        }
        return RTC::RTC_OK;
      }

    NVList properties;
    for(auto & provider : m_providers)
      {
        //------------------------------------------------------------
        // new version descriptor
        // <comp_iname>.port.<port_name>.provided.<type_name>.<instance_name>
        std::string newdesc((const char*)m_profile.name);
        newdesc.insert(m_ownerInstanceName.size(), ".port");
        newdesc += ".provided." + provider.descriptor();
        CORBA_SeqUtil::
          push_back(properties,
                    NVUtil::newNV(newdesc.c_str(), provider.ior().c_str()));

        //------------------------------------------------------------
        // old version descriptor
        // port.<type_name>.<instance_name>
        std::string olddesc = "port." + provider.descriptor();
        CORBA_SeqUtil::
          push_back(properties,
                    NVUtil::newNV(olddesc.c_str(), provider.ior().c_str()));
      }

#ifdef ORB_IS_RTORB
    {
      CORBA::ULong len1(connector_profile.properties.length());
      CORBA::ULong len2(properties.length());
      CORBA::ULong len(len1 + len2);
      connector_profile.properties.length(len);

      for (CORBA::ULong i = 0; i < len2; ++i)
        {
          connector_profile.properties[len1 + i] = properties[i];
        }
    }
#else  // ORB_IS_RTORB
    CORBA_SeqUtil::push_back_list(connector_profile.properties, properties);
#endif

    RTC_DEBUG_STR((NVUtil::toString(properties)));

    return RTC::RTC_OK;
  }

  /*!
   * @if jp
   * @brief Interface に接続する
   * @else
   * @brief Subscribe to interfaces
   * @endif
   */
  ReturnCode_t
  CorbaPort::subscribeInterfaces(const ConnectorProfile& connector_profile)
  {
    RTC_TRACE(("subscribeInterfaces()"));
    if (isServiceConnection(connector_profile))
      {
        {
          std::lock_guard<std::mutex> guard(m_profile_mutex);
          if (m_profile.connector_profiles.length() != 0) { return RTC::PRECONDITION_NOT_MET; }
        }
        if (_publishInterfaces() != RTC::RTC_OK) { return RTC::RTC_ERROR; }
        return connectServices(connector_profile);
      }
    {
      std::lock_guard<std::mutex> guard(m_serviceState->mutex);
      if (!m_serviceState->connections.empty()) { return RTC::PRECONDITION_NOT_MET; }
    }

    const NVList& nv(connector_profile.properties);
    RTC_DEBUG_STR((NVUtil::toString(nv)));

    bool strict(false);  // default is "best_effort"
    CORBA::Long index(NVUtil::find_index(nv, "port.connection.strictness"));
    if (index >=  0)
      {
        const char* strictness = nullptr;
        nv[index].value >>= strictness;
        if (std::string("best_effort") == strictness)
          {
            strict = false;
          }
        else if (std::string("strict") == strictness)
          {
            strict = true;
          }
        else
          {
            strict = false;
          }
        RTC_DEBUG(("Connetion strictness is: %s",
                   strict ? "strict" : "best_effort"));
      }

    for (auto & consumer : m_consumers)
      {
        std::string ior = std::string();
        if (findProvider(nv, consumer, ior))
          {
            setObject(ior, consumer);
            continue;
          }
        if (findProviderOld(nv, consumer, ior))
          {
            setObject(ior, consumer);
            continue;
          }

        // never come here without error
        // if strict connection option is set, error is returned.
        if (strict)
          {
            RTC_ERROR(("subscribeInterfaces() failed."));
            return RTC::RTC_ERROR;
          }
      }

    RTC_TRACE(("subscribeInterfaces() successfully finished."));

    return RTC::RTC_OK;
  }

  /*!
   * @if jp
   * @brief Interface への接続を解除する
   * @else
   * @brief Unsubscribe interfaces
   * @endif
   */
  void
  CorbaPort::unsubscribeInterfaces(const ConnectorProfile& connector_profile)
  {
    RTC_TRACE(("unsubscribeInterfaces()"));
    if (disconnectServices(connector_profile.connector_id.in())) { return; }
    if (isServiceConnection(connector_profile)) { return; }

    const NVList& nv(connector_profile.properties);
    RTC_DEBUG_STR((NVUtil::toString(nv)));

    for (auto & consumer : m_consumers)
      {
        std::string ior;
        if (findProvider(nv, consumer, ior))
          {
            RTC_DEBUG(("Correspoinding consumer found."));
            releaseObject(ior, consumer);
            continue;
          }
        if (findProviderOld(nv, consumer, ior))
          {
            RTC_DEBUG(("Correspoinding consumer found."));
            releaseObject(ior, consumer);
            continue;
          }
      }
  }

  /*!
   * @if jp
   * @brief Consumer に合致する Provider を NVList の中から見つける
   * @else
   * @brief Find out a provider corresponding to the consumer from NVList
   * @endif
   */
  bool CorbaPort::findProvider(const NVList& nv, CorbaConsumerHolder& cons,
                               std::string& iorstr)
  {
    // new consumer interface descriptor
    std::string newdesc((const char*)m_profile.name);
    newdesc.insert(m_ownerInstanceName.size(), ".port");
    newdesc += ".required." + cons.descriptor();

    // find a NameValue of the consumer
    CORBA::Long cons_index(NVUtil::find_index(nv, newdesc.c_str()));
    if (cons_index < 0) { return false; }

    const char* provider(nullptr);
    if (!(nv[cons_index].value >>= provider))
      {
        RTC_WARN(("Cannot extract Provider interface descriptor"));
        return false;
      }

    // find a NameValue of the provider
    CORBA::Long prov_index(NVUtil::find_index(nv, provider));
    if (prov_index < 0) { return false; }

    const char* ior(nullptr);
    if (!(nv[prov_index].value >>= ior))
      {
        RTC_WARN(("Cannot extract Provider IOR string"));
        return false;
      }
    iorstr = std::string(ior);
    RTC_DEBUG(("interface matched with new descriptor: %s", newdesc.c_str()));
    return true;
  }

  /*!
   * @if jp
   * @brief Consumer に合致する Provider を NVList の中から見つける
   * @else
   * @brief Find out a provider corresponding to the consumer from NVList
   * @endif
   */
  bool CorbaPort::findProviderOld(const NVList&nv, CorbaConsumerHolder& cons,
                                  std::string& iorstr)
  {
    // old consumer interface descriptor
    std::string olddesc("port."); olddesc += cons.descriptor();

    // find a NameValue of the provider same as olddesc
    CORBA::Long index(NVUtil::find_index(nv, olddesc.c_str()));
    if (index < 0) { return false; }

    const char* ior(nullptr);
    if (!(nv[index].value >>= ior))
      {
        RTC_WARN(("Cannot extract Provider IOR string"));
        return false;
      }
    iorstr = ior;
    RTC_INFO(("interface matched with old descriptor: %s", olddesc.c_str()));
    return true;
  }

  /*!
   * @if jp
   * @brief Consumer に IOR をセットする
   * @else
   * @brief Setting IOR to Consumer
   * @endif
   */
  bool CorbaPort::setObject(const std::string& ior, CorbaConsumerHolder& cons)
  {
    // if ior string is "null" or "nil", ignore it.
    if (std::string("null") == ior) { return true; }
    if (std::string("nil")  == ior) { return true; }
    // IOR should be started by "IOR:"
    if (std::string("IOR:").compare(0, 4, ior.c_str(), 4) != 0)
      {
        return false;
      }

    // set IOR to the consumer
    if (!cons.setObject(ior.c_str()))
      {
        RTC_ERROR(("Cannot narrow reference"));
        return false;
      }
    RTC_TRACE(("setObject() done"));
    return true;
  }

  /*!
   * @if jp
   * @brief Consumer のオブジェクトをリリースする
   * @else
   * @brief Releasing Consumer Object
   * @endif
   */
  bool CorbaPort::releaseObject(const std::string& ior,
                                CorbaConsumerHolder& cons)
  {
    if (ior == cons.getIor())
      {
        cons.releaseObject();
        RTC_DEBUG(("Consumer %s released.", cons.descriptor().c_str()));
        return true;
      }
    RTC_WARN(("IORs between Consumer and Connector are different."));
    return false;
  }

  /*!
   * @if jp
   * @brief CorbaConsumerHolder class
   * @else
   * @brief CorbaConsumerHolder class
   * @endif
   */

  /*!
   * @if jp
   * @brief デストラクタ
   * @else
   * @brief destructor
   * @endif
   */
  CorbaPort::CorbaConsumerHolder::~CorbaConsumerHolder() = default;

} // namespace RTC
