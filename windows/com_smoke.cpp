#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <wrl/client.h>
#include <iostream>
#include "tsf_ids.hpp"
using Microsoft::WRL::ComPtr;
int wmain(int argc,wchar_t**argv){
 if(argc!=2)return 2;
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return 3;
 HMODULE module=LoadLibraryW(argv[1]);if(!module){CoUninitialize();return 4;}
 using GetClass=HRESULT(WINAPI*)(REFCLSID,REFIID,void**);
 using CanUnload=HRESULT(WINAPI*)();
 auto get=reinterpret_cast<GetClass>(GetProcAddress(module,"DllGetClassObject"));
 auto unload=reinterpret_cast<CanUnload>(GetProcAddress(module,"DllCanUnloadNow"));
 auto reg=GetProcAddress(module,"DllRegisterServer"),unreg=GetProcAddress(module,"DllUnregisterServer");
 int rc=0;
 if(!get||!unload||!reg||!unreg)rc=5;
 else {
   ComPtr<IClassFactory> f;
   if(FAILED(get(CLSID_CybType,IID_PPV_ARGS(f.GetAddressOf()))))rc=6;
   else{
     ComPtr<ITfTextInputProcessorEx> service;
     if(FAILED(f->CreateInstance(nullptr,IID_PPV_ARGS(service.GetAddressOf()))))rc=7;
     else{
       ComPtr<ITfKeyEventSink> keys;ComPtr<ITfCompositionSink> comp;
       if(FAILED(service.As(&keys))||FAILED(service.As(&comp)))rc=8;
       else {
         BOOL consumed=TRUE;
         if(FAILED(keys->OnTestKeyDown(nullptr,'A',0,&consumed))||consumed)rc=9;
         consumed=TRUE;if(FAILED(keys->OnKeyDown(nullptr,'A',0,&consumed))||consumed)rc=10;
       }
     }
   }
 }
 if(!rc&&unload()!=S_OK)rc=11;
 FreeLibrary(module);CoUninitialize();
 if(rc)std::cerr<<"COM smoke failed: "<<rc<<"\n";else std::cout<<"COM class, TSF interfaces, inactive-context pass-through and unload verified\n";
 return rc;
}
