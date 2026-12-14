#include <windows.h>
#include <atlbase.h>
#include <iostream>
/*! @if jp @brief 実機へ接続せずCAO EngineとWorkspacesを確認する
 * @else @brief Check CAO Engine and Workspaces without connecting to hardware. @endif */
int main() {
 HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(hr))return 1;
 {CLSID clsid;hr=CLSIDFromProgID(L"CAO.CaoEngine",&clsid);
 CComPtr<IDispatch> engine;
 if(SUCCEEDED(hr))hr=CoCreateInstance(clsid,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&engine));
 if(SUCCEEDED(hr)) {LPOLESTR name=const_cast<LPOLESTR>(L"Workspaces");DISPID id;
  hr=engine->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id);
  if(SUCCEEDED(hr)) {DISPPARAMS args={};VARIANT value;VariantInit(&value);
   hr=engine->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_PROPERTYGET,&args,&value,nullptr,nullptr);
   if(SUCCEEDED(hr) && (value.vt!=VT_DISPATCH || !value.pdispVal))hr=E_FAIL;
   if(SUCCEEDED(hr)) {
    LPOLESTR item=const_cast<LPOLESTR>(L"Item");DISPID itemId;
    hr=value.pdispVal->GetIDsOfNames(IID_NULL,&item,1,LOCALE_USER_DEFAULT,&itemId);
    if(SUCCEEDED(hr)) {
     VARIANT index,result;VariantInit(&index);VariantInit(&result);index.vt=VT_I4;index.lVal=0;
     DISPPARAMS p={&index,nullptr,1,0};
     hr=value.pdispVal->Invoke(itemId,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_METHOD,&p,&result,nullptr,nullptr);
     if(SUCCEEDED(hr) && (result.vt!=VT_DISPATCH || !result.pdispVal))hr=E_FAIL;
     VariantClear(&result);
    }
   }
   VariantClear(&value);}
 }}
 CoUninitialize();std::cout<<(SUCCEEDED(hr)?"PASS CAO Engine activation, Workspaces and Item(0)":"FAIL CAO Engine")<<" HRESULT=0x"<<std::hex<<static_cast<unsigned long>(hr)<<std::endl;
 return FAILED(hr)?1:0;
}
