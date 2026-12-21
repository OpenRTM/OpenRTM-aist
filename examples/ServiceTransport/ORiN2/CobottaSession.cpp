/*!
 * @file CobottaSession.cpp
 * @if jp
 * @brief COBOTTAの共有接続と要求ワーカーの実装
 * @else
 * @brief Implementation of shared COBOTTA connections and request workers.
 * @endif
 */
#include "CobottaSession.h"
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <future>
#include <map>
#include <mutex>
#include <thread>
namespace OrinArm {
namespace {
constexpr double pi=3.14159265358979323846;
/*!
 * @if jp
 * @brief 関節数・有限値を確認してラジアンを度へ変換する
 * @else
 * @brief Validate the joint count and finite values, then convert radians to degrees.
 * @endif
 */
std::array<double,6> jointDegrees(const std::vector<double>& values) {
 if(values.size()!=6) throw std::invalid_argument("Expected six joints");
 std::array<double,6> result{};
 for(std::size_t i=0;i<6;++i) {
  result[i]=values[i]*180.0/pi;
  if(!std::isfinite(values[i]) || !std::isfinite(result[i])) throw std::invalid_argument("Invalid joint angle");
 }
 return result;
}
/*!
 * @if jp
 * @brief 実機を使用せずロボット状態と操作を模擬するバックエンド
 * @else
 * @brief Backend simulating robot state and operations without hardware.
 * @endif
 */
class MockBackend : public Backend {
  std::vector<double> position=std::vector<double>(6,0.0);
  std::array<double,10> transform{{0,0,0,0,1,0,0,0,1,0}};
  bool jointsKnown=true,cartesianKnown=true;
public:
  /*!
   * @if jp
   * @brief 模擬接続を開始する
   * @else
   * @brief Open a simulated connection.
   * @endif
   */
  void open(const Config&) override {}
  /*!
   * @if jp
   * @brief 模擬接続を終了する
   * @else
   * @brief Close the simulated connection.
   * @endif
   */
  void close() noexcept override {}
  /*!
   * @if jp
   * @brief 模擬サーボを操作する
   * @else
   * @brief Switch the simulated servo.
   * @endif
   */
  void servo(bool) override {}
  /*!
   * @if jp
   * @brief 模擬関節角を返す
   * @else
   * @brief Return simulated joint angles.
   * @endif
   */
  std::vector<double> joints() override { if(!jointsKnown) throw StateError("Mock has no inverse kinematics after Cartesian motion");return position; }
  /*!
   * @if jp
   * @brief 模擬関節角を更新する
   * @else
   * @brief Update simulated joint angles.
   * @endif
   */
  void move(const std::vector<double>& v) override { position=v;jointsKnown=true;cartesianKnown=false; }
  /*!
   * @if jp
   * @brief 模擬速度を設定する
   * @else
   * @brief Set simulated speed.
   * @endif
   */
  void speed(unsigned long) override {}
  /*!
   * @if jp
   * @brief 模擬動作を停止する
   * @else
   * @brief Halt simulated motion.
   * @endif
   */
  void halt() override {}
 /*!
  * @if jp
  * @brief 模擬手先位置を取得する（関節移動後は順運動学未対応）
  * @else
  * @brief Read simulated Cartesian feedback; forward kinematics after joint motion is unavailable.
  * @endif
  */
 CartesianPose cartesian() override {
  if(!cartesianKnown) throw StateError("Mock has no forward kinematics after joint motion");
  return fromRC8Transform(transform);
 }
 /*!
  * @if jp
  * @brief 模擬手先位置を更新する（補間軌道は模擬しない）
  * @else
  * @brief Update the simulated Cartesian endpoint without simulating an interpolated trajectory.
  * @endif
  */
 void moveCartesian(const CartesianPose& pose, bool) override {
  transform=toRC8Transform(pose);cartesianKnown=true;jointsKnown=false;
 }
 /*!
  * @if jp
  * @brief 模擬関節角へ相対角を加算する
  * @else
  * @brief Add relative angles to simulated joint positions.
  * @endif
  */
 void moveRelative(const std::array<double,6>& delta) override {
  if(!jointsKnown) throw StateError("Mock joint feedback is unavailable after Cartesian motion");
  auto next=position;
  for(std::size_t i=0;i<6;++i){next[i]+=delta[i];if(!std::isfinite(next[i]))throw std::invalid_argument("Relative joint overflow");}
  position=next;cartesianKnown=false;
 }
 /*!
  * @if jp
  * @brief 模擬直交速度を設定する
  * @else
  * @brief Set simulated Cartesian speed.
  * @endif
  */
 void speedCartesian(unsigned long) override {}

};
}
Config Config::parse(const coil::Properties& p) {
 Config c; c.backend=p.getProperty("service.orin.backend","cao");
 c.server=p.getProperty("service.orin.server"); c.project=p.getProperty("service.orin.project"); c.robot=p.getProperty("service.orin.robot","Arm");
 const auto motion=p.getProperty("service.orin.allow_motion","false");
 if(c.backend!="cao" && c.backend!="mock") throw std::invalid_argument("backend must be cao or mock");
 if(motion!="true" && motion!="false") throw std::invalid_argument("allow_motion must be true or false");
 c.allowMotion=motion=="true";
 if(c.robot.empty() || (c.backend=="cao" && c.server.empty() && c.project.empty()))
  throw std::invalid_argument("Specify server or VRC project, and robot");
 if(!c.server.empty() && !c.project.empty()) throw std::invalid_argument("Specify either server or VRC project, not both");
 if(!c.project.empty()) {
  if(c.project.find_first_of("{};\r\n")!=std::string::npos) throw std::invalid_argument("Invalid VRC project path");
  const auto ext=c.project.size()>=4?c.project.substr(c.project.size()-4):std::string();
  if(ext!=".wpj" && ext!=".WPJ") throw std::invalid_argument("VRC project must be a .wpj file");
  const bool absolute=c.project.size()>=3 && ((c.project[0]>='A'&&c.project[0]<='Z') || (c.project[0]>='a'&&c.project[0]<='z'))
    && c.project[1]==':' && (c.project[2]=='/' || c.project[2]=='\\');
  if(!absolute) throw std::invalid_argument("Specify an absolute local Windows VRC project path");
 }
 // Server is an address, not an arbitrary provider option string.
 if(c.server.find_first_of(";=,\r\n")!=std::string::npos) throw std::invalid_argument("Invalid server address");
 return c;
}
/*!
 * @if jp
 * @brief ロボット接続・ワーカー・要求状態を保持する内部実装
 * @else
 * @brief Internal implementation retaining robot connections, worker, and request state.
 * @endif
 */
struct CobottaSession::Impl {
 Config config;
 std::unique_ptr<Backend> backend;
 std::mutex mutex;
 std::condition_variable changed;
 std::deque<std::packaged_task<void()>> tasks;
 std::thread worker;
 bool stopping=false, servoOn=false;
 unsigned long speedRatio=0,cartesianSpeedRatio=0;
 std::vector<double> homePosition;
 /*!
  * @if jp
  * @brief 接続用ワーカーを作る
  * @else
  * @brief Start the connection worker.
  * @endif
  */
 explicit Impl(const Config& c):config(c) {
  worker=std::thread([this] {
   for(;;) {
    std::packaged_task<void()> task;
    { std::unique_lock<std::mutex> lock(mutex); changed.wait(lock,[this]{return stopping || !tasks.empty();});
      if(tasks.empty() && stopping) break;
      task=std::move(tasks.front());tasks.pop_front(); }
    task();
   }
  });
 }
 /*!
  * @if jp
  * @brief ワーカー終了を待つ
  * @else
  * @brief Join the worker.
  * @endif
  */
 ~Impl() { {std::lock_guard<std::mutex> g(mutex);stopping=true;} changed.notify_all(); if(worker.joinable()) worker.join(); }
 /*!
  * @if jp
  * @brief COM所有スレッドで操作し例外を呼出元へ返す
  * @else
  * @brief Execute on the COM owner thread and propagate exceptions.
  * @endif
  */
 void call(std::function<void()> fn) {
  std::packaged_task<void()> task(std::move(fn));auto done=task.get_future();
  {std::lock_guard<std::mutex> g(mutex);if(stopping) throw std::runtime_error("Session is closing");tasks.push_back(std::move(task));}
  changed.notify_one();done.get();
 }
};
CobottaSession::CobottaSession(const Config& c):impl(new Impl(c)) {
 impl->call([this,c] {
  if(c.backend=="mock") impl->backend.reset(new MockBackend);
  else impl->backend=makeCaoBackend();
  try { impl->backend->open(c); }
  catch(...) {impl->backend->close();impl->backend.reset();throw;}
 });
}
CobottaSession::~CobottaSession() {
 try {impl->call([this]{if(impl->backend){impl->backend->close();impl->backend.reset();}});} catch(...) {}
}
std::shared_ptr<CobottaSession> CobottaSession::acquire(const coil::Properties& p) {
 const auto c=Config::parse(p);
 static std::mutex mutex;
 static std::map<std::string,std::weak_ptr<CobottaSession>> sessions;
 const auto key=c.backend+"\n"+c.server+"\n"+c.robot+"\n"+c.project;
 std::lock_guard<std::mutex> g(mutex);
 auto current=sessions[key].lock();
 if(current) {
  if(current->impl->config.allowMotion!=c.allowMotion) throw std::invalid_argument("Conflicting allow_motion for shared session");
  return current;
 }
 auto created=std::shared_ptr<CobottaSession>(new CobottaSession(c));sessions[key]=created;return created;
}
void CobottaSession::servo(bool on) {
 impl->call([this,on] {
  if(on && !impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  impl->backend->servo(on);impl->servoOn=on;
 });
}
std::vector<double> CobottaSession::joints() {
 std::vector<double> result;
 impl->call([this,&result]{result=impl->backend->joints();});
 if(result.size()!=6) throw std::runtime_error("Expected six COBOTTA joints");
 for(auto& value:result){if(!std::isfinite(value)) throw std::runtime_error("Non-finite feedback");value*=pi/180.0;}
 return result;
}
void CobottaSession::move(const std::vector<double>& radians) {
 const auto values=jointDegrees(radians);
 impl->call([this,values] {
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(!impl->servoOn) throw NoServo();
  if(impl->speedRatio==0) throw std::invalid_argument("Set a nonzero joint speed before moving");
  impl->backend->move(std::vector<double>(values.begin(),values.end()));
 });
}
void CobottaSession::speed(unsigned long ratio) {
 if(ratio>100) throw std::invalid_argument("Speed ratio must be 0..100");
 impl->call([this,ratio]{
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(ratio) impl->backend->speed(ratio);
  impl->speedRatio=ratio;
 });
}
void CobottaSession::halt() {impl->call([this]{impl->backend->halt();});}
CartesianPose CobottaSession::cartesian() {
 CartesianPose value;
 impl->call([this,&value]{value=impl->backend->cartesian();});
 return value;
}
void CobottaSession::moveCartesian(const CartesianPose& pose, bool linear) {
 validatePose(pose);
 impl->call([this,pose,linear] {
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(!impl->servoOn) throw NoServo();
  if((linear?impl->cartesianSpeedRatio:impl->speedRatio)==0)
   throw std::invalid_argument(linear?"Set a nonzero Cartesian speed before linear motion":"Set a nonzero joint speed before PTP motion");
  impl->backend->moveCartesian(pose,linear);
 });
}
void CobottaSession::moveRelative(const std::vector<double>& radians) {
 const auto delta=jointDegrees(radians);
 impl->call([this,delta] {
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(!impl->servoOn) throw NoServo();
  if(impl->speedRatio==0) throw std::invalid_argument("Set a nonzero joint speed before moving");
  impl->backend->moveRelative(delta);
 });
}
void CobottaSession::speedCartesian(unsigned long ratio) {
 if(ratio>100) throw std::invalid_argument("Speed ratio must be 0..100");
 impl->call([this,ratio] {
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(ratio) impl->backend->speedCartesian(ratio);
  impl->cartesianSpeedRatio=ratio;
 });
}
void CobottaSession::setHome(const std::vector<double>& radians) {
 jointDegrees(radians);
 impl->call([this,radians]{impl->homePosition=radians;});
}
std::vector<double> CobottaSession::home() {
 std::vector<double> value;
 impl->call([this,&value] {
  if(impl->homePosition.empty()) throw StateError("Set home before reading or moving to it");
  value=impl->homePosition;
 });
 return value;
}
void CobottaSession::goHome() {
 impl->call([this] {
  if(impl->homePosition.empty()) throw StateError("Set home before moving to it");
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(!impl->servoOn) throw NoServo();
  if(impl->speedRatio==0) throw std::invalid_argument("Set a nonzero joint speed before moving");
  const auto value=jointDegrees(impl->homePosition);
  impl->backend->move(std::vector<double>(value.begin(),value.end()));
 });
}

}
