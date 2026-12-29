#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <string_view>
#include "tsf_ids.hpp"
#include "settings.hpp"
#include "word_diagnostics.hpp"
#include "chat_target.hpp"
#include "word_scope_test.hpp"
#include "word_idle_task.hpp"
#include "word_native_edit.hpp"
#include "word_native_transaction_test.hpp"
#include "word_caret_chain.hpp"
#include "word_caret_events.hpp"
using Microsoft::WRL::ComPtr;
int test_chat_diagnostic(){
   int rc=0;
   using namespace cybtype;
   // Diagnostic identity is exact, not basename-based authorization.
   if(!chat_diagnostic_identity(L"OpenAI.Codex_2p2nqsd0c76g0",L"ChatGPT.exe")||
      chat_diagnostic_identity(L"",L"ChatGPT.exe")||
      chat_diagnostic_identity(L"other_2p2nqsd0c76g0",L"ChatGPT.exe")||
      chat_diagnostic_identity(L"OpenAI.Codex_2p2nqsd0c76g0",L"other.exe"))rc=74;
   HANDLE permit=create_control_event(),global=create_universal_event(),word=create_word_event();
   if(!permit||!global||!word){std::cerr<<"Chat diagnostic session owner unavailable.\n";rc=75;}
   WordDiagSession chat,other,duplicate;WordDiagSnapshot c{},w{};
   if(!rc&&(!chat.open(DiagnosticTarget::ChatGPT)||!other.open()||duplicate.open(DiagnosticTarget::ChatGPT)))rc=76;
   if(!rc){
     record_chat_stage(WordStage::ScopeMissing);
     if(!chat.snapshot(c)||!c.empty())rc=78;
     if(!set_enabled(permit,true)||!set_enabled(global,true)||!set_enabled(word,true))rc=79;
     record_chat_stage(WordStage::SurfaceDenied);
     record_chat_stage(WordStage::ScopeMissing);
     record_chat_stage(WordStage::EditLockDenied);
     record_chat_stage(WordStage::WordMetadataAllowed); // excluded from this route
     record_word_stage(WordStage::WordMetadataAllowed);
     if(!chat.snapshot(c)||c.flags!=(stage_bit(WordStage::SurfaceDenied)|stage_bit(WordStage::ScopeMissing)|stage_bit(WordStage::EditLockDenied))||
        c.extra||c.last!=static_cast<DWORD>(WordStage::EditLockDenied)+1||
        !other.snapshot(w)||w.flags!=stage_bit(WordStage::WordMetadataAllowed))rc=80;
     chat.reset();
     if(!set_enabled(permit,false))rc=74;
     record_chat_stage(WordStage::Correction);
     if(!chat.snapshot(c)||!c.empty())rc=74;
     if(!set_enabled(permit,true)||!set_enabled(global,false))rc=74;
     record_chat_stage(WordStage::Correction);
     if(!chat.snapshot(c)||!c.empty())rc=74;
     chat.close();
     if(chat.snapshot(c)||!duplicate.open(DiagnosticTarget::ChatGPT))rc=74;
     if(!duplicate.snapshot(c)||!c.empty())rc=74;
   }
   duplicate.close();chat.close();other.close();
   for(auto h:{permit,global,word})if(h){set_enabled(h,false);CloseHandle(h);}
   if(!rc)std::cout<<"PASS: isolated ChatGPT stage-only IPC, exact package/executable predicate, common stages only, duplicate owner and paused/disabled refusals.\n";
  return rc;
}
int wmain(int argc,wchar_t**argv){
 if(argc==2&&std::wstring_view(argv[1])==L"--chat-diagnostic")return test_chat_diagnostic();
 if(argc!=2&&argc!=3)return 2;
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return 3;
 HMODULE module=LoadLibraryW(argv[1]);if(!module){CoUninitialize();return 4;}
 using GetClass=HRESULT(WINAPI*)(REFCLSID,REFIID,void**);
 using CanUnload=HRESULT(WINAPI*)();
 using Register=HRESULT(WINAPI*)();
 auto get=reinterpret_cast<GetClass>(GetProcAddress(module,"DllGetClassObject"));
 auto unload=reinterpret_cast<CanUnload>(GetProcAddress(module,"DllCanUnloadNow"));
 auto reg=reinterpret_cast<Register>(GetProcAddress(module,"DllRegisterServer"));
 auto unreg=reinterpret_cast<Register>(GetProcAddress(module,"DllUnregisterServer"));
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
 if(!rc){
   if(cybtype::enabled())rc=17;
   // A bare, pre-created, signaled event must never grant consent.
   HANDLE forged=CreateEventW(nullptr,TRUE,TRUE,cybtype::ConsentEvent);
   if(!forged||GetLastError()==ERROR_ALREADY_EXISTS||cybtype::enabled()||cybtype::create_control_event())rc=24;
   if(forged)CloseHandle(forged);
   if(!rc)std::cout<<"PASS: pre-created signaled event without verified live owner rejected.\n";
   HANDLE permit=cybtype::create_control_event();
   if(!permit)rc=18;
   else {
     if(cybtype::enabled()||!cybtype::set_enabled(permit,true)||!cybtype::enabled()||
        !cybtype::set_enabled(permit,false)||cybtype::enabled())rc=19;
     CloseHandle(permit);
     if(cybtype::enabled())rc=20;
   HANDLE lite=cybtype::create_mode_event();
   if(!lite)rc=21;
   else {
     if(cybtype::lite_mode()||!cybtype::set_enabled(lite,true)||!cybtype::lite_mode()||
        !cybtype::set_enabled(lite,false)||cybtype::lite_mode())rc=22;
     CloseHandle(lite);
     if(cybtype::lite_mode())rc=23;
   }
   }
 }
 if(!rc){
   // Test the production stage-only IPC. No typing, no third-party app.
   HANDLE word=cybtype::create_word_event();
   if(!word)rc=29;
   else {
     cybtype::WordDiagSession diag,duplicate;
     cybtype::WordDiagSnapshot state{};
     if(!diag.open()||duplicate.open()||!diag.snapshot(state)||!state.empty())rc=30;
     cybtype::record_word_stage(cybtype::WordStage::ScopeMissing);
     cybtype::record_word_stage(cybtype::WordStage::WordColdRetryAccepted);
     if(!rc&&(!diag.snapshot(state)||!state.empty()))rc=31;
     if(!rc&&!cybtype::set_enabled(word,true))rc=32;
     cybtype::record_word_stage(cybtype::WordStage::Activation);
     cybtype::record_word_stage(cybtype::WordStage::ScopeMissing);
     cybtype::record_word_stage(cybtype::WordStage::ScopeMissing);
     cybtype::record_word_stage(cybtype::WordStage::EditLockDenied);
     cybtype::record_word_stage(cybtype::WordStage::WordIdleProbeAllowed);
     cybtype::record_word_stage(cybtype::WordStage::WordSampleSuperseded);
     cybtype::record_word_stage(cybtype::WordStage::WordColdBaselineQueued);
     cybtype::record_word_stage(cybtype::WordStage::WordColdRetryAccepted);
     cybtype::record_word_stage(cybtype::WordStage::Count);
     const ULONGLONG expected=cybtype::stage_bit(cybtype::WordStage::Activation)|cybtype::stage_bit(cybtype::WordStage::ScopeMissing)|cybtype::stage_bit(cybtype::WordStage::EditLockDenied)|cybtype::stage_bit(cybtype::WordStage::WordIdleProbeAllowed)|cybtype::stage_bit(cybtype::WordStage::WordSampleSuperseded);
     if(!rc&&(!diag.snapshot(state)||state.flags!=expected||state.extra!=(cybtype::stage_extra_bit(cybtype::WordStage::WordColdBaselineQueued)|cybtype::stage_extra_bit(cybtype::WordStage::WordColdRetryAccepted))||
       !state.has(cybtype::WordStage::WordSampleSuperseded)||!state.has(cybtype::WordStage::WordColdRetryAccepted)||state.has(cybtype::WordStage::Count)||
       state.last!=static_cast<DWORD>(cybtype::WordStage::WordColdRetryAccepted)+1))rc=33;
     // Every stage, including the third flag word and invalid enum values.
     for(DWORD i=0;i<cybtype::WordStageCount;++i)cybtype::record_word_stage(static_cast<cybtype::WordStage>(i));
     cybtype::record_word_stage(static_cast<cybtype::WordStage>(96));
     cybtype::record_word_stage(static_cast<cybtype::WordStage>(0xffffffffu));
     if(!rc&&(!diag.snapshot(state)||state.flags!=~ULONGLONG{0}||state.extra!=cybtype::word_stage_extra_mask||
        state.last!=cybtype::WordStageCount||state.has(static_cast<cybtype::WordStage>(96))))rc=33;
     diag.reset();
     if(!rc&&(!diag.snapshot(state)||!state.empty()))rc=34;
     if(!rc&&!cybtype::set_enabled(word,false))rc=35;
     cybtype::record_word_stage(cybtype::WordStage::Correction);
     if(!rc&&(!diag.snapshot(state)||!state.empty()))rc=36;
     diag.close();
     if(!rc&&(diag.snapshot(state)||!duplicate.open()))rc=37;
     duplicate.close();CloseHandle(word);
     if(!rc)std::cout<<"PASS: Word diagnostic IPC is stage-only, opt-in, no counts, rejects duplicate owners, resets and closes.\n";
   }
 }
 if(!rc){
   cybtype::WordIdleTask idle;
   unsigned calls=0;
   auto pump=[](){MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}};
   auto* owner=GetModuleHandleW(nullptr);
   unsigned cancelled=0;
   if(!idle.post(owner,[&](){++cancelled;})||calls||cancelled||idle.post(owner,[&](){++calls;}))rc=50;
   idle.cancel();
   if(!rc&&(!idle.post(owner,[&](){++calls;})||calls))rc=51;
   // Old posted message is still queued; it cannot dispatch the new task.
   pump();if(!rc&&(calls!=1||cancelled))rc=52;
   if(!rc&&!idle.post(owner,[&](){++cancelled;}))rc=53;
   idle.destroy();pump();if(!rc&&(calls!=1||cancelled))rc=54;
   if(!rc)std::cout<<"PASS: one-shot Word UI-thread warmup defers work, refuses duplicate, cancels cleanly.\n";
 }
 if(!rc){
   cybtype::WordIdleTask idle;
   auto* owner=GetModuleHandleW(nullptr);
   constexpr UINT hostCommit=WM_APP+0x70;
   unsigned order=0,delivered=0,cancelled=0;
   auto pump=[&](){MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
       if(m.hwnd==nullptr&&m.message==hostCommit){if(order==0)order=1;}
       else {TranslateMessage(&m);DispatchMessageW(&m);}
   }};
   // Simulate ordinary queued host work arriving after a sample request.
   // The low-priority sampling timer must run after it, not before.
   if(!idle.post_after_input(owner,[&](){if(order==1)order=2;++delivered;})||
      !PostThreadMessageW(GetCurrentThreadId(),hostCommit,0,0)||delivered)rc=65;
   Sleep(50);pump();
   if(!rc&&(order!=2||delivered!=1))rc=66;
   if(!rc&&!idle.post_after_input(owner,[&](){++cancelled;}))rc=67;
   Sleep(50);
   MSG stale{};
   if(!rc&&!PeekMessageW(&stale,nullptr,WM_TIMER,WM_TIMER,PM_REMOVE))rc=68;
   idle.cancel();
   if(!rc&&!idle.post_after_input(owner,[&](){++delivered;}))rc=69;
   if(!rc)DispatchMessageW(&stale);
   if(!rc&&(cancelled||delivered!=1))rc=70;
   Sleep(50);pump();
   if(!rc&&(cancelled||delivered!=2))rc=71;
   if(!rc&&!idle.post_after_input(owner,[&](){++cancelled;}))rc=72;
   idle.cancel();Sleep(50);pump();
   if(!rc&&cancelled)rc=73;
   if(!rc)std::cout<<"PASS: post-input low-priority timer observes queued host work first, cancels and rejects stale timer messages.\n";
 }
 if(!rc&&(!cybtype::word_native_pair(L"ghbdtn ",L"привет ")||
   cybtype::word_native_pair(L"ghbdtn ",L"прив ")||
   cybtype::word_native_pair(L"gh bdtn ",L"приветx ")||
   cybtype::word_native_pair(L"ghbdtn",L"привет")||
   cybtype::word_native_pair(L"word ",L"word ")||
   cybtype::word_native_pair(L"word ",L"work ")||
   !cybtype::word_native_pair(L"превет ",L"привет ",false)||
   !cybtype::word_native_pair(L"recieve ",L"receive ",false)||
   cybtype::word_native_pair(L"ghbdtn ",L"привет ",false)||
   cybtype::word_native_pair(L"helllo ",L"hello ",false)||
   cybtype::word_native_pair(L"ghбdtn ",L"ghbdtn ",false)||
   cybtype::word_native_pair(L"ghбdtn ",L"привет ")))rc=55;
 if(!rc)std::cout<<"PASS: native Word candidate guard admits only exact equal-length changed single word plus space.\n";
 if(!rc){
   cybtype::WordCaretChain chain;
   if(chain.letter(1)||chain.count()!=0||!chain.letter(2)||chain.space(3)!=0)rc=56;
   if(!rc&&(!chain.letter(4)||!chain.letter(5)||chain.space(6)!=2))rc=57;
   chain.reset();chain.baseline(20);chain.letter(21);
   if(!rc&&(chain.letter(23)||chain.count()!=0||chain.space(24)!=0))rc=58;
   chain.baseline(0);
   for(long i=1;i<=40&&!rc;++i)if(!chain.letter(i))rc=59;
   if(!rc&&(chain.letter(41)||chain.space(42)!=0))rc=60;
   unsigned cancellations=0;
   auto* sink=new cybtype::WordCaretEventSink([&](){++cancellations;});
   void* iface=nullptr;
   if(!rc&&(sink->QueryInterface(cybtype::WordApplicationEvents4,&iface)!=S_OK||!iface))rc=61;
   if(iface)static_cast<IDispatch*>(iface)->Release();
   if(!rc&&(sink->Invoke(12,IID_NULL,0,DISPATCH_METHOD,nullptr,nullptr,nullptr,nullptr)!=S_OK||cancellations!=1))rc=62;
   sink->disarm();sink->Invoke(12,IID_NULL,0,DISPATCH_METHOD,nullptr,nullptr,nullptr,nullptr);
   if(!rc&&cancellations!=1)rc=63;
   sink->Release();
   if(!rc)std::cout<<"PASS: native caret chain requires consecutive positions and baseline; gaps/overflow reset; Word event cancels and disarms.\n";
 }
 if(!rc&&!cybtype::test::test_word_native_transaction())rc=64;
 if(!rc)std::cout<<"PASS: exact Word COM transaction, same or one forward boundary position only, separate lexical boundary; rejects reverse, larger drift, mismatched text, unsafe prefix and stale candidate.\n";
 if(!rc&&!cybtype::test::test_word_native_model())rc=44;
 if(!rc){
   std::cout<<"PASS: native metadata adapter property types, document identity and protected/unknown contexts verified with synthetic IDispatch.\n";
   using cybtype::WordEvidence;using cybtype::word_evidence_allowed;
   WordEvidence ok{};
   if(word_evidence_allowed(ok))rc=38;
   ok={true,true,true,true,true,true,true,true,true,true,true,true,true,0,0,0};
   if(!word_evidence_allowed(ok))rc=39;
   // Negate each positive proof; unknown or restrictive evidence must fail.
   const std::initializer_list<bool WordEvidence::*> flags={
     &WordEvidence::exact_window,&WordEvidence::same_document,&WordEvidence::writable,
     &WordEvidence::ordinary_story,&WordEvidence::insertion_point,&WordEvidence::collapsed,
     &WordEvidence::no_field_code,&WordEvidence::no_field_result,&WordEvidence::no_content_control,
     &WordEvidence::no_protection,&WordEvidence::no_protected_view,&WordEvidence::not_final,
     &WordEvidence::no_restricted_permission};
   for(auto flag:flags){auto denied=ok;denied.*flag=false;if(word_evidence_allowed(denied))rc=40;}
   for(auto count:{&WordEvidence::fields,&WordEvidence::form_fields,&WordEvidence::controls}){
     auto denied=ok;denied.*count=1;if(word_evidence_allowed(denied))rc=41;
     denied.*count=-1;if(word_evidence_allowed(denied))rc=42;
   }
   cybtype::WordProof empty,proof{reinterpret_cast<HWND>(static_cast<ULONG_PTR>(1)),reinterpret_cast<HWND>(static_cast<ULONG_PTR>(2)),&ok,GetTickCount64()};
   if(empty.matches(proof.focused,proof.root,&ok)||!proof.matches(proof.focused,proof.root,&ok)||
      proof.matches(nullptr,proof.root,&ok)||proof.matches(proof.focused,nullptr,&ok)||
      proof.matches(proof.focused,proof.root,nullptr))rc=43;
   auto expired=proof;expired.observed=GetTickCount64()+10000;
   if(expired.matches(proof.focused,proof.root,&ok))rc=45;
   if(!rc)std::cout<<"PASS: Word alternate scope policy rejects every missing/protected flag, form/field/control, and stale focus/context.\n";
 }
 // Explicit disposable CI fixture only: never overwrite existing state.
 if(!rc&&argc==3&&std::wstring_view(argv[2])==L"--conflict"){
   wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
   if(_wcsicmp(ci,L"true")!=0)rc=25;
   else {
     wchar_t id[64]{};StringFromGUID2(CLSID_CybType,id,64);
     std::wstring clsid=std::wstring(L"Software\\Classes\\CLSID\\")+id;
     HKEY key=nullptr;DWORD disposition=0;const wchar_t marker[]=L"CYBTYPE_SYNTHETIC_CONFLICT";
     LONG e=RegCreateKeyExW(HKEY_LOCAL_MACHINE,clsid.c_str(),0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&key,&disposition);
     if(e!=ERROR_SUCCESS||disposition!=REG_CREATED_NEW_KEY){if(key)RegCloseKey(key);rc=26;}
     else {
       bool saved=RegSetValueExW(key,nullptr,0,REG_SZ,reinterpret_cast<const BYTE*>(marker),sizeof(marker))==ERROR_SUCCESS;
       HRESULT deniedReg=saved?reg():S_OK,deniedUnreg=saved?unreg():S_OK;
       wchar_t found[64]{};DWORD bytes=sizeof(found),type=0;
       bool intact=saved&&RegQueryValueExW(key,nullptr,nullptr,&type,reinterpret_cast<BYTE*>(found),&bytes)==ERROR_SUCCESS&&type==REG_SZ&&wcscmp(found,marker)==0;
       RegCloseKey(key);
       if(!intact||SUCCEEDED(deniedReg)||SUCCEEDED(deniedUnreg))rc=27;
       if(intact&&RegDeleteKeyW(HKEY_LOCAL_MACHINE,clsid.c_str())!=ERROR_SUCCESS)rc=28;
       if(!rc)std::cout<<"PASS: direct COM register/unregister preserved conflicting synthetic CLSID.\n";
     }
   }
 }
 // Only called with --register on a disposable hosted CI runner.
 // This exercises registration and removal, without selecting a default keyboard.
 if(!rc&&argc==3&&std::wstring_view(argv[2])==L"--register"){
   HRESULT hr=reg();std::cout<<"Register HRESULT: 0x"<<std::hex<<static_cast<unsigned long>(hr)<<"\n";
   if(FAILED(hr))rc=12;
   else{
     ComPtr<ITfTextInputProcessorEx> registered;
     hr=CoCreateInstance(CLSID_CybType,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(registered.GetAddressOf()));
     std::cout<<"CoCreateInstance HRESULT: 0x"<<std::hex<<static_cast<unsigned long>(hr)<<"\n";
     if(FAILED(hr))rc=13;
   }
   HRESULT removed=unreg();std::cout<<"Unregister HRESULT: 0x"<<std::hex<<static_cast<unsigned long>(removed)<<"\n";
   if(FAILED(removed)&&!rc)rc=14;
   if(!rc){wchar_t id[64]{};StringFromGUID2(CLSID_CybType,id,64);
     std::wstring clsid=std::wstring(L"Software\\Classes\\CLSID\\")+id;HKEY key=nullptr;
     LONG found=RegOpenKeyExW(HKEY_LOCAL_MACHINE,clsid.c_str(),0,KEY_READ,&key);
     if(found==ERROR_SUCCESS){RegCloseKey(key);rc=15;}else if(found!=ERROR_FILE_NOT_FOUND)rc=16;
   }
 }
 FreeLibrary(module);CoUninitialize();
 if(rc)std::cerr<<"COM smoke failed: "<<rc<<"\n";else std::cout<<"COM class, TSF interfaces, inactive-context pass-through and unload verified\n";
 return rc;
}
