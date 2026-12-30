// Explicit, current-user-only legacy profile cleanup. The hotkey app
// never calls this automatically. No installation, registry edit, service
// deletion, default-layout change, input capture or document access.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <objbase.h>
#include <wrl/client.h>
#include <iostream>
#include <array>
#include <cwchar>
#include "../windows/tsf_ids.hpp"
using Microsoft::WRL::ComPtr;
namespace {
constexpr wchar_t old_tips[]=L"0x0409:{8E0358C4-5979-46F1-B021-0E4822151071}{A2E9A079-E05D-464D-AD1E-3C5967394260};0x0419:{8E0358C4-5979-46F1-B021-0E4822151071}{C5D0040C-9D40-47D0-837D-6125390732C3}";
bool stock_available(){
 std::array<HKL,64> keys{};const int n=GetKeyboardLayoutList(static_cast<int>(keys.size()),keys.data());
 if(n<=0||n>=static_cast<int>(keys.size()))return false;
 bool en=false,ru=false;
 for(int i=0;i<n;++i){const auto h=reinterpret_cast<UINT_PTR>(keys[i]);en|=LOWORD(h)==0x0409&&HIWORD(h)==0x0409;ru|=LOWORD(h)==0x0419&&HIWORD(h)==0x0419;}
 return en&&ru;
}
bool state(ITfInputProcessorProfiles* p,BOOL& en,BOOL& ru){
 return p->IsEnabledLanguageProfile(CLSID_CybType,LangEn,ProfileEn,&en)==S_OK&&
        p->IsEnabledLanguageProfile(CLSID_CybType,LangRu,ProfileRu,&ru)==S_OK;
}
void print(BOOL en,BOOL ru){std::cout<<"CybType EN enabled="<<(en!=FALSE)<<" RU enabled="<<(ru!=FALSE)<<"\n";}
bool disable(ITfInputProcessorProfiles* p){
 BOOL en=FALSE,ru=FALSE;
 if(!stock_available()||!state(p,en,ru)){std::cerr<<"REFUSED: could not establish both stock keyboards and exact legacy profiles.\n";return false;}
 print(en,ru);
 // Microsoft documents ILOT_DISABLED=0x80 as disabling only the specified
 // list. No CLEANINSTALL, default/user-wide/global flags. Exact two CybType
 // GUID pairs, no stock layout in this list. Safe system32 DLL lookup.
 const HMODULE lib=LoadLibraryExW(L"input.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!lib)return false;
 using Fn=BOOL(WINAPI*)(LPCWSTR,DWORD);
 const auto f=reinterpret_cast<Fn>(GetProcAddress(lib,"InstallLayoutOrTip"));
 const bool ok=f&&f(old_tips,0x80)!=FALSE;FreeLibrary(lib);
 if(!ok){std::cerr<<"REFUSED: Windows declined the exact user-level layout update.\n";return false;}
 if(!state(p,en,ru))return false;
 if(en&&p->EnableLanguageProfile(CLSID_CybType,LangEn,ProfileEn,FALSE)!=S_OK)return false;
 if(ru&&p->EnableLanguageProfile(CLSID_CybType,LangRu,ProfileRu,FALSE)!=S_OK)return false;
 if(!state(p,en,ru)||en||ru||!stock_available())return false;
 print(en,ru);std::cout<<"PASS: exactly the two legacy CybType profiles disabled for current user; both stock keyboard layouts still available.\n";return true;
}
}
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 const bool check=std::wcscmp(argv[1],L"--check")==0;
 const bool change=std::wcscmp(argv[1],L"--disable-cybtype")==0;
#ifdef CYBTYPE_PROFILE_TEST
 const bool test=std::wcscmp(argv[1],L"--synthetic-test")==0;
#else
 const bool test=false;
#endif
 if(!check&&!change&&!test)return 2;
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 3;
 ComPtr<ITfInputProcessorProfiles> p;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(p.GetAddressOf())))||!p)return 4;
 int result=0;
#ifdef CYBTYPE_PROFILE_TEST
 if(test){
   wchar_t a[32]{},b[64]{};
   if(!GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)||_wcsicmp(a,L"true")||
      !GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)||_wcsicmp(b,L"github-hosted"))return 77;
   BOOL en=FALSE,ru=FALSE;
   // Refuse to overwrite any existing matching registered service. Fresh
   // synthetic registration only; no COM server, no activation or text.
   if(state(p.Get(),en,ru)||!stock_available())return 10;
   ComPtr<ITfCategoryMgr> cat;
   if(FAILED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(cat.GetAddressOf()))))return 11;
   bool svc=p->Register(CLSID_CybType)==S_OK;
   bool e=false,r=false,c=false;
   const wchar_t label[]=L"CybType disposable profile fixture";
   if(svc)e=p->AddLanguageProfile(CLSID_CybType,LangEn,ProfileEn,label,static_cast<ULONG>(std::size(label)-1),L"",0,0)==S_OK;
   if(e)r=p->AddLanguageProfile(CLSID_CybType,LangRu,ProfileRu,label,static_cast<ULONG>(std::size(label)-1),L"",0,0)==S_OK;
   if(r)c=cat->RegisterCategory(CLSID_CybType,GUID_TFCAT_TIP_KEYBOARD,CLSID_CybType)==S_OK;
   if(!c||p->EnableLanguageProfile(CLSID_CybType,LangEn,ProfileEn,TRUE)!=S_OK||
      p->EnableLanguageProfile(CLSID_CybType,LangRu,ProfileRu,TRUE)!=S_OK||!state(p.Get(),en,ru)||!en||!ru)result=12;
   if(!result&&!disable(p.Get()))result=13;
   bool clean=true;
   if(c)clean=SUCCEEDED(cat->UnregisterCategory(CLSID_CybType,GUID_TFCAT_TIP_KEYBOARD,CLSID_CybType))&&clean;
   if(r)clean=SUCCEEDED(p->RemoveLanguageProfile(CLSID_CybType,LangRu,ProfileRu))&&clean;
   if(e)clean=SUCCEEDED(p->RemoveLanguageProfile(CLSID_CybType,LangEn,ProfileEn))&&clean;
   if(svc)clean=SUCCEEDED(p->Unregister(CLSID_CybType))&&clean;
   if(!clean||!stock_available())result=14;
   if(!result)std::cout<<"PASS: disposable two-profile fixture disabled and its registration removed.\n";
 }
#endif
 if(check){BOOL en=FALSE,ru=FALSE;if(!state(p.Get(),en,ru)){std::cerr<<"No verified pair of registered legacy profiles.\n";result=5;}else {print(en,ru);std::cout<<"stock available="<<stock_available()<<"\n";}}
 if(change&&!disable(p.Get()))result=6;
 p.Reset();CoUninitialize();return result;
}
