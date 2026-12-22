/*!
 * @file MinimalServiceTransport.cpp
 * @if jp
 * @brief 最小構成のサービスアダプターをファクトリへ登録する
 * @else
 * @brief Register minimal service adapters with their factories.
 * @endif
 */
#include <rtm/Manager.h>
/*!
 * @if jp
 * @brief ローカルProviderを登録する
 * @else
 * @brief Register the local provider.
 * @endif
 */
void RegisterLocalEchoProvider();
/*!
 * @if jp
 * @brief 周期Consumerを登録する
 * @else
 * @brief Register the periodic consumer.
 * @endif
 */
void RegisterPeriodicEchoConsumer();
#ifdef _WIN32
#define SAMPLE_EXPORT __declspec(dllexport)
#else
#define SAMPLE_EXPORT
#endif
/*!
 * @if jp
 * @brief 最小アダプターをファクトリへ登録する
 * @else
 * @brief Register the minimal adapters in their factories.
 * @endif
 */
extern "C" SAMPLE_EXPORT void MinimalServiceTransportInit(RTC::Manager*) {
  RegisterLocalEchoProvider();
  RegisterPeriodicEchoConsumer();
}
