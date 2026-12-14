#pragma once
#include <coil/Properties.h>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace OrinArm {
struct Config {
  std::string backend, server, robot;
  bool allowMotion{false};
  /*! @if jp @brief 接続設定を検証する @else @brief Validate connection settings. @endif */
  static Config parse(const coil::Properties& properties);
};
class NoServo : public std::runtime_error { public:
  /*! @if jp @brief サーボ未投入を通知する @else @brief Report that the servo is off. @endif */
  NoServo() : std::runtime_error("Servo is not enabled by this session") {} };
class Backend {
public:
  /*! @if jp @brief バックエンドを破棄する @else @brief Destroy the backend. @endif */
  virtual ~Backend() = default;
  /*! @if jp @brief 接続する @else @brief Open the connection. @endif */
  virtual void open(const Config&) = 0;
  /*! @if jp @brief 制御権と接続を解放する @else @brief Release control authority and connection. @endif */
  virtual void close() noexcept = 0;
  /*! @if jp @brief サーボを切り替える @else @brief Switch the servo. @endif */
  virtual void servo(bool) = 0;
  /*! @if jp @brief 度単位の関節角を取得する @else @brief Read joint positions in degrees. @endif */
  virtual std::vector<double> joints() = 0;
  /*! @if jp @brief 度単位の関節位置へ移動する @else @brief Move to joint positions in degrees. @endif */
  virtual void move(const std::vector<double>&) = 0;
  /*! @if jp @brief 内部速度の割合を設定する @else @brief Set internal speed percentage. @endif */
  virtual void speed(unsigned long) = 0;
  /*! @if jp @brief 動作を停止する @else @brief Halt motion. @endif */
  virtual void halt() = 0;
};
/*! @if jp @brief Windows CAOバックエンドを生成する @else @brief Create a Windows CAO backend. @endif */
std::unique_ptr<Backend> makeCaoBackend();
class CobottaSession {
public:
  /*! @if jp @brief 同一機器のセッションを共有する @else @brief Share a session for the same device. @endif */
  static std::shared_ptr<CobottaSession> acquire(const coil::Properties&);
  /*! @if jp @brief 受付終了後に接続を解放する @else @brief Drain calls and close the connection. @endif */
  ~CobottaSession();
  /*! @if jp @brief サーボを切り替える @else @brief Switch the servo. @endif */
  void servo(bool on);
  /*! @if jp @brief ラジアン単位で関節角を取得する @else @brief Read joint positions in radians. @endif */
  std::vector<double> joints();
  /*! @if jp @brief ラジアン単位の関節位置へ移動する @else @brief Move to joint positions in radians. @endif */
  void move(const std::vector<double>& radians);
  /*! @if jp @brief 速度を設定する @else @brief Set speed percentage. @endif */
  void speed(unsigned long ratio);
  /*! @if jp @brief 動作を停止する @else @brief Halt motion. @endif */
  void halt();
private:
  struct Impl;
  std::unique_ptr<Impl> impl;
  /*! @if jp @brief 専用スレッド上で接続する @else @brief Connect on a dedicated thread. @endif */
  explicit CobottaSession(const Config&);
};
}
