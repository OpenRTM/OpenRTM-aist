/*!
 * @file OrinPose.cpp
 * @if jp
 * @brief 姿勢検証とRC8位置・関節指令への変換
 * @else
 * @brief Pose validation and conversion to RC8 Cartesian and joint commands.
 * @endif
 */
#include "OrinPose.h"
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
namespace OrinArm {
void validatePose(const CartesianPose& p) {
  for(const auto& row:p.matrix) for(double value:row)
    if(!std::isfinite(value)) throw std::invalid_argument("Pose contains a non-finite value");
  for(int i=0;i<3;++i) {
    if(!std::isfinite(p.matrix[i][3]*1000.0)) throw std::invalid_argument("Position overflows millimeters");
    for(int j=0;j<3;++j) {
      double dot=0;for(int k=0;k<3;++k) dot+=p.matrix[k][i]*p.matrix[k][j];
      if(!std::isfinite(dot) || std::abs(dot-(i==j?1.0:0.0))>1e-6)
        throw std::invalid_argument("Rotation matrix must be orthonormal");
    }
  }
  const auto& r=p.matrix;
  double determinant=r[0][0]*(r[1][1]*r[2][2]-r[1][2]*r[2][1])
    -r[0][1]*(r[1][0]*r[2][2]-r[1][2]*r[2][0])+r[0][2]*(r[1][0]*r[2][1]-r[1][1]*r[2][0]);
  if(std::abs(determinant-1.0)>1e-6) throw std::invalid_argument("Rotation must be right-handed");
  if(p.figure>0x7fffffffU && p.figure!=0xffffffffU)
    throw std::invalid_argument("structFlag must be an RC8 signed Fig, or 0xffffffff for -1");
}
std::array<double,10> toRC8Transform(const CartesianPose& p) {
  validatePose(p);std::array<double,10> v{};
  for(int i=0;i<3;++i) {v[i]=p.matrix[i][3]*1000.0;v[3+i]=p.matrix[i][1];v[6+i]=p.matrix[i][2];}
  v[9]=p.figure==0xffffffffU?-1.0:static_cast<double>(p.figure);return v;
}
CartesianPose fromRC8Transform(const std::array<double,10>& v) {
  for(double value:v) if(!std::isfinite(value)) throw std::invalid_argument("Non-finite RC8 transform");
  if(v[9]<-1 || v[9]>2147483647.0 || std::floor(v[9])!=v[9]) throw std::invalid_argument("Invalid RC8 Fig");
  CartesianPose p;p.figure=v[9]==-1?0xffffffffU:static_cast<std::uint32_t>(v[9]);
  for(int i=0;i<3;++i) {p.matrix[i][3]=v[i]/1000.0;p.matrix[i][1]=v[3+i];p.matrix[i][2]=v[6+i];}
  // N = O x A; matrix columns are N, O, A.
  p.matrix[0][0]=v[4]*v[8]-v[5]*v[7];
  p.matrix[1][0]=v[5]*v[6]-v[3]*v[8];
  p.matrix[2][0]=v[3]*v[7]-v[4]*v[6];
  validatePose(p);return p;
}
std::string cartesianCommand(const CartesianPose& p) {
  const auto values=toRC8Transform(p);
  std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"@0 T(";
  for(std::size_t i=0;i<values.size();++i){if(i)s<<",";s<<values[i];}s<<")";return s.str();
}
std::string relativeJointCommand(const std::array<double,6>& v) {
  std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"@0 ";
  for(std::size_t i=0;i<v.size();++i){if(!std::isfinite(v[i]))throw std::invalid_argument("Non-finite joint delta");if(i)s<<",";s<<"("<<i+1<<","<<v[i]<<")";}return s.str();
}
}
