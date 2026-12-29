// Disposable hosted CI only. No installation changes except explicit
// selection of an already-installed standard keyboard for cleanup.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <oleauto.h>
#include <wrl/client.h>
#include <iostream>
#include <string_view>
#include <vector>
#include "tsf_ids.hpp"
using Microsoft::WRL::ComPtr;
int wmain(int argc,wchar_t**argv){
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(argc!=2||_wcsicmp(ci,L"true")!=0)return 77;
 const auto arg=std::wstring_view(argv[1]);
 HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(hr))return 1;
 struct Guard{~Guard(){CoUninitialize();}} guard;
 ComPtr<ITfInputProcessorProfiles> languages;
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf())))||
    FAILED(languages.As(&profiles)))return 2;
 if(arg==L"--profile-inventory"){
   // Only the two stock keyboards and the two exact owned profiles. No
   // document text, keys, user identity or registry writes.
   for(auto lang:{LangEn,LangRu}){
     ComPtr<IEnumTfInputProcessorProfiles> list;
     if(FAILED(profiles->EnumProfiles(lang,list.GetAddressOf()))||!list)return 13;
     unsigned stock=0,own=0;TF_INPUTPROCESSORPROFILE row{};ULONG got=0;
     HRESULT status=S_OK;unsigned steps=0;
     while((status=list->Next(1,&row,&got))==S_OK&&got==1){
       if(++steps>256)return 14;
       const auto hkl=reinterpret_cast<ULONG_PTR>(row.hkl);
       if(row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&LOWORD(hkl)==lang&&HIWORD(hkl)==lang){
         ++stock;
       }else if(row.dwProfileType==TF_PROFILETYPE_INPUTPROCESSOR&&row.clsid==CLSID_CybType&&
               row.guidProfile==(lang==LangEn?ProfileEn:ProfileRu)){
         ++own;
       }
     }
     if(status!=S_FALSE||stock>1||own>1)return 15;
     // AddLanguageProfile uses the legacy registration API. A freshly
     // registered profile may be absent from this modern enumeration until
     // activation or a shell refresh. Verify identity and enablement using
     // the same interface used to register it; report modern visibility
     // separately rather than pretending it is the Win+Space flyout.
     const auto& id=lang==LangEn?ProfileEn:ProfileRu;
     BSTR description=nullptr;
     const HRESULT desc=languages->GetLanguageProfileDescription(CLSID_CybType,lang,id,&description);
     const bool registered=SUCCEEDED(desc)&&description&&SysStringLen(description)>0;
     SysFreeString(description);
     BOOL enabled=FALSE;
     if(registered&&FAILED(languages->IsEnabledLanguageProfile(CLSID_CybType,lang,id,&enabled)))return 16;
     if(!registered&&own)return 17;
     std::cout<<(lang==LangEn?"EN":"RU")<<" stock="<<stock<<" enumerated="<<own
              <<" registered="<<registered<<" enabled="<<(enabled!=FALSE)<<"\n";
   }
   return 0;
 }
 if(arg==L"--standard-input"){
   // Registry/profile registration is not altered. Select an existing
   // standard physical US keyboard only in the disposable test desktop.
   int n=GetKeyboardLayoutList(0,nullptr);if(n<=0||n>128)return 3;
   std::vector<HKL> list(static_cast<size_t>(n));n=GetKeyboardLayoutList(n,list.data());
   HKL us=nullptr;for(int i=0;i<n;++i){auto v=reinterpret_cast<ULONG_PTR>(list[i]);if(LOWORD(v)==LangEn&&HIWORD(v)==LangEn){us=list[i];break;}}
   if(!us)return 4;
   LANGID lang=0;if(FAILED(languages->GetCurrentLanguage(&lang)))return 5;
   if(lang!=LangEn&&FAILED(languages->ChangeCurrentLanguage(LangEn)))return 6;
   hr=profiles->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT,LangEn,CLSID_NULL,GUID_NULL,us,TF_IPPMF_FORSESSION);
   if(FAILED(hr))return 7;
   Sleep(300);
   TF_INPUTPROCESSORPROFILE active{};
   if(FAILED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active))||
      active.dwProfileType!=TF_PROFILETYPE_KEYBOARDLAYOUT||active.clsid==CLSID_CybType)return 8;
   std::cout<<"PASS: standard keyboard selected for isolated cleanup.\n";return 0;
 }
 if(arg!=L"--registered"&&arg!=L"--absent")return 9;
 ComPtr<ITfTextInputProcessorEx> service;
 hr=CoCreateInstance(CLSID_CybType,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(service.GetAddressOf()));
 bool present=SUCCEEDED(hr);
 BSTR en=nullptr,ru=nullptr;
 HRESULT e=languages->GetLanguageProfileDescription(CLSID_CybType,LangEn,ProfileEn,&en);
 HRESULT r=languages->GetLanguageProfileDescription(CLSID_CybType,LangRu,ProfileRu,&ru);
 bool en_present=SUCCEEDED(e)&&en&&SysStringLen(en)>0,ru_present=SUCCEEDED(r)&&ru&&SysStringLen(ru)>0;
 SysFreeString(en);SysFreeString(ru);
 if(arg==L"--registered"){
   if(!present||!en_present||!ru_present)return 10;
   std::cout<<"PASS: installed COM class and both language profiles available to "<<sizeof(void*)*8<<"-bit process.\n";return 0;
 }
 if(present||en_present||ru_present){
   std::cerr<<"Registration still present: COM="<<present<<" EN="<<en_present<<" RU="<<ru_present<<"\n";return 11;
 }
 if(hr!=REGDB_E_CLASSNOTREG)return 12;
 std::cout<<"PASS: installed COM class and both language profiles absent in "<<sizeof(void*)*8<<"-bit process.\n";return 0;
}
