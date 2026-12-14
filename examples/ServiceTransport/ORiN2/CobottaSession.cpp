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
class MockBackend : public Backend {
  std::vector<double> position=std::vector<double>(6,0.0);
public:
  /*! @if jp @brief 模擬接続を開始する @else @brief Open a simulated connection. @endif */
  void open(const Config&) override {}
  /*! @if jp @brief 模擬接続を終了する @else @brief Close the simulated connection. @endif */
  void close() noexcept override {}
  /*! @if jp @brief 模擬サーボを操作する @else @brief Switch the simulated servo. @endif */
  void servo(bool) override {}
  /*! @if jp @brief 模擬関節角を返す @else @brief Return simulated joint angles. @endif */
  std::vector<double> joints() override { return position; }
  /*! @if jp @brief 模擬関節角を更新する @else @brief Update simulated joint angles. @endif */
  void move(const std::vector<double>& v) override { position=v; }
  /*! @if jp @brief 模擬速度を設定する @else @brief Set simulated speed. @endif */
  void speed(unsigned long) override {}
  /*! @if jp @brief 模擬動作を停止する @else @brief Halt simulated motion. @endif */
  void halt() override {}
};
}
Config Config::parse(const coil::Properties& p) {
 Config c; c.backend=p.getProperty("service.orin.backend","cao");
 c.server=p.getProperty("service.orin.server"); c.robot=p.getProperty("service.orin.robot","Arm");
 const auto motion=p.getProperty("service.orin.allow_motion","false");
 if(c.backend!="cao" && c.backend!="mock") throw std::invalid_argument("backend must be cao or mock");
 if(motion!="true" && motion!="false") throw std::invalid_argument("allow_motion must be true or false");
 c.allowMotion=motion=="true";
 if(c.robot.empty() || (c.backend=="cao" && c.server.empty())) throw std::invalid_argument("Specify server and robot");
 // Server is an address, not an arbitrary provider option string.
 if(c.server.find_first_of(";=,\r\n")!=std::string::npos) throw std::invalid_argument("Invalid server address");
 return c;
}
struct CobottaSession::Impl {
 Config config;
 std::unique_ptr<Backend> backend;
 std::mutex mutex;
 std::condition_variable changed;
 std::deque<std::packaged_task<void()>> tasks;
 std::thread worker;
 bool stopping=false, servoOn=false;
 unsigned long speedRatio=0;
 /*! @if jp @brief 接続用ワーカーを作る @else @brief Start the connection worker. @endif */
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
 /*! @if jp @brief ワーカー終了を待つ @else @brief Join the worker. @endif */
 ~Impl() { {std::lock_guard<std::mutex> g(mutex);stopping=true;} changed.notify_all(); if(worker.joinable()) worker.join(); }
 /*! @if jp @brief COM所有スレッドで操作し例外を呼出元へ返す @else @brief Execute on the COM owner thread and propagate exceptions. @endif */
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
 const auto key=c.backend+"\n"+c.server+"\n"+c.robot;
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
 if(radians.size()!=6) throw std::invalid_argument("Expected six joints");
 auto degrees=radians;
 for(auto& v:degrees){if(!std::isfinite(v) || !std::isfinite(v*180.0/pi)) throw std::invalid_argument("Invalid joint angle");v*=180.0/pi;}
 impl->call([this,degrees] {
  if(!impl->config.allowMotion) throw std::invalid_argument("allow_motion is false");
  if(!impl->servoOn) throw NoServo();
  if(impl->speedRatio==0) throw std::invalid_argument("Set a nonzero speed before moving");
  impl->backend->move(degrees);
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
}
