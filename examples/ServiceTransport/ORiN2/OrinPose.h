/*!
 * @file OrinPose.h
 * @if jp
 * @brief 共通ロボット姿勢とRC8指令の変換インターフェース
 * @else
 * @brief Conversion interfaces between common robot poses and RC8 commands.
 * @endif
 */
#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace OrinArm {
/*!
 * @if jp
 * @brief 位置をm、姿勢を回転行列、構造フラグをRC8 Figで表す
 * @else
 * @brief Represent position in meters, orientation as a rotation matrix and structure as RC8 Fig.
 * @endif
 */
struct CartesianPose {
  std::array<std::array<double,4>,3> matrix{{{{1,0,0,0}},{{0,1,0,0}},{{0,0,1,0}}}};
  std::uint32_t figure{0};
};
/*!
 * @if jp
 * @brief 位置[m]と右手系回転行列・RC8 Figを検証する
 * @else
 * @brief Validate position in meters, a right-handed rotation matrix and RC8 Fig.
 * @endif
 */
void validatePose(const CartesianPose& pose);
/*!
 * @if jp
 * @brief SI表現をRC8のT型配列（位置mm、O軸、A軸、Fig）へ変換する
 * @else
 * @brief Convert SI pose to an RC8 T array: millimeters, O axis, A axis and Fig.
 * @endif
 */
std::array<double,10> toRC8Transform(const CartesianPose& pose);
/*!
 * @if jp
 * @brief RC8のT型配列からSI表現と回転行列を復元する
 * @else
 * @brief Restore an SI pose and rotation matrix from an RC8 T array.
 * @endif
 */
CartesianPose fromRC8Transform(const std::array<double,10>& value);
/*!
 * @if jp
 * @brief RC8への絶対姿勢指定を文字列で作る
 * @else
 * @brief Build an absolute RC8 transform pose string.
 * @endif
 */
std::string cartesianCommand(const CartesianPose& pose);
/*!
 * @if jp
 * @brief 度単位の関節相対指令をDriveEx用文字列へ変換する
 * @else
 * @brief Build a DriveEx relative joint command from angles in degrees.
 * @endif
 */
std::string relativeJointCommand(const std::array<double,6>& degrees);
}
