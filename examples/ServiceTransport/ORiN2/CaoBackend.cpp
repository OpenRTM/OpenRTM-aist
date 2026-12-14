#include "CobottaSession.h"
#ifdef _WIN32
#include <atlbase.h>
#include <atlcomcli.h>
#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>
namespace OrinArm {
namespace {
/*! @if jp @brief HRESULTとCAOエラー詳細を保持する @else @brief Preserve HRESULT and CAO error details. @endif */
void check(HRESULT hr, const char* operation) {
 if(SUCCEEDED(hr)) return;
 std::ostringstream s;s<<operation<<" failed: HRESULT 0x"<<std::hex<<static_cast<unsigned long>(hr);
 CComPtr<IErrorInfo> info;
 if(GetErrorInfo(0,&info)==S_OK && info) {
  CComBSTR description;info->GetDescription(&description);
  if(description) {int n=WideCharToMultiByte(CP_UTF8,0,description,description.Length(),nullptr,0,nullptr,nullptr);
   std::string text(n,'\0');WideCharToMultiByte(CP_UTF8,0,description,description.Length(),&text[0],n,nullptr,nullptr);s<<": "<<text;}
 }
 throw std::runtime_error(s.str());
}
/*! @if jp @brief UTF-8文字列をBSTRへ変換する @else @brief Convert UTF-8 to BSTR. @endif */
CComBSTR wide(const std::string& s) {
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
 if(n<=0 && !s.empty()) throw std::invalid_argument("Invalid UTF-8");
 CComBSTR result(n);if(n) MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),result.m_str,n);return result;
}
/*! @if jp @brief CAOのAutomationメソッドを呼ぶ @else @brief Invoke a CAO Automation member. @endif */
CComVariant invoke(IDispatch* object, const wchar_t* member, std::vector<CComVariant> args={}, WORD flags=DISPATCH_METHOD) {
 LPOLESTR name=const_cast<LPOLESTR>(member);DISPID id;
 check(object->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id),"GetIDsOfNames");
 std::reverse(args.begin(),args.end());
 static_assert(sizeof(CComVariant)==sizeof(VARIANTARG),"Variant layout");
 DISPPARAMS params={reinterpret_cast<VARIANTARG*>(args.data()),nullptr,static_cast<UINT>(args.size()),0};
 CComVariant result;EXCEPINFO ex={};UINT bad=0;
 HRESULT hr=object->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,flags,&params,&result,&ex,&bad);
 if(FAILED(hr)) {
  std::string detail;
  if(ex.bstrDescription) {const auto w=std::wstring(ex.bstrDescription,SysStringLen(ex.bstrDescription));
   int n=WideCharToMultiByte(CP_UTF8,0,w.data(),static_cast<int>(w.size()),nullptr,0,nullptr,nullptr);detail.resize(n);
   if(n) WideCharToMultiByte(CP_UTF8,0,w.data(),static_cast<int>(w.size()),&detail[0],n,nullptr,nullptr);}
  HRESULT code=ex.scode?ex.scode:hr;
  SysFreeString(ex.bstrSource);SysFreeString(ex.bstrDescription);SysFreeString(ex.bstrHelpFile);
  if(!detail.empty()) {std::ostringstream s;s<<"CAO Invoke HRESULT 0x"<<std::hex<<static_cast<unsigned long>(code)<<": "<<detail;throw std::runtime_error(s.str());}
  check(code,"Invoke");
 }
 return result;
}
/*! @if jp @brief Automationのオブジェクト参照を取得する @else @brief Extract an Automation object reference. @endif */
CComPtr<IDispatch> object(const CComVariant& value) {
 CComPtr<IDispatch> result;
 if(value.vt==VT_DISPATCH && value.pdispVal) result=value.pdispVal;
 else throw std::runtime_error("CAO returned no IDispatch");return result;
}
/*! @if jp @brief 整数配列をCAO引数へ変換する @else @brief Build a CAO integer array argument. @endif */
CComVariant integers(std::initializer_list<LONG> values) {
 CComVariant v;v.vt=VT_ARRAY|VT_I4;v.parray=SafeArrayCreateVector(VT_I4,0,static_cast<ULONG>(values.size()));
 if(!v.parray) throw std::bad_alloc();LONG i=0;
 for(auto value:values){check(SafeArrayPutElement(v.parray,&i,&value),"SafeArrayPutElement");++i;}return v;
}
class CaoBackend : public Backend {
 bool initialized=false, authority=false, motor=false;
 std::string controllerName;
 CComPtr<IDispatch> engine,workspace,controller,robot;
public:
 /*! @if jp @brief 同じスレッド上でCAO接続を終了する @else @brief Close CAO on the owning thread. @endif */
 ~CaoBackend() override {close();}
 /*! @if jp @brief CAO EngineとRC8プロバイダへ接続する @else @brief Connect to CAO Engine and the RC8 provider. @endif */
 void open(const Config& c) override {
  check(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"CoInitializeEx");initialized=true;
  CLSID clsid;check(CLSIDFromProgID(L"CAO.CaoEngine",&clsid),"CLSIDFromProgID");
  check(CoCreateInstance(clsid,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&engine)),"CoCreateInstance(CAO)");
  auto spaces=object(invoke(engine,L"Workspaces",{},DISPATCH_PROPERTYGET));
  workspace=object(invoke(spaces,L"Item",{CComVariant(0L)},DISPATCH_METHOD));
  GUID id;check(CoCreateGuid(&id),"CoCreateGuid");wchar_t text[40];StringFromGUID2(id,text,40);
  std::wstring wname=L"OpenRTM_"+std::wstring(text);
  controllerName.clear();for(wchar_t ch:wname)controllerName.push_back(static_cast<char>(ch));
  controller=object(invoke(workspace,L"AddController",{CComVariant(wide(controllerName)),CComVariant(L"CaoProv.DENSO.RC8"),CComVariant(L""),CComVariant(wide("Server="+c.server))}));
  robot=object(invoke(controller,L"AddRobot",{CComVariant(wide(c.robot)),CComVariant(L"")}));
 }
 /*! @if jp @brief 接続を停止し制御権とCOM参照を解放する @else @brief Stop and release control authority and COM references. @endif */
 void close() noexcept override {
  if(robot && authority) {
   try {halt();} catch(...) {}
   if(motor) {try {invoke(robot,L"Execute",{CComVariant(L"Motor"),integers({0,0})});}catch(...) {}}
   try {invoke(robot,L"Execute",{CComVariant(L"GiveArm"),CComVariant()});}catch(...) {}
  }
  authority=false;motor=false;robot.Release();
  if(controller) {try {auto robots=object(invoke(controller,L"Robots",{},DISPATCH_PROPERTYGET));invoke(robots,L"Clear");}catch(...) {}}
  controller.Release();
  if(workspace && !controllerName.empty()) {try {auto controllers=object(invoke(workspace,L"Controllers",{},DISPATCH_PROPERTYGET));invoke(controllers,L"Remove",{CComVariant(wide(controllerName))});}catch(...) {}}
  workspace.Release();engine.Release();controllerName.clear();
  if(initialized){CoUninitialize();initialized=false;}
 }
 /*! @if jp @brief 必要時に制御権を取得しサーボを操作する @else @brief Acquire authority when needed and switch the servo. @endif */
 void servo(bool on) override {
  if(on && !authority) {invoke(robot,L"Execute",{CComVariant(L"TakeArm"),integers({0,1})});authority=true;}
  invoke(robot,L"Execute",{CComVariant(L"Motor"),integers({on?1:0,0})});motor=on;
 }
 /*! @if jp @brief CurJntの先頭6軸を度単位で取得する @else @brief Read six joint positions in degrees using CurJnt. @endif */
 std::vector<double> joints() override {
  auto v=invoke(robot,L"Execute",{CComVariant(L"CurJnt"),CComVariant()});
  if(v.vt!=(VT_ARRAY|VT_R8) || SafeArrayGetDim(v.parray)!=1) throw std::runtime_error("Unexpected CurJnt format");
  LONG low,high;check(SafeArrayGetLBound(v.parray,1,&low),"GetLBound");check(SafeArrayGetUBound(v.parray,1,&high),"GetUBound");
  if(high-low+1<6) throw std::runtime_error("CurJnt has fewer than six axes");
  std::vector<double> values(6);for(LONG i=0;i<6;++i){LONG index=low+i;check(SafeArrayGetElement(v.parray,&index,&values[i]),"GetElement");}return values;
 }
 /*! @if jp @brief 関節PTP指令を非同期に受け付ける @else @brief Submit an asynchronous joint PTP command. @endif */
 void move(const std::vector<double>& v) override {
  std::ostringstream pose;pose.imbue(std::locale::classic());pose<<std::setprecision(17)<<"@0 J(";
  for(std::size_t i=0;i<v.size();++i){if(i)pose<<",";pose<<v[i];}pose<<")";
  invoke(robot,L"Move",{CComVariant(1L),CComVariant(wide(pose.str())),CComVariant(L"Next")});
 }
 /*! @if jp @brief 関節の内部速度を設定する @else @brief Set internal joint speed. @endif */
 void speed(unsigned long ratio) override {invoke(robot,L"Speed",{CComVariant(-1L),CComVariant(static_cast<float>(ratio))});}
 /*! @if jp @brief CAOのHaltを実行する @else @brief Invoke CAO Halt. @endif */
 void halt() override {invoke(robot,L"Halt",{CComVariant(L"")});}
};
}
std::unique_ptr<Backend> makeCaoBackend() {return std::unique_ptr<Backend>(new CaoBackend);}
}
#else
namespace OrinArm {
std::unique_ptr<Backend> makeCaoBackend() {throw std::runtime_error("CAO backend requires Windows");}
}
#endif
