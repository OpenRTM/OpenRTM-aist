// -*- C++ -*-
#include <rtm/ServiceTransport.h>
#include <rtm/Manager.h>

namespace RTC
{
  ServiceProvider::~ServiceProvider() = default;
  ServiceConsumer::~ServiceConsumer() = default;

  namespace
  {
    class CorbaServiceProvider : public ServiceProvider
    {
    public:
      /*!
       * @if jp
       * @brief CORBA参照文字列を設定する
       * @else
       * @brief Set a stringified CORBA reference.
       * @endif
       */
      bool init(const coil::Properties& properties) override
      {
        try
          {
            const std::string endpoint = properties.getProperty("service.endpoint");
            if (endpoint.empty()) { return false; }
            CORBA::ORB_var orb = Manager::instance().getORB();
            m_object = orb->string_to_object(endpoint.c_str());
            return !CORBA::is_nil(m_object);
          }
        catch (const CORBA::Exception&) { return false; }
      }
      /*!
       * @if jp
       * @brief 複製参照を返す
       * @else
       * @brief Return a duplicated reference.
       * @endif
       */
      CORBA::Object_ptr getObject() override
      {
        return CORBA::Object::_duplicate(m_object);
      }
      /*!
       * @if jp
       * @brief 参照を解放する
       * @else
       * @brief Release the reference.
       * @endif
       */
      void shutdown() noexcept override { m_object = CORBA::Object::_nil(); }
    private:
      CORBA::Object_var m_object;
    };

    class CorbaServiceConsumer : public ServiceConsumer
    {
    public:
      /*!
       * @if jp
       * @brief 対象参照を保持する
       * @else
       * @brief Retain the target reference.
       * @endif
       */
      bool init(CORBA::Object_ptr target, const coil::Properties&) override
      {
        m_object = CORBA::Object::_duplicate(target);
        return !CORBA::is_nil(m_object);
      }
      /*!
       * @if jp
       * @brief 対象参照を確認する
       * @else
       * @brief Validate the target reference.
       * @endif
       */
      bool activate() override { return !CORBA::is_nil(m_object); }
      /*!
       * @if jp
       * @brief 受付停止はCorbaPortに委譲する
       * @else
       * @brief Delegate request deactivation to CorbaPort.
       * @endif
       */
      void deactivate() noexcept override {}
      /*!
       * @if jp
       * @brief 参照を解放する
       * @else
       * @brief Release the reference.
       * @endif
       */
      void shutdown() noexcept override { m_object = CORBA::Object::_nil(); }
    private:
      CORBA::Object_var m_object;
    };
  }

  void ServiceTransportInit()
  {
    ServiceProviderFactory::instance().addFactory("corba",
      coil::Creator<ServiceProvider, CorbaServiceProvider>,
      coil::Destructor<ServiceProvider, CorbaServiceProvider>);
    ServiceConsumerFactory::instance().addFactory("corba",
      coil::Creator<ServiceConsumer, CorbaServiceConsumer>,
      coil::Destructor<ServiceConsumer, CorbaServiceConsumer>);
  }
}
