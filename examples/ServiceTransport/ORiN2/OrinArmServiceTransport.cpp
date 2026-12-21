/*!
 * @file OrinArmServiceTransport.cpp
 * @if jp
 * @brief ORiN2へ接続するロボットアームサービスアダプター
 * @else
 * @brief Robot arm service adapters connecting to ORiN2.
 * @endif
 */
#include "CobottaSession.h"
#include <rtm/ServiceTransportSupport.h>
#include <rtm/Manager.h>
#include "ManipulatorCommonInterface_Common.hh"
#include "ManipulatorCommonInterface_Middle.hh"
#include <mutex>
#include <iostream>
namespace {
/*!
 * @if jp
 * @brief 共通インターフェースの結果を返す
 * @else
 * @brief Return a common-interface result.
 * @endif
 */
JARA_ARM::RETURN_ID* result(CORBA::Long code, const char* message) {
 auto r=std::make_unique<JARA_ARM::RETURN_ID>();r->id=code;r->comment=message;return r.release();
}
/*!
 * @if jp
 * @brief IDLの手先姿勢をSI表現へ変換する
 * @else
 * @brief Convert an IDL Cartesian pose to the SI representation.
 * @endif
 */
OrinArm::CartesianPose poseFromIDL(const JARA_ARM::CarPosWithElbow& value) {
 OrinArm::CartesianPose pose;
 for(int i=0;i<3;++i)for(int j=0;j<4;++j)pose.matrix[i][j]=value.carPos[i][j];
 pose.figure=value.structFlag;
 // COBOTTA has six axes; the redundant elbow-angle field is not used.
 return pose;
}
/*!
 * @if jp
 * @brief 関節列を標準コンテナーへ変換する
 * @else
 * @brief Convert an IDL joint sequence to a standard container.
 * @endif
 */
std::vector<double> jointValues(const JARA_ARM::JointPos& value) {
 std::vector<double> result;result.reserve(value.length());
 for(CORBA::ULong i=0;i<value.length();++i)result.push_back(value[i]);return result;
}
/*!
 * @if jp
 * @brief ロボットの共有セッションとCORBA呼び出しの排他を管理する
 * @else
 * @brief Manage the shared robot session and serialize CORBA calls.
 * @endif
 */
class ServantState {
protected:
 std::mutex mutex;
 std::shared_ptr<OrinArm::CobottaSession> session;
public:
/*!
 * @if jp
 * @brief CommonとMiddleで接続を共有する
 * @else
 * @brief Share a connection between Common and Middle.
 * @endif
 */
explicit ServantState(std::shared_ptr<OrinArm::CobottaSession> s):session(std::move(s)) {}
/*!
 * @if jp
 * @brief 処理中要求を待ち共有接続を解放する
 * @else
 * @brief Drain the active request and release the shared connection.
 * @endif
 */
void detach() noexcept {std::lock_guard<std::mutex> lock(mutex);session.reset();}
/*!
 * @if jp
 * @brief 例外を共通インターフェースのエラーへ変換する
 * @else
 * @brief Translate exceptions to common-interface errors.
 * @endif
 */
template<class F> JARA_ARM::RETURN_ID* perform(F fn) {
 std::lock_guard<std::mutex> lock(mutex);
 if(!session) return result(JARA_ARM::STATUS_ERR,"Connector has been disconnected");
 try {fn();return result(JARA_ARM::OK,"");}
 catch(const OrinArm::StateError& e){return result(JARA_ARM::STATUS_ERR,e.what());}
 catch(const OrinArm::NoServo& e){return result(JARA_ARM::NOT_SV_ON_ERR,e.what());}
 catch(const std::invalid_argument& e){return result(JARA_ARM::VALUE_ERR,e.what());}
 catch(const std::exception& e){return result(JARA_ARM::NG,e.what());}
}
};
/*!
 * @if jp
 * @brief ロボットアーム共通インターフェースの基本操作を実装する
 * @else
 * @brief Implement basic operations of the common robot arm interface.
 * @endif
 */
class CommonServant : public POA_JARA_ARM::ManipulatorCommonInterface_Common, public ServantState {
public:
/*!
 * @if jp
 * @brief 共有セッションを保持する
 * @else
 * @brief Retain the shared session.
 * @endif
 */
explicit CommonServant(std::shared_ptr<OrinArm::CobottaSession> s):ServantState(std::move(s)) {}
/*!
 * @if jp
 * @brief clearAlarmsを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle clearAlarms; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* clearAlarms() override {
 return result(JARA_ARM::NOT_IMPLEMENTED,"clearAlarms is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getActiveAlarmを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getActiveAlarm; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getActiveAlarm(::JARA_ARM::AlarmSeq_out alarms) override {
 alarms=new ::JARA_ARM::AlarmSeq();
 return result(JARA_ARM::NOT_IMPLEMENTED,"getActiveAlarm is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getFeedbackPosJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getFeedbackPosJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getFeedbackPosJoint(::JARA_ARM::JointPos_out pos) override {
pos=new JARA_ARM::JointPos();
 return perform([&]{auto v=session->joints();pos->length(static_cast<CORBA::ULong>(v.size()));for(CORBA::ULong i=0;i<pos->length();++i)(*pos)[i]=v[i];});
}
/*!
 * @if jp
 * @brief getManipInfoを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getManipInfo; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getManipInfo(::JARA_ARM::ManipInfo_out mInfo) override {
 mInfo=new ::JARA_ARM::ManipInfo();
 return result(JARA_ARM::NOT_IMPLEMENTED,"getManipInfo is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getSoftLimitJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getSoftLimitJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getSoftLimitJoint(::JARA_ARM::LimitSeq_out softLimit) override {
 softLimit=new ::JARA_ARM::LimitSeq();
 return result(JARA_ARM::NOT_IMPLEMENTED,"getSoftLimitJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getStateを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getState; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getState(::JARA_ARM::ULONG& state) override {
 state={};
 return result(JARA_ARM::NOT_IMPLEMENTED,"getState is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief servoOFFを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle servoOFF; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* servoOFF() override {
return perform([&]{session->servo(false);});
}
/*!
 * @if jp
 * @brief servoONを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle servoON; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* servoON() override {
return perform([&]{session->servo(true);});
}
/*!
 * @if jp
 * @brief setSoftLimitJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setSoftLimitJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setSoftLimitJoint(const ::JARA_ARM::LimitSeq& softLimit) override {
 (void)softLimit;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setSoftLimitJoint is not implemented by this prototype");
}
};
/*!
 * @if jp
 * @brief ロボットアーム共通インターフェースの動作操作を実装する
 * @else
 * @brief Implement motion operations of the common robot arm interface.
 * @endif
 */
class MiddleServant : public POA_JARA_ARM::ManipulatorCommonInterface_Middle, public ServantState {
public:
/*!
 * @if jp
 * @brief 共有セッションを保持する
 * @else
 * @brief Retain the shared session.
 * @endif
 */
explicit MiddleServant(std::shared_ptr<OrinArm::CobottaSession> s):ServantState(std::move(s)) {}
/*!
 * @if jp
 * @brief closeGripperを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle closeGripper; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* closeGripper() override {
 return result(JARA_ARM::NOT_IMPLEMENTED,"closeGripper is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getBaseOffsetを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getBaseOffset; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getBaseOffset(::JARA_ARM::HgMatrix offset) override {
 for(int i=0;i<3;++i)for(int j=0;j<4;++j)offset[i][j]=0.0;
 return result(JARA_ARM::NOT_IMPLEMENTED,"getBaseOffset is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief Work0・Tool0の手先姿勢を同次変換行列で返す
 * @else
 * @brief Return the Work0/Tool0 Cartesian pose as a homogeneous transform.
 * @endif
 */
JARA_ARM::RETURN_ID* getFeedbackPosCartesian(::JARA_ARM::CarPosWithElbow& pos) override {
 pos={};
 return perform([&]{
  const auto value=session->cartesian();
  for(int i=0;i<3;++i)for(int j=0;j<4;++j)pos.carPos[i][j]=value.matrix[i][j];
  pos.structFlag=value.figure;pos.elbow=0.0;
 });
}
/*!
 * @if jp
 * @brief getMaxSpeedCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getMaxSpeedCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getMaxSpeedCartesian(::JARA_ARM::CartesianSpeed& speed) override {
 speed={};
 return result(JARA_ARM::NOT_IMPLEMENTED,"getMaxSpeedCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getMaxSpeedJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getMaxSpeedJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getMaxSpeedJoint(::JARA_ARM::DoubleSeq_out speed) override {
 speed=new ::JARA_ARM::DoubleSeq();
 return result(JARA_ARM::NOT_IMPLEMENTED,"getMaxSpeedJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getMinAccelTimeCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getMinAccelTimeCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getMinAccelTimeCartesian(::CORBA::Double& aclTime) override {
 aclTime={};
 return result(JARA_ARM::NOT_IMPLEMENTED,"getMinAccelTimeCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getMinAccelTimeJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getMinAccelTimeJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getMinAccelTimeJoint(::CORBA::Double& aclTime) override {
 aclTime={};
 return result(JARA_ARM::NOT_IMPLEMENTED,"getMinAccelTimeJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief getSoftLimitCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle getSoftLimitCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* getSoftLimitCartesian(::JARA_ARM::LimitValue& xLimit, ::JARA_ARM::LimitValue& yLimit, ::JARA_ARM::LimitValue& zLimit) override {
 xLimit={};
 yLimit={};
 zLimit={};
 return result(JARA_ARM::NOT_IMPLEMENTED,"getSoftLimitCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief moveGripperを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle moveGripper; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* moveGripper(::JARA_ARM::ULONG angleRatio) override {
 (void)angleRatio;
 return result(JARA_ARM::NOT_IMPLEMENTED,"moveGripper is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief 絶対手先位置・姿勢への直線移動指令を送る
 * @else
 * @brief Submit a linear move to an absolute Cartesian pose.
 * @endif
 */
JARA_ARM::RETURN_ID* moveLinearCartesianAbs(const ::JARA_ARM::CarPosWithElbow& carPoint) override {
 return perform([&]{session->moveCartesian(poseFromIDL(carPoint),true);});
}
/*!
 * @if jp
 * @brief moveLinearCartesianRelを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle moveLinearCartesianRel; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* moveLinearCartesianRel(const ::JARA_ARM::CarPosWithElbow& carPoint) override {
 (void)carPoint;
 return result(JARA_ARM::NOT_IMPLEMENTED,"moveLinearCartesianRel is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief 絶対手先位置・姿勢へのPTP移動指令を送る
 * @else
 * @brief Submit a PTP move to an absolute Cartesian pose.
 * @endif
 */
JARA_ARM::RETURN_ID* movePTPCartesianAbs(const ::JARA_ARM::CarPosWithElbow& carPoint) override {
 return perform([&]{session->moveCartesian(poseFromIDL(carPoint),false);});
}
/*!
 * @if jp
 * @brief movePTPCartesianRelを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle movePTPCartesianRel; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* movePTPCartesianRel(const ::JARA_ARM::CarPosWithElbow& carPoint) override {
 (void)carPoint;
 return result(JARA_ARM::NOT_IMPLEMENTED,"movePTPCartesianRel is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief movePTPJointAbsを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle movePTPJointAbs; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* movePTPJointAbs(const ::JARA_ARM::JointPos& jointPoints) override {
return perform([&]{std::vector<double> v;for(CORBA::ULong i=0;i<jointPoints.length();++i)v.push_back(jointPoints[i]);session->move(v);});
}
/*!
 * @if jp
 * @brief 関節相対角を指定して移動指令を送る
 * @else
 * @brief Submit a relative joint motion command.
 * @endif
 */
JARA_ARM::RETURN_ID* movePTPJointRel(const ::JARA_ARM::JointPos& jointPoints) override {
 return perform([&]{session->moveRelative(jointValues(jointPoints));});
}
/*!
 * @if jp
 * @brief openGripperを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle openGripper; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* openGripper() override {
 return result(JARA_ARM::NOT_IMPLEMENTED,"openGripper is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief pauseを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle pause; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* pause() override {
 return result(JARA_ARM::NOT_IMPLEMENTED,"pause is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief resumeを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle resume; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* resume() override {
 return result(JARA_ARM::NOT_IMPLEMENTED,"resume is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief stopを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle stop; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* stop() override {
return perform([&]{session->halt();});
}
/*!
 * @if jp
 * @brief setAccelTimeCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setAccelTimeCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setAccelTimeCartesian(::CORBA::Double aclTime) override {
 (void)aclTime;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setAccelTimeCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setAccelTimeJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setAccelTimeJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setAccelTimeJoint(::CORBA::Double aclTime) override {
 (void)aclTime;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setAccelTimeJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setBaseOffsetを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setBaseOffset; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setBaseOffset(const ::JARA_ARM::HgMatrix offset) override {
 (void)offset;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setBaseOffset is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setControlPointOffsetを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setControlPointOffset; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setControlPointOffset(const ::JARA_ARM::HgMatrix offset) override {
 (void)offset;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setControlPointOffset is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setMaxSpeedCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setMaxSpeedCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setMaxSpeedCartesian(const ::JARA_ARM::CartesianSpeed& speed) override {
 (void)speed;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setMaxSpeedCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setMaxSpeedJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setMaxSpeedJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setMaxSpeedJoint(const ::JARA_ARM::DoubleSeq& speed) override {
 (void)speed;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setMaxSpeedJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setMinAccelTimeCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setMinAccelTimeCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setMinAccelTimeCartesian(::CORBA::Double aclTime) override {
 (void)aclTime;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setMinAccelTimeCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setMinAccelTimeJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setMinAccelTimeJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setMinAccelTimeJoint(::CORBA::Double aclTime) override {
 (void)aclTime;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setMinAccelTimeJoint is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief setSoftLimitCartesianを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setSoftLimitCartesian; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setSoftLimitCartesian(const ::JARA_ARM::LimitValue& xLimit, const ::JARA_ARM::LimitValue& yLimit, const ::JARA_ARM::LimitValue& zLimit) override {
 (void)xLimit;
 (void)yLimit;
 (void)zLimit;
 return result(JARA_ARM::NOT_IMPLEMENTED,"setSoftLimitCartesian is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief 直線移動に使う速度割合を設定する
 * @else
 * @brief Set the speed percentage used for linear motion.
 * @endif
 */
JARA_ARM::RETURN_ID* setSpeedCartesian(::JARA_ARM::ULONG spdRatio) override {
 return perform([&]{session->speedCartesian(spdRatio);});
}
/*!
 * @if jp
 * @brief setSpeedJointを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle setSpeedJoint; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* setSpeedJoint(::JARA_ARM::ULONG spdRatio) override {
return perform([&]{session->speed(spdRatio);});
}
/*!
 * @if jp
 * @brief moveCircularCartesianAbsを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle moveCircularCartesianAbs; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* moveCircularCartesianAbs(const ::JARA_ARM::CarPosWithElbow& carPointR, const ::JARA_ARM::CarPosWithElbow& carPointT) override {
 (void)carPointR;
 (void)carPointT;
 return result(JARA_ARM::NOT_IMPLEMENTED,"moveCircularCartesianAbs is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief moveCircularCartesianRelを処理する（未対応操作はNOT_IMPLEMENTED）
 * @else
 * @brief Handle moveCircularCartesianRel; unsupported operations return NOT_IMPLEMENTED.
 * @endif
 */
JARA_ARM::RETURN_ID* moveCircularCartesianRel(const ::JARA_ARM::CarPosWithElbow& carPointR, const ::JARA_ARM::CarPosWithElbow& carPointT) override {
 (void)carPointR;
 (void)carPointT;
 return result(JARA_ARM::NOT_IMPLEMENTED,"moveCircularCartesianRel is not implemented by this prototype");
}
/*!
 * @if jp
 * @brief セッション内のホーム関節角を保存する
 * @else
 * @brief Store the home joint position in the session.
 * @endif
 */
JARA_ARM::RETURN_ID* setHome(const ::JARA_ARM::JointPos& jointPoint) override {
 return perform([&]{session->setHome(jointValues(jointPoint));});
}
/*!
 * @if jp
 * @brief 設定済みのホーム関節角を返す
 * @else
 * @brief Return the configured home joint position.
 * @endif
 */
JARA_ARM::RETURN_ID* getHome(::JARA_ARM::JointPos_out jointPoint) override {
 jointPoint=new JARA_ARM::JointPos();
 return perform([&]{auto value=session->home();jointPoint->length(static_cast<CORBA::ULong>(value.size()));for(CORBA::ULong i=0;i<jointPoint->length();++i)(*jointPoint)[i]=value[i];});
}
/*!
 * @if jp
 * @brief 設定済みのホーム関節角へのPTP指令を送る
 * @else
 * @brief Submit a PTP move to the configured home joint position.
 * @endif
 */
JARA_ARM::RETURN_ID* goHome() override {
 return perform([&]{session->goHome();});
}
};
template<class Servant> class Provider : public RTC::ServiceProviderBase<Servant> {
public:
/*!
 * @if jp
 * @brief 残存するサービスを解放する
 * @else
 * @brief Release remaining service resources.
 * @endif
 */
~Provider() override {shutdown();}
/*!
 * @if jp
 * @brief コネクタ接続時にCAO接続とServantを作る
 * @else
 * @brief Create a CAO session and servant when connecting.
 * @endif
 */
bool init(const coil::Properties& p) override {
 try {
  auto session=OrinArm::CobottaSession::acquire(p);
  this->activateServant(new Servant(std::move(session)));return true;
 } catch(const std::exception& e) {std::cerr<<"ORiN2: "<<e.what()<<std::endl;shutdown();return false;}
}
/*!
 * @if jp
 * @brief 切断時に受付を止め共有セッションを解放する
 * @else
 * @brief Stop accepting calls and release the shared session on disconnect.
 * @endif
 */
void shutdown() noexcept override {
 this->deactivateServant();
 if(this->getServant())this->getServant()->detach();
 RTC::ServiceProviderBase<Servant>::shutdown();
}
};
}
#ifdef _WIN32
#define ORIN_EXPORT __declspec(dllexport)
#else
#define ORIN_EXPORT
#endif
/*!
 * @if jp
 * @brief ORiN2向けCommonとMiddleの生成Providerを登録する
 * @else
 * @brief Register generated Common and Middle providers for ORiN2.
 * @endif
 */
extern "C" ORIN_EXPORT void OrinArmServiceTransportInit(RTC::Manager*) {
 RTC::ServiceProviderFactory::instance().addFactory("orin2:JARA_ARM::ManipulatorCommonInterface_Common",
 coil::Creator<RTC::ServiceProvider,Provider<CommonServant>>,
 coil::Destructor<RTC::ServiceProvider,Provider<CommonServant>>);
 RTC::ServiceProviderFactory::instance().addFactory("orin2:JARA_ARM::ManipulatorCommonInterface_Middle",
 coil::Creator<RTC::ServiceProvider,Provider<MiddleServant>>,
 coil::Destructor<RTC::ServiceProvider,Provider<MiddleServant>>);
}
