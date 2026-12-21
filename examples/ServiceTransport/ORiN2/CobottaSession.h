/*!
 * @file CobottaSession.h
 * @if jp
 * @brief COBOTTAの接続・操作・バックエンド契約
 * @else
 * @brief COBOTTA connection, operation, and backend contracts.
 * @endif
 */
#pragma once
#include "OrinPose.h"
#include <coil/Properties.h>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace OrinArm {
/*!
 * @if jp
 * @brief ロボット接続先と動作許可の設定を保持する
 * @else
 * @brief Retain robot connection and motion-permission settings.
 * @endif
 */
struct Config {
  std::string backend, server, robot, project;
  bool allowMotion{false};
  /*!
   * @if jp
   * @brief 接続設定を検証する
   * @else
   * @brief Validate connection settings.
   * @endif
   */
  static Config parse(const coil::Properties& properties);
};
/*!
 * @if jp
 * @brief 現在の接続状態では実行できない操作を表す例外
 * @else
 * @brief Exception indicating an operation unavailable in the current connection state.
 * @endif
 */
class StateError : public std::runtime_error {
public:
  /*!
   * @if jp
   * @brief 現在の状態では操作できないことを通知する
   * @else
   * @brief Report an operation unavailable in the current state.
   * @endif
   */
  explicit StateError(const std::string& message) : std::runtime_error(message) {}
};
/*!
 * @if jp
 * @brief サーボ未投入状態を表す例外
 * @else
 * @brief Exception indicating that the servo has not been enabled.
 * @endif
 */
class NoServo : public std::runtime_error { public:
  /*!
   * @if jp
   * @brief サーボ未投入を通知する
   * @else
   * @brief Report that the servo is off.
   * @endif
   */
  NoServo() : std::runtime_error("Servo is not enabled by this session") {} };
/*!
 * @if jp
 * @brief ロボット通信バックエンドの操作契約
 * @else
 * @brief Operation contract for robot communication backends.
 * @endif
 */
class Backend {
public:
  /*!
   * @if jp
   * @brief バックエンドを破棄する
   * @else
   * @brief Destroy the backend.
   * @endif
   */
  virtual ~Backend() = default;
  /*!
   * @if jp
   * @brief 接続する
   * @else
   * @brief Open the connection.
   * @endif
   */
  virtual void open(const Config&) = 0;
  /*!
   * @if jp
   * @brief 制御権と接続を解放する
   * @else
   * @brief Release control authority and connection.
   * @endif
   */
  virtual void close() noexcept = 0;
  /*!
   * @if jp
   * @brief サーボを切り替える
   * @else
   * @brief Switch the servo.
   * @endif
   */
  virtual void servo(bool) = 0;
  /*!
   * @if jp
   * @brief 度単位の関節角を取得する
   * @else
   * @brief Read joint positions in degrees.
   * @endif
   */
  virtual std::vector<double> joints() = 0;
  /*!
   * @if jp
   * @brief 度単位の関節位置へ移動する
   * @else
   * @brief Move to joint positions in degrees.
   * @endif
   */
  virtual void move(const std::vector<double>&) = 0;
  /*!
   * @if jp
   * @brief 内部速度の割合を設定する
   * @else
   * @brief Set internal speed percentage.
   * @endif
   */
  virtual void speed(unsigned long) = 0;
  /*!
   * @if jp
   * @brief 動作を停止する
   * @else
   * @brief Halt motion.
   * @endif
   */
  virtual void halt() = 0;
  /*!
   * @if jp
   * @brief 手先位置をSI表現で取得する
   * @else
   * @brief Read Cartesian feedback as an SI pose.
   * @endif
   */
  virtual CartesianPose cartesian() = 0;
  /*!
   * @if jp
   * @brief 手先の絶対姿勢へPTPまたは直線移動する
   * @else
   * @brief Move to an absolute Cartesian pose by PTP or linear interpolation.
   * @endif
   */
  virtual void moveCartesian(const CartesianPose&, bool linear) = 0;
  /*!
   * @if jp
   * @brief 度単位の関節相対移動を実行する
   * @else
   * @brief Execute a relative joint move in degrees.
   * @endif
   */
  virtual void moveRelative(const std::array<double,6>&) = 0;
  /*!
   * @if jp
   * @brief 直交移動の内部速度割合を設定する
   * @else
   * @brief Set the internal Cartesian speed percentage.
   * @endif
   */
  virtual void speedCartesian(unsigned long) = 0;

};
/*!
 * @if jp
 * @brief Windows CAOバックエンドを生成する
 * @else
 * @brief Create a Windows CAO backend.
 * @endif
 */
std::unique_ptr<Backend> makeCaoBackend();
/*!
 * @if jp
 * @brief COBOTTAの接続と要求の実行ライフサイクルを共有管理する
 * @else
 * @brief Share ownership of COBOTTA connections and request execution lifecycle.
 * @endif
 */
class CobottaSession {
public:
  /*!
   * @if jp
   * @brief 同一機器のセッションを共有する
   * @else
   * @brief Share a session for the same device.
   * @endif
   */
  static std::shared_ptr<CobottaSession> acquire(const coil::Properties&);
  /*!
   * @if jp
   * @brief 受付終了後に接続を解放する
   * @else
   * @brief Drain calls and close the connection.
   * @endif
   */
  ~CobottaSession();
  /*!
   * @if jp
   * @brief サーボを切り替える
   * @else
   * @brief Switch the servo.
   * @endif
   */
  void servo(bool on);
  /*!
   * @if jp
   * @brief ラジアン単位で関節角を取得する
   * @else
   * @brief Read joint positions in radians.
   * @endif
   */
  std::vector<double> joints();
  /*!
   * @if jp
   * @brief ラジアン単位の関節位置へ移動する
   * @else
   * @brief Move to joint positions in radians.
   * @endif
   */
  void move(const std::vector<double>& radians);
  /*!
   * @if jp
   * @brief 速度を設定する
   * @else
   * @brief Set speed percentage.
   * @endif
   */
  void speed(unsigned long ratio);
  /*!
   * @if jp
   * @brief 動作を停止する
   * @else
   * @brief Halt motion.
   * @endif
   */
  void halt();
  /*!
   * @if jp
   * @brief 手先位置をメートルと回転行列で取得する
   * @else
   * @brief Read Cartesian feedback in meters and a rotation matrix.
   * @endif
   */
  CartesianPose cartesian();
  /*!
   * @if jp
   * @brief 手先絶対位置へ移動する（linearがtrueなら直線補間）
   * @else
   * @brief Move to an absolute Cartesian pose; linear selects linear interpolation.
   * @endif
   */
  void moveCartesian(const CartesianPose&, bool linear);
  /*!
   * @if jp
   * @brief ラジアン単位の関節相対移動を実行する
   * @else
   * @brief Execute a relative joint move in radians.
   * @endif
   */
  void moveRelative(const std::vector<double>& radians);
  /*!
   * @if jp
   * @brief 直交移動速度の割合を設定する
   * @else
   * @brief Set the Cartesian speed percentage.
   * @endif
   */
  void speedCartesian(unsigned long ratio);
  /*!
   * @if jp
   * @brief セッション内のホーム位置をラジアン単位で設定する
   * @else
   * @brief Set the session-local home joint position in radians.
   * @endif
   */
  void setHome(const std::vector<double>& radians);
  /*!
   * @if jp
   * @brief 設定済みホーム位置をラジアン単位で取得する
   * @else
   * @brief Read the configured home joint position in radians.
   * @endif
   */
  std::vector<double> home();
  /*!
   * @if jp
   * @brief 設定済みのホーム位置へ関節PTP移動する
   * @else
   * @brief Execute a joint PTP move to the configured home position.
   * @endif
   */
  void goHome();

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
  /*!
   * @if jp
   * @brief 専用スレッド上で接続する
   * @else
   * @brief Connect on a dedicated thread.
   * @endif
   */
  explicit CobottaSession(const Config&);
};
}
