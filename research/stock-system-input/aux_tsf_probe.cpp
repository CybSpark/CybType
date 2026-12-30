// Checks only inert process-local TSF activation and keyboard coexistence.
// It never reads or edits a document, captures keys, registers a keyboard
// category, activates session-wide, or runs outside disposable hosted CI.
#include "aux_tsf_ids.hpp"
#include <wrl/client.h>
#include <objbase.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <array>
#include <string>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
namespace {
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG m{};
 do{while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(2);}
 while(GetTickCount64()<end);
}
void log_hr(const char* label,HRESULT hr){std::cout<<label<<" hr=0x"<<std::hex<<static_cast<unsigned long>(hr)<<std::dec<<"\n"<<std::flush;}
bool stage(const fs::path& directory,const char* label){
 std::ofstream(directory/(std::string(label)+".ready")).close();
 const auto end=GetTickCount64()+12000;
 while(GetTickCount64()<end){
   if(fs::exists(directory/"deny"))return false;
   if(fs::exists(directory/(std::string(label)+".ok")))return true;
   pump(15);
 }
 std::cerr<<"Stage acknowledgement timed out: "<<label<<"\n";return false;
}
bool stock(ITfInputProcessorProfileMgr* mgr,LANGID lang){
 TF_INPUTPROCESSORPROFILE row{};
 const auto hkl=reinterpret_cast<UINT_PTR>(GetKeyboardLayout(0));
 return hkl&&LOWORD(hkl)==lang&&HIWORD(hkl)==lang&&
    mgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&row)==S_OK&&
    row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&row.clsid==CLSID_NULL;
}
bool choose_stock(ITfInputProcessorProfileMgr* mgr,LANGID lang){
 if(stock(mgr,lang))return true;
 std::array<HKL,64> keys{};const int n=GetKeyboardLayoutList(static_cast<int>(keys.size()),keys.data());
 if(n<=0||n>=static_cast<int>(keys.size()))return false;
 HKL target=nullptr;
 for(int k=0;k<n;++k){const auto h=reinterpret_cast<UINT_PTR>(keys[k]);if(LOWORD(h)==lang&&HIWORD(h)==lang){target=keys[k];break;}}
 if(!target)return false;
 ComPtr<ITfInputProcessorProfiles> languages;
 LANGID current=0;
 if(FAILED(mgr->QueryInterface(IID_PPV_ARGS(languages.GetAddressOf())))||
    FAILED(languages->GetCurrentLanguage(&current)))return false;
 if(current!=lang&&FAILED(languages->ChangeCurrentLanguage(lang)))return false;
 if(GetKeyboardLayout(0)!=target&&!ActivateKeyboardLayout(target,0))return false;
 const auto hr=mgr->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT,lang,CLSID_NULL,GUID_NULL,target,TF_IPPMF_FORPROCESS);
 if(FAILED(hr))return false;
 pump(200);return stock(mgr,lang);
}
struct RegistryClass {
 bool made=false;
 bool create(const fs::path& dll){
   HKEY key=nullptr,server=nullptr;DWORD disp=0;
   const LSTATUS open=RegCreateKeyExW(HKEY_CURRENT_USER,LabClassPath,0,nullptr,0,KEY_WRITE,nullptr,&key,&disp);
   if(open!=ERROR_SUCCESS)return false;
   if(disp!=REG_CREATED_NEW_KEY){RegCloseKey(key);return false;}
   made=true;
   const LSTATUS sr=RegCreateKeyExW(key,L"InprocServer32",0,nullptr,0,KEY_WRITE,nullptr,&server,nullptr);
   bool ok=false;
   if(sr==ERROR_SUCCESS){
     const auto path=dll.wstring();const wchar_t apartment[]=L"Apartment";
     ok=RegSetValueExW(server,nullptr,0,REG_SZ,reinterpret_cast<const BYTE*>(path.c_str()),
         static_cast<DWORD>((path.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS&&
        RegSetValueExW(server,L"ThreadingModel",0,REG_SZ,reinterpret_cast<const BYTE*>(apartment),sizeof(apartment))==ERROR_SUCCESS;
     RegCloseKey(server);
   }
   RegCloseKey(key);return ok;
 }
 bool cleanup(){
   if(!made)return true;
   const auto r=RegDeleteTreeW(HKEY_CURRENT_USER,LabClassPath);
   if(r==ERROR_SUCCESS||r==ERROR_FILE_NOT_FOUND){made=false;return true;}
   return false;
 }
 ~RegistryClass(){cleanup();}
};
struct Registration {
 ITfInputProcessorProfileMgr* mgr;ITfCategoryMgr* cats;
 bool category=false,member=false,en=false,ru=false,active=false;
 LANGID active_lang=0;GUID active_profile{};
 bool register_category(){
   auto hr=cats->RegisterCategory(LabClsid,GUID_TFCAT_CATEGORY_OF_TIP,LabCategory);log_hr("custom category type",hr);
   if(hr!=S_OK)return false;category=true;
   hr=cats->RegisterCategory(LabClsid,LabCategory,LabClsid);log_hr("custom category member",hr);
   if(hr!=S_OK)return false;member=true;return true;
 }
 bool add(LANGID lang,REFGUID id,bool& registered){
   // LOCALPROCESS, explicitly not HIDDENINSETTINGUI, no substitute HKL.
   const wchar_t label[]=L"CybType inert disposable capability test";
   const auto hr=mgr->RegisterProfile(LabClsid,lang,id,label,static_cast<ULONG>(std::size(label)-1),
      L"",0,0,nullptr,0,TRUE,TF_RP_LOCALPROCESS);
   log_hr("register process-local profile",hr);
   if(hr!=S_OK)return false;registered=true;
   return true;
 }
 bool verify(LANGID lang,REFGUID id){
   TF_INPUTPROCESSORPROFILE row{};
   const auto read=mgr->GetProfile(TF_PROFILETYPE_INPUTPROCESSOR,lang,LabClsid,id,nullptr,&row);
   log_hr("read local profile/category",read);
   const bool exact=read==S_OK&&row.dwProfileType==TF_PROFILETYPE_INPUTPROCESSOR&&row.clsid==LabClsid&&
     row.guidProfile==id&&row.langid==lang&&row.catid==LabCategory;
   wchar_t text[40]{};
   StringFromGUID2(row.catid,text,static_cast<int>(std::size(text)));
   std::cout<<"profile exact="<<exact<<" category="<<std::string(text,text+wcslen(text))<<" keyboard-category="<<(row.catid==GUID_TFCAT_TIP_KEYBOARD)
     <<" clsid-match="<<(row.clsid==LabClsid)<<" guid-match="<<(row.guidProfile==id)<<" lang-match="<<(row.langid==lang)
     <<" type="<<row.dwProfileType<<"\n"<<std::flush;
   return exact;
 }
 HRESULT activate(LANGID lang,REFGUID id){
   active_lang=lang;active_profile=id;
   const auto hr=mgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,lang,LabClsid,id,nullptr,TF_IPPMF_FORPROCESS);
   log_hr("activate local process only",hr);active=hr==S_OK;return hr;
 }
 bool release(){
   if(!active)return true;
   const auto hr=mgr->DeactivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,active_lang,LabClsid,active_profile,nullptr,TF_IPPMF_FORPROCESS);
   log_hr("deactivate local profile",hr);
   if(FAILED(hr))return false;active=false;return true;
 }
 bool cleanup(){
   bool ok=release();
   auto remove=[&](LANGID lang,REFGUID id,bool& registered){
     if(!registered)return;
     const auto hr=mgr->UnregisterProfile(LabClsid,lang,id,TF_URP_LOCALPROCESS);log_hr("unregister local profile",hr);
     if(FAILED(hr))ok=false;else registered=false;
   };
   remove(0x0409,LabEn,en);remove(0x0419,LabRu,ru);
   if(member){const auto hr=cats->UnregisterCategory(LabClsid,LabCategory,LabClsid);log_hr("unregister category member",hr);if(FAILED(hr))ok=false;else member=false;}
   if(category){const auto hr=cats->UnregisterCategory(LabClsid,GUID_TFCAT_CATEGORY_OF_TIP,LabCategory);log_hr("unregister custom category",hr);if(FAILED(hr))ok=false;else category=false;}
   return ok;
 }
 ~Registration(){if(active||en||ru||member||category)cleanup();}
};
}
int wmain(int argc,wchar_t** argv){
 if(!lab_process()){std::cerr<<"REFUSED: owned disposable hosted CI probe only.\n";return 77;}
 if(argc!=2)return 2;
 const fs::path stage_dir=argv[1];
 if(!fs::is_directory(stage_dir))return 3;
 std::array<wchar_t,32768> module{};const DWORD len=GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()));
 if(!len||len>=module.size())return 4;
 const auto dll=fs::path(module.data()).parent_path()/L"aux_tsf_inert.dll";
 const HMODULE inert=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!inert)return 5;
 using Counter=LONG(WINAPI*)();
 const auto activation_count=reinterpret_cast<Counter>(GetProcAddress(inert,"LabActivationCount"));
 const auto deactivation_count=reinterpret_cast<Counter>(GetProcAddress(inert,"LabDeactivationCount"));
 if(!activation_count||!deactivation_count||activation_count()!=0||deactivation_count()!=0)return 6;
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 7;
 ComPtr<ITfThreadMgr> threads;ComPtr<ITfInputProcessorProfileMgr> mgr;ComPtr<ITfCategoryMgr> cats;
 if(FAILED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(threads.GetAddressOf())))||
    FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(mgr.GetAddressOf())))||
    FAILED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(cats.GetAddressOf()))))return 8;
 TfClientId cid=TF_CLIENTID_NULL;
 if(FAILED(threads->Activate(&cid)))return 9;
 int result=0;
 RegistryClass cls;
 Registration reg{mgr.Get(),cats.Get()};
 if(!choose_stock(mgr.Get(),0x0409)){std::cerr<<"FAIL: stock baseline unavailable\n";result=10;}
 if(!result&&!cls.create(dll)){std::cerr<<"FAIL: unique test COM registration\n";result=11;}
 // Retry in the documented service/profile-then-category order. Keep
 // LOCALPROCESS and a custom non-keyboard category, never hide or broaden.
 if(!result&&(!reg.add(0x0409,LabEn,reg.en)||!reg.add(0x0419,LabRu,reg.ru)||!reg.register_category())){
   std::cout<<"RESULT: hypothesis-not-proven at custom-category/local registration.\n";result=20;
 }
 if(!result){
   pump(200);
   ComPtr<ITfInputProcessorProfileMgr> fresh;
   ComPtr<ITfCategoryMgr> fresh_cats;
   if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(fresh.GetAddressOf())))||
      FAILED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(fresh_cats.GetAddressOf())))){
     result=12;
   }else{
     // Independently inspect only the exact lab GUIDs, and keep the strict
     // actual returned profile category acceptance check.
     GUID m{},c{};const GUID* requested[]={&LabCategory};
     const GUID* categories[]={&GUID_TFCAT_CATEGORY_OF_TIP};
     const auto first=fresh_cats->FindClosestCategory(LabClsid,&m,requested,1);
     const auto second=fresh_cats->FindClosestCategory(LabCategory,&c,categories,1);
     log_hr("category member readback",first);log_hr("category type readback",second);
     std::cout<<"category membership="<<(m==LabCategory)<<" category type="<<(c==GUID_TFCAT_CATEGORY_OF_TIP)<<"\n";
     reg.mgr=fresh.Get();reg.cats=fresh_cats.Get();
     const bool en=reg.verify(0x0409,LabEn),ru=reg.verify(0x0419,LabRu);
     reg.mgr=mgr.Get();reg.cats=cats.Get();
     if(!en||!ru||first!=S_OK||second!=S_OK||m!=LabCategory||c!=GUID_TFCAT_CATEGORY_OF_TIP){
       std::cout<<"RESULT: hypothesis-not-proven at exact custom profile category readback.\n";result=20;
     }
   }
 }
 if(!result&&(!stock(mgr.Get(),0x0409)||!stage(stage_dir,"registered"))){
   std::cout<<"RESULT: hypothesis-not-proven at registration coexistence.\n";result=21;
 }
 auto proof=[&](LANGID lang,REFGUID id,const char* name)->bool{
   if(!choose_stock(mgr.Get(),lang))return false;
   const LONG before=activation_count(),prior_deact=deactivation_count();
   if(reg.activate(lang,id)!=S_OK)return false;
   const auto end=GetTickCount64()+2000;bool simultaneous=false;
   while(GetTickCount64()<end){
     TF_INPUTPROCESSORPROFILE state{};
     const HRESULT hr=mgr->GetActiveProfile(LabCategory,&state);
     simultaneous=hr==S_OK&&state.dwProfileType==TF_PROFILETYPE_INPUTPROCESSOR&&state.clsid==LabClsid&&
       state.guidProfile==id&&state.langid==lang&&state.catid==LabCategory&&stock(mgr.Get(),lang)&&activation_count()>before;
     if(simultaneous)break;
     pump(15);
   }
   std::cout<<name<<" simultaneous="<<simultaneous<<" activate-callbacks="<<activation_count()-before
       <<" stock-keyboard="<<stock(mgr.Get(),lang)<<"\n"<<std::flush;
   if(!simultaneous)return false;
   if(!stage(stage_dir,name))return false;
   if(!reg.release())return false;
   const auto end2=GetTickCount64()+1000;
   while(GetTickCount64()<end2&&deactivation_count()<=prior_deact)pump(10);
   std::cout<<name<<" deactivation-callbacks="<<deactivation_count()-prior_deact<<" stock-keyboard="<<stock(mgr.Get(),lang)<<"\n"<<std::flush;
   return deactivation_count()>prior_deact&&stock(mgr.Get(),lang);
 };
 if(!result&&!proof(0x0409,LabEn,"active-en")){
   std::cout<<"RESULT: hypothesis-not-proven at English process activation.\n";result=22;}
 if(!result&&!proof(0x0419,LabRu,"active-ru")){
   std::cout<<"RESULT: hypothesis-not-proven at Russian process activation.\n";result=23;}
 const bool removed=reg.cleanup();
 const bool restored=choose_stock(mgr.Get(),0x0409);
 const auto thread_deactivated=threads->Deactivate();
 const bool cls_removed=cls.cleanup();
 std::cout<<"cleanup categories/profiles="<<removed<<" stock="<<restored<<" thread="<<SUCCEEDED(thread_deactivated)
          <<" unique COM key removed="<<cls_removed<<"\n"<<std::flush;
 if(!removed||!restored||FAILED(thread_deactivated)||!cls_removed)result=30;
 cats.Reset();mgr.Reset();threads.Reset();CoUninitialize();FreeLibrary(inert);
 if(!result)std::cout<<"PASS: inert auxiliary TSF service actually active alongside both native stock keyboards, then deactivated and removed. No text or keys observed.\n";
 return result;
}
