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
