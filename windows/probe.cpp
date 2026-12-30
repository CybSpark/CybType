#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <inputscope.h>
#include <msctf.h>
#include <objbase.h>
#include <wrl/client.h>
#include <string>
#include <fstream>
#include <string_view>
#include <initializer_list>
#include "settings.hpp"
#include "diagnostics.hpp"
#include "journal.hpp"
#include "personal_config.hpp"
#include "tsf_ids.hpp"
using Microsoft::WRL::ComPtr;
namespace {
HWND normal=nullptr,password=nullptr,default_field=nullptr,url_field=nullptr;bool scope_initialized=false,extra_scopes=false;
HRESULT set_scope(HWND window,InputScope scope){
 HMODULE msctf=LoadLibraryExW(L"msctf.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!msctf)return HRESULT_FROM_WIN32(GetLastError());
 using SetScope=HRESULT(WINAPI*)(HWND,InputScope);
 auto set=reinterpret_cast<SetScope>(GetProcAddress(msctf,"SetInputScope"));
 HRESULT result=set?set(window,scope):E_NOTIMPL;FreeLibrary(msctf);return result;
}
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 switch(m){
 case WM_CREATE:{
   auto i=reinterpret_cast<CREATESTRUCTW*>(l)->hInstance;
   CreateWindowW(L"STATIC",L"Обычный текст (явная область IS_TEXT). Включите CybType и выберите профиль через Win+Space.",WS_CHILD|WS_VISIBLE,16,15,670,44,w,nullptr,i,nullptr);
   normal=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,16,65,670,180,w,reinterpret_cast<HMENU>(101),i,nullptr);
   scope_initialized=SUCCEEDED(set_scope(normal,IS_TEXT));
   if(!scope_initialized)CreateWindowW(L"STATIC",L"Обычная область не подтверждена. Исправление должно быть отключено.",WS_CHILD|WS_VISIBLE,16,244,670,20,w,nullptr,i,nullptr);
   CreateWindowW(L"STATIC",L"Пароль (синтетический тест, исправлений быть не должно):",WS_CHILD|WS_VISIBLE,16,265,670,25,w,nullptr,i,nullptr);
   password=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,16,298,670,30,w,reinterpret_cast<HMENU>(102),i,nullptr);
   set_scope(password,IS_PRIVATE);
   CreateWindowW(L"STATIC",L"Неоднозначная область IS_DEFAULT (в универсальном режиме не исправляется):",WS_CHILD|WS_VISIBLE,16,339,670,25,w,nullptr,i,nullptr);
   default_field=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,16,367,670,30,w,reinterpret_cast<HMENU>(103),i,nullptr);
   CreateWindowW(L"STATIC",L"Поле URL (не исправляется):",WS_CHILD|WS_VISIBLE,16,407,670,25,w,nullptr,i,nullptr);
   url_field=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,16,435,670,30,w,reinterpret_cast<HMENU>(104),i,nullptr);
   extra_scopes=default_field&&url_field&&SUCCEEDED(set_scope(default_field,IS_DEFAULT))&&SUCCEEDED(set_scope(url_field,IS_URL));
   CreateWindowW(L"STATIC",L"Пример: ghbdtn + пробел, здра вствуйте + пробел. Отмена F8. Не вводите реальные пароли.",WS_CHILD|WS_VISIBLE,16,478,670,35,w,nullptr,i,nullptr);
   SetFocus(normal);return 0;
 }
 case WM_DESTROY:if(normal)set_scope(normal,IS_DEFAULT);if(password)set_scope(password,IS_DEFAULT);if(default_field)set_scope(default_field,IS_DEFAULT);if(url_field)set_scope(url_field,IS_DEFAULT);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,p,l);
}

// Synthetic GUI acceptance in our own test window, invoked only on disposable CI.
// Never sends keys if another application's window is in the foreground.
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG msg{};
 while(GetTickCount64()<end){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Sleep(10);}
}
bool send_key(HWND own,WORD vk){
 if(GetForegroundWindow()!=own)return false;
 INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=vk;in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,in,sizeof(INPUT))!=2)return false;pump(50);return GetForegroundWindow()==own;
}
bool send_shift(HWND own,bool right=false){
 if(GetForegroundWindow()!=own)return false;
 INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wScan=right?0x36:0x2a;in.ki.dwFlags=KEYEVENTF_SCANCODE;
 if(SendInput(1,&in,sizeof(INPUT))!=1)return false;
 pump(35);in.ki.dwFlags|=KEYEVENTF_KEYUP;
 if(SendInput(1,&in,sizeof(INPUT))!=1)return false;
 pump(50);return GetForegroundWindow()==own;
}
bool send_shift_letter(HWND own,WORD letter){
 if(GetForegroundWindow()!=own)return false;
 INPUT shift{};shift.type=INPUT_KEYBOARD;shift.ki.wScan=0x2a;shift.ki.dwFlags=KEYEVENTF_SCANCODE;
 if(SendInput(1,&shift,sizeof(INPUT))!=1)return false;
 pump(35);const bool letter_ok=send_key(own,letter);
 shift.ki.dwFlags|=KEYEVENTF_KEYUP;
 const bool released=SendInput(1,&shift,sizeof(INPUT))==1;pump(50);
 return letter_ok&&released&&GetForegroundWindow()==own;
}
bool enter(HWND own,const char* sequence){for(const char* c=sequence;*c;++c){WORD vk=*c==' '?VK_SPACE:static_cast<WORD>(*c-'a'+'A');if(!send_key(own,vk))return false;}return true;}
bool enter_test(HWND own){return enter(own,"ghbdtn ");}
bool equals(HWND control,const wchar_t* expected){wchar_t text[128]{};GetWindowTextW(control,text,128);return std::wstring_view(text)==expected;}
#ifdef CYBTYPE_TEST_DIAGNOSTICS
using CounterRead=unsigned(WINAPI*)(unsigned*,unsigned);
CounterRead diagnostic_counter_reader(HMODULE dll){
 if(!dll)return nullptr;
 auto proc=GetProcAddress(dll,"CybTypeSyntheticCounters");
#ifdef _M_IX86
 // MSVC exports this test-only stdcall function with its x86 decorated name.
 if(!proc)proc=GetProcAddress(dll,"_CybTypeSyntheticCounters@8");
#endif
 return reinterpret_cast<CounterRead>(proc);
}
#endif

// A separately named executable, NOT in the old process allowlist.
// The fixture exercises real TSF key delivery in an arbitrary ordinary
// application and verifies that application identity alone is insufficient.
int universal_acceptance(HWND w,bool universal,HANDLE permit,HANDLE global,bool live=false){
 std::ofstream out(live?"universal-live.txt":universal?"universal-acceptance.txt":"universal-off.txt",std::ios::trunc);
 const auto report=[&](int rc,const char* text){
   out<<text<<"\n";
#ifdef CYBTYPE_TEST_DIAGNOSTICS
   HMODULE dll=GetModuleHandleW(L"CybTypeTsf.dll");
   if(dll){
     auto f=diagnostic_counter_reader(dll);
     unsigned v[64]{};unsigned n=f?f(v,64):0;

     for(unsigned k=0;k<n&&k<Count;++k)out<<diagnostic_counter_names[k]<<"="<<v[k]<<" ";
     out<<"\n";
   }else out<<"TSF DLL not loaded.\n";
#endif
   out.flush();return rc;
 };
 wchar_t ci[16]{},path[MAX_PATH]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);GetModuleFileNameW(nullptr,path,MAX_PATH);
 auto name=wcsrchr(path,L'\\');name=name?name+1:path;
 if(_wcsicmp(ci,L"true")!=0||(_wcsicmp(name,L"CybTypeGenericProbe.exe")!=0&&_wcsicmp(name,L"notepad.exe")!=0))return report(77,"SKIP: only the separate synthetic executable on disposable CI.");
 if(!scope_initialized||!extra_scopes)return report(77,"SKIP: explicit probe scopes unavailable.");
 pump(250);SetForegroundWindow(w);SetFocus(normal);pump(250);
 if(GetForegroundWindow()!=w||GetFocus()!=normal)return report(77,"SKIP: no interactive foreground.");
 if(!permit||!global||!cybtype::enabled()||cybtype::universal_mode()!=universal)return report(2,"FAIL: session opt-in/off not established before TSF activation.");
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
 if(SUCCEEDED(hr))hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
 pump(400);TF_INPUTPROCESSORPROFILE active{};if(SUCCEEDED(hr))hr=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active);
 if(FAILED(hr)||active.clsid!=CLSID_CybType||GetForegroundWindow()!=w||GetFocus()!=normal)return report(77,"SKIP: actual TSF profile/focus unavailable.");
 if(!enter_test(w))return report(77,"SKIP: synthetic input not delivered.");
 if(live){
   if(universal||!equals(normal,L"ghbdtn "))return report(60,"FAIL: live mode requires literal baseline with adapter disabled.");
   const auto still_active=[&](){
     TF_INPUTPROCESSORPROFILE row{};
     return GetForegroundWindow()==w&&GetFocus()==normal&&
       SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&row))&&
       row.dwProfileType==TF_PROFILETYPE_INPUTPROCESSOR&&row.clsid==CLSID_CybType&&
       row.langid==LangEn&&row.guidProfile==ProfileEn;
   };
   const auto fresh=[&](){SetWindowTextW(normal,L"");pump(250);return still_active();};
   if(!still_active()||!cybtype::set_enabled(global,true)||!cybtype::universal_mode()||!fresh())return report(61,"FAIL: live opt-in setup failed.");
   if(!enter_test(w)||!equals(normal,L"привет ")||!still_active())return report(62,"FAIL: enabling system mode after activation did not correct input without reselecting.");
   if(!send_key(w,VK_F8)||!equals(normal,L"ghbdtn "))return report(63,"FAIL: live mode undo failed.");
   if(!fresh()||!enter(w,"ghb")||!equals(normal,L"ghb")||
      !cybtype::set_enabled(global,false)||cybtype::universal_mode()||
      !enter(w,"dtn ")||!equals(normal,L"ghbdtn ")||!still_active())
     return report(64,"FAIL: disabling an unfinished composition did not preserve literal input.");
   if(!fresh()||!enter_test(w)||!equals(normal,L"ghbdtn "))return report(65,"FAIL: disabled mode changed input.");
   if(!cybtype::set_enabled(global,true)||!fresh()||!enter_test(w)||!equals(normal,L"привет "))return report(66,"FAIL: system mode did not resume.");
   if(!cybtype::set_enabled(permit,false)||!fresh()||!enter_test(w)||!equals(normal,L"ghbdtn "))return report(67,"FAIL: helper pause did not preserve input.");
   if(!cybtype::set_enabled(permit,true)||!fresh()||!enter_test(w)||!equals(normal,L"привет ")||!still_active())return report(68,"FAIL: helper resume did not restore correction.");
   const auto raw_field=[&](HWND field){SetWindowTextW(field,L"");SetFocus(field);pump(250);return GetFocus()==field&&enter_test(w)&&equals(field,L"ghbdtn ");};
   if(!raw_field(password)||!raw_field(default_field)||!raw_field(url_field))return report(69,"FAIL: private, ambiguous or URL field changed in live mode.");
   return report(0,"PASS: one OS-selected input service, live enable/disable, unfinished composition, pause/resume, exact undo and protected fields without reselecting profile.");
 }
 if(!universal)return equals(normal,L"ghbdtn ")?report(0,"PASS: unlisted process passes through with universal disabled."):report(3,"FAIL: unlisted process changed input while universal disabled.");
 if(!equals(normal,L"привет ")){out<<"ordinary synthetic field unchanged="<<equals(normal,L"ghbdtn ")<<"\n";return report(4,"FAIL: ordinary unlisted process correction failed.");}
 if(!send_key(w,VK_F8)||!equals(normal,L"ghbdtn "))return report(4,"FAIL: ordinary unlisted process undo failed.");
 // Switch between two ordinary explicit text-store contexts while an
 // unfinished composition exists in the first. The first key in the new
 // field must not be discarded or appended to the previous composition.
 HWND second=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL,
                             16,65,670,180,w,reinterpret_cast<HMENU>(106),GetModuleHandleW(nullptr),nullptr);
 if(!second||FAILED(set_scope(second,IS_TEXT)))return report(29,"FAIL: second ordinary control unavailable.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"ghb")||!equals(normal,L"ghb"))return report(29,"FAIL: first isolated field did not receive unfinished synthetic text.");
 SetFocus(second);pump(250);
 if(GetFocus()!=second||!enter_test(w)||!equals(second,L"привет ")||!equals(normal,L"ghb"))
   return report(30,"FAIL: first token in a new ordinary context missed or changed the previous field.");
 if(!send_key(w,VK_F8)||!equals(second,L"ghbdtn ")||!equals(normal,L"ghb"))
   return report(31,"FAIL: new context undo changed unexpected text.");
 SetFocus(normal);set_scope(second,IS_DEFAULT);DestroyWindow(second);pump(250);
 out<<"PASS: two explicit ordinary RichEdit contexts, first token after focus switch and isolated F8; previous unfinished text unchanged.\n";
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello ")||!equals(normal,L"Hello ")||!send_key(w,VK_F8)||!equals(normal,L"hello "))
   return report(32,"FAIL: empty ordinary field initial capital or exact undo failed.");
 SetWindowTextW(normal,L"prefix ");SetFocus(normal);SendMessageW(normal,EM_SETSEL,7,7);pump(250);
 if(!enter(w,"hello ")||!equals(normal,L"prefix hello "))
   return report(33,"FAIL: normal word in nonempty field was unexpectedly capitalized.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"const ")||!equals(normal,L"const "))
   return report(34,"FAIL: source-code-like opening was changed.");
 out<<"PASS: empty ordinary RichEdit first-word capital, exact F8 and conservative nonempty/code refusals.\n";
 // Literal observed punctuation and Space stay inside the exact owned range.
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello world")||!send_key(w,VK_OEM_PERIOD)||!equals(normal,L"Hello world.")||
    !send_key(w,VK_SPACE)||!equals(normal,L"Hello world. ")||!enter(w,"next ")||
    !equals(normal,L"Hello world. Next ")||!send_key(w,VK_F8)||!equals(normal,L"Hello world. next "))
   return report(35,"FAIL: observed period/Space did not capitalize next word or preserve exact undo.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello world")||!send_shift_letter(w,'1')||!enter(w," next ")||!equals(normal,L"Hello world! Next "))
   return report(36,"FAIL: observed exclamation/Space did not capitalize next word.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello world")||!send_shift_letter(w,VK_OEM_2)||!enter(w," next ")||!equals(normal,L"Hello world? Next "))
   return report(37,"FAIL: observed question/Space did not capitalize next word.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello")||!send_key(w,VK_OEM_PERIOD)||!enter(w,"example ")||!equals(normal,L"hello.example "))
   return report(38,"FAIL: punctuation without following Space changed a domain-like fragment.");
 SetWindowTextW(normal,L"prefix. ");SetFocus(normal);SendMessageW(normal,EM_SETSEL,8,8);pump(250);
 if(!enter(w,"next ")||!equals(normal,L"prefix. next "))
   return report(39,"FAIL: unobserved document punctuation capitalized new text.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello world")||!send_key(w,VK_OEM_PERIOD)||!send_key(w,VK_SPACE)||
    !send_key(w,VK_HOME)||!send_key(w,VK_END)||!enter(w,"next ")||!equals(normal,L"Hello world. next "))
   return report(40,"FAIL: caret navigation did not invalidate sentence proof.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello")||!send_key(w,VK_OEM_PERIOD)||!equals(normal,L"hello.")||
    !send_key(w,VK_SPACE)||!equals(normal,L"Hello. ")||!send_key(w,VK_F8)||!equals(normal,L"hello. "))
   return report(41,"FAIL: complete first one-word sentence or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello")||!send_key(w,VK_OEM_PERIOD)||!enter(w," next ")||
    !equals(normal,L"Hello. Next "))
   return report(42,"FAIL: consecutive one-word sentences failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello")||!send_key(w,VK_OEM_COMMA)||!equals(normal,L"hello,")||
    !enter(w," next ")||!equals(normal,L"Hello, next "))
   return report(43,"FAIL: physical comma was lost or next word capitalized.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello world")||!send_shift_letter(w,VK_OEM_1)||!enter(w," next ")||
    !equals(normal,L"Hello world: next "))
   return report(44,"FAIL: physical colon was lost or next word capitalized.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"hello")||!send_shift_letter(w,'2')||!enter(w,"ghbdtn ")||
    !equals(normal,L"hello@ghbdtn "))
   return report(45,"FAIL: literal @ or adjoining email-like token was changed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"path")||!send_key(w,VK_OEM_2)||!enter(w,"ghbdtn ")||
    !equals(normal,L"path/ghbdtn "))
   return report(46,"FAIL: literal slash or adjoining path-like token was changed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"git checkout ghbdtn ")||!equals(normal,L"git checkout ghbdtn "))
   return report(47,"FAIL: explicit technical line was changed.");
 if(!send_key(w,VK_RETURN))return report(48,"FAIL: technical-line Enter could not be delivered.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"ghbdtn ")||!equals(normal,L"привет "))
   return report(49,"FAIL: ordinary fresh input did not resume after technical-line Enter.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"ghtdtn ")||!equals(normal,L"привет ")||!send_key(w,VK_F8)||!equals(normal,L"ghtdtn "))
   return report(50,"FAIL: combined wrong layout and curated typo, or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"yjhvfkmyj ")||!equals(normal,L"нормально ")||!send_key(w,VK_F8)||!equals(normal,L"yjhvfkmyj "))
   return report(51,"FAIL: independent Smart frequency layout correction or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"pepole ")||!equals(normal,L"People ")||!send_key(w,VK_F8)||!equals(normal,L"pepole "))
   return report(52,"FAIL: unique Smart adjacent swap or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"computerr ")||!equals(normal,L"Computer ")||!send_key(w,VK_F8)||!equals(normal,L"computerr "))
   return report(53,"FAIL: unique Smart repeated letter or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"unde rstand "))return report(54,"FAIL: synthetic split input not delivered.");
 if(!equals(normal,L"Understand ")){
   if(equals(normal,L"understand "))return report(54,"FAIL: split joined but fresh initial capital missing.");
   if(equals(normal,L"unde rstand "))return report(54,"FAIL: split remained literal.");
   return report(54,"FAIL: unexpected synthetic split result.");
 }
 if(!send_key(w,VK_F8)||!equals(normal,L"unde rstand "))return report(54,"FAIL: exact split undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"docment ")||!equals(normal,L"Document ")||!send_key(w,VK_F8)||!equals(normal,L"docment "))
   return report(55,"FAIL: exact Smart missing internal letter or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"accdess ")||!equals(normal,L"Access ")||!send_key(w,VK_F8)||!equals(normal,L"accdess "))
   return report(57,"FAIL: exact Smart extra neighboring letter or exact undo failed.");
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter(w,"cghjcbk ult "))return report(56,"FAIL: synthetic comma input not delivered.");
 if(!equals(normal,L"спросил, где "))return report(56,"FAIL: exact layout plus contextual comma.");
 if(!send_key(w,VK_F8)||!equals(normal,L"спросил ult "))return report(56,"FAIL: exact comma/layout undo.");
 out<<"PASS: observed .!?+Space sentences, one-word start, F8, existing/domain/navigation refusals; literal comma, colon, @ and slash preserved; explicit technical line passive; combined layout and typo with undo; independent Smart frequency layout, adjacent swap, repeated letter, split join, missing letter, extra neighboring letter and contextual comma.\n";


 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);

 // Exercise Space after an ordinary prefix in a separate executable.
 // Fresh scope and the exact owned range remain mandatory.
 {
   ComPtr<ITfInputProcessorProfiles> languages;
   bool available=false;
   if(SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf())))){
     LANGID* list=nullptr;ULONG count=0;
     if(SUCCEEDED(languages->GetLanguageList(&list,&count))&&list){
       for(ULONG i=0;i<count;++i)if(list[i]==LangRu)available=true;
       CoTaskMemFree(list);
     }
   }
   if(available){
     auto active_is=[&](LANGID code,const GUID& profile){LANGID current=0;TF_INPUTPROCESSORPROFILE a{};return SUCCEEDED(languages->GetCurrentLanguage(&current))&&current==code&&SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&a))&&a.clsid==CLSID_CybType&&a.guidProfile==profile;};
     // The actual Russian profile receives both words under a proven empty
     // ordinary RichEdit store, then under a synthetic nonempty prefix.
     // No prior-document text is read by this rule.
     if(FAILED(languages->ChangeCurrentLanguage(LangRu))||
        FAILED(profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangRu,CLSID_CybType,ProfileRu,nullptr,TF_IPPMF_FORSESSION)))return report(58,"FAIL: Russian profile test activation.");
     pump(400);if(!active_is(LangRu,ProfileRu))return report(58,"FAIL: Russian test profile not active.");
     SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
     if(!enter(w,"ghbdtn rjkktub ")||!equals(normal,L"Привет, коллеги ")||
        !send_key(w,VK_F8)||!equals(normal,L"Привет коллеги "))return report(59,"FAIL: proven initial greeting comma or exact undo.");
     SetWindowTextW(normal,L"Это ");SetFocus(normal);SendMessageW(normal,EM_SETSEL,4,4);pump(250);
     if(!enter(w,"ghbdtn rjkktub ")||!equals(normal,L"Это привет коллеги "))return report(60,"FAIL: ambiguous noninitial greeting comma.");
     if(FAILED(languages->ChangeCurrentLanguage(LangEn))||
        FAILED(profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION)))return report(61,"FAIL: restore English after greeting test.");
     pump(400);if(!active_is(LangEn,ProfileEn))return report(61,"FAIL: English test profile not restored.");
     out<<"PASS: actual RichEdit greeting comma only at positively proven beginning, exact F8 and mid-line literal.\n";
     HANDLE layout=cybtype::create_layout_event(),instant=cybtype::create_instant_event();
     struct Guard{HANDLE a,b;~Guard(){for(auto h:{a,b})if(h){cybtype::set_enabled(h,false);CloseHandle(h);}}} guard{layout,instant};
     if(!layout||!instant||!cybtype::set_enabled(layout,true)||!cybtype::set_enabled(instant,true))return report(13,"FAIL: generic Space toggles unavailable.");

     SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
     if(!enter(w,"hello ghbdtn ")||!equals(normal,L"Hello привет ")||!active_is(LangRu,ProfileRu))return report(14,"FAIL: generic Space after prefix did not switch EN to RU.");
     if(!send_shift(w)||!equals(normal,L"Hello привет ")||!active_is(LangRu,ProfileRu)||
        !send_shift(w)||!equals(normal,L"Hello ghbdtn ")||!active_is(LangEn,ProfileEn))return report(15,"FAIL: double Shift after generic Space did not restore exact text and language.");
     SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
     if(!enter_test(w)||!active_is(LangRu,ProfileRu))return report(16,"FAIL: generic Space repeat did not switch.");
     SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
     if(!enter(w,"ghbdtn hello ")||!equals(normal,L"Привет hello ")||!active_is(LangEn,ProfileEn)||
        !send_key(w,VK_F8)||!equals(normal,L"Привет руддщ ")||!active_is(LangRu,ProfileRu))return report(17,"FAIL: generic reverse prefix Space and F8 did not restore exact text and language.");
     if(languages->ChangeCurrentLanguage(LangEn)!=S_OK||!active_is(LangEn,ProfileEn))return report(18,"FAIL: could not reset the synthetic language.");
     out<<"PASS: unlisted executable, prefix Space in both directions, double Shift and F8 restore exact range and language.\n";
     // Separate standard Win32 EDIT, not RichEdit, with an explicit request
     // for ordinary text. The actual store may still fail to expose InputScope
     // or the range across commit. Never treat a missing capability as success.
     HWND plain=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL,
                               16,65,670,180,w,reinterpret_cast<HMENU>(105),GetModuleHandleW(nullptr),nullptr);
     if(!plain)return report(19,"FAIL: could not create standard EDIT test surface.");
     if(SUCCEEDED(set_scope(plain,IS_TEXT))){
       SetFocus(plain);pump(300);
       if(GetFocus()!=plain||!enter_test(w))return report(20,"FAIL: could not deliver input to isolated standard EDIT.");
       if(active_is(LangRu,ProfileRu)){
         if(!equals(plain,L"привет "))return report(21,"FAIL: standard EDIT switched without exact corrected text.");
         if(!send_key(w,VK_F8))return report(22,"FAIL: standard EDIT undo input not delivered.");
         if(equals(plain,L"ghbdtn ")&&active_is(LangEn,ProfileEn))out<<"PASS: non-RichEdit standard EDIT instant Space and exact TSF undo.\n";
         else if(equals(plain,L"привет ")&&active_is(LangRu,ProfileRu))out<<"LIMITATION: non-RichEdit store switches but exact range does not survive profile transition; no stale undo.\n";
         else return report(23,"FAIL: non-RichEdit undo modified unexpected text or profile.");
       }else if(active_is(LangEn,ProfileEn)){
         if(!send_key(w,VK_RETURN))return report(24,"FAIL: standard EDIT commit input not delivered.");
         const bool corrected=equals(plain,L"привет ")||equals(plain,L"привет \r\n")||equals(plain,L"привет \n");
         const bool raw=equals(plain,L"ghbdtn ")||equals(plain,L"ghbdtn \r\n")||equals(plain,L"ghbdtn \n");
         if(!corrected&&!raw)return report(25,"FAIL: standard EDIT changed text unexpectedly.");
         if(raw&&!active_is(LangEn,ProfileEn))return report(26,"FAIL: uncorrected standard EDIT changed input language.");
         out<<(corrected?"LIMITATION: non-RichEdit standard EDIT corrected at commit but instant Space was unavailable.\n":"LIMITATION: non-RichEdit standard EDIT passed through; explicit usable scope/range was not available.\n");
       }else return report(27,"FAIL: standard EDIT activated an unexpected language.");
     }else out<<"LIMITATION: standard EDIT could not advertise ordinary scope.\n";
     SetFocus(normal);set_scope(plain,IS_DEFAULT);DestroyWindow(plain);pump(250);
     if(!active_is(LangEn,ProfileEn)&&(languages->ChangeCurrentLanguage(LangEn)!=S_OK||!active_is(LangEn,ProfileEn)))return report(28,"FAIL: could not restore English after standard EDIT test.");
   }else out<<"LIMITATION: Russian profile unavailable for generic Space acceptance.\n";
 }
 auto raw_field=[&](HWND field){SetWindowTextW(field,L"");SetFocus(field);pump(250);return GetFocus()==field&&enter_test(w)&&equals(field,L"ghbdtn ");};
 if(!raw_field(password)||!raw_field(default_field)||!raw_field(url_field))
   return report(5,"FAIL: masked, ambiguous IS_DEFAULT or URL field was not passed through.");
 std::string bytes;
 if(cybtype::read_exclusions_file(bytes)!=cybtype::ConfigStatus::Missing)return report(6,"FAIL: exclusion test requires empty settings path; no existing settings changed.");
 std::uint32_t line=0;
 if(cybtype::save_exclusions_file("C:\\unsafe.exe",line)||line!=1)return report(7,"FAIL: invalid exclusion pathname was accepted.");
 if(!cybtype::save_exclusions_file("CYBTYPEGENERICPROBE.EXE\n",line))return report(8,"FAIL: could not save synthetic exclusion.");
 struct Cleanup{std::wstring path;~Cleanup(){if(!path.empty())DeleteFileW(path.c_str());}} cleanup{cybtype::exclusions_path(false)};
 pump(700);
 if(!raw_field(normal))return report(9,"FAIL: application exclusion did not prevent correction.");
 if(!DeleteFileW(cleanup.path.c_str()))return report(10,"FAIL: could not remove only synthetic exclusion.");
 cleanup.path.clear();pump(700);
 SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
 if(!enter_test(w)||!equals(normal,L"привет ")||!send_key(w,VK_F8)||!equals(normal,L"ghbdtn "))return report(11,"FAIL: removal of exclusion did not restore correction.");
 cybtype::set_enabled(permit,false);
 if(!raw_field(normal))return report(12,"FAIL: pause did not preserve input in unlisted process.");
 return report(0,"PASS: opt-in real TSF input in a previously unlisted executable; correction and F8, private/default/URL fields, exact case-insensitive app exclusion, removal and pause verified.");
}
// Only a CI-owned foreground window and two exact stock keyboard layouts.
// These tests intentionally expect literal input, not CybType correction.
int stock_layout_acceptance(HWND w){
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(_wcsicmp(ci,L"true")!=0)return 77;
 std::ofstream out("stock-layout-acceptance.txt",std::ios::trunc);
 const auto report=[&](int rc,const char* text){out<<text<<"\n";out.flush();return rc;};
 pump(250);SetForegroundWindow(w);SetFocus(normal);pump(250);
 if(!normal||GetForegroundWindow()!=w||GetFocus()!=normal)return report(77,"SKIP: isolated stock-layout focus unavailable.");
 ComPtr<ITfInputProcessorProfiles> languages;ComPtr<ITfInputProcessorProfileMgr> profiles;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf())))||
    FAILED(languages.As(&profiles)))return report(1,"FAIL: stock profile manager unavailable.");
 const auto stock_is=[&](LANGID lang){
   TF_INPUTPROCESSORPROFILE active{};LANGID current=0;
   const auto hkl=reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0));
   return SUCCEEDED(languages->GetCurrentLanguage(&current))&&current==lang&&
       SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active))&&
       active.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&active.clsid!=CLSID_CybType&&
       LOWORD(hkl)==lang&&HIWORD(hkl)==lang;
 };
 const auto select=[&](LANGID lang){
   if(GetForegroundWindow()!=w||GetFocus()!=normal)return false;
   ComPtr<IEnumTfInputProcessorProfiles> list;
   if(FAILED(profiles->EnumProfiles(lang,list.GetAddressOf()))||!list)return false;
   TF_INPUTPROCESSORPROFILE row{};ULONG got=0;HKL chosen=nullptr;unsigned count=0;
   while(list->Next(1,&row,&got)==S_OK&&got==1){
     if(++count>256)return false;
     const auto hkl=reinterpret_cast<ULONG_PTR>(row.hkl);
     if(row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&LOWORD(hkl)==lang&&HIWORD(hkl)==lang)chosen=row.hkl;
   }
   if(!chosen)return false;
   LANGID current=0;
   if(FAILED(languages->GetCurrentLanguage(&current))||
      (current!=lang&&FAILED(languages->ChangeCurrentLanguage(lang))))return false;
   if(FAILED(profiles->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT,lang,CLSID_NULL,GUID_NULL,chosen,TF_IPPMF_FORSESSION)))return false;
   pump(350);
   return GetForegroundWindow()==w&&GetFocus()==normal&&stock_is(lang);
 };
 // Verify the exact ordinary keyboard before every synthetic input and after
 // it. Nothing is sent outside this window and no live user fields are read.
 if(!select(LangEn))return report(77,"SKIP: ordinary en-US keyboard unavailable.");
 if(!enter(w,"ghbdtn ")||!equals(normal,L"ghbdtn ")||!stock_is(LangEn))
   return report(2,"FAIL: stock EN changed text or language.");
 out<<"PASS: standard EN entered literal ghbdtn and retained stock keyboard.\n";
 SetWindowTextW(normal,L"");SetFocus(normal);pump(100);
 if(!select(LangRu))return report(77,"SKIP: standard ru-RU keyboard unavailable; EN only confirmed.");
 if(!enter(w,"hello ")||!equals(normal,L"руддщ ")||!stock_is(LangRu))
   return report(3,"FAIL: stock RU changed text or language.");
 out<<"PASS: standard RU entered literal Russian mapping and retained stock keyboard.\n";
 if(!select(LangEn))return report(4,"FAIL: could not return to ordinary EN.");
 return report(0,"PASS: both exact stock keyboards, EN to RU to EN, ordinary input unchanged.");
}
int post_uninstall(HWND w){
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(_wcsicmp(ci,L"true")!=0)return 77;
 std::ofstream out("post-uninstall.txt",std::ios::trunc);
 pump(250);SetForegroundWindow(w);SetFocus(normal);pump(250);
 if(GetForegroundWindow()!=w||GetFocus()!=normal||LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0)))!=LangEn){
   out<<"SKIP: ordinary English editor/focus not confirmed after uninstall.\n";return 77;
 }
 if(!enter_test(w)||!equals(normal,L"ghbdtn ")){
   out<<"FAIL: ordinary typing did not pass through after uninstall.\n";return 1;
 }
 out<<"PASS: ordinary Windows typing unchanged after uninstall.\n";return 0;
}
int acceptance(HWND w){
 std::ofstream out("ui-acceptance.txt",std::ios::trunc);
 const auto report=[&](int rc,const char* message){out<<message<<"\n";out.flush();return rc;};
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(_wcsicmp(ci,L"true")!=0)return report(77,"SKIP: synthetic acceptance is only enabled on hosted CI.");
 if(!normal||!scope_initialized)return report(77,"SKIP: the runner could not set the probe InputScope.");
 pump(250);SetForegroundWindow(w);SetFocus(normal);pump(250);
 if(GetForegroundWindow()!=w||GetFocus()!=normal)return report(77,"SKIP: no interactive foreground desktop for the isolated probe.");
 HANDLE permit=cybtype::create_control_event();if(!permit)return report(1,"FAIL: could not create session permission.");
 cybtype::set_enabled(permit,true);
 cybtype::JournalSession journal;cybtype::JournalData stats{};
 if(!journal.open()){CloseHandle(permit);return report(1,"FAIL: could not create private synthetic journal.");}
 cybtype::journal_record(cybtype::JournalKind::Layout);
 if(!journal.snapshot(stats)||stats.enabled||stats.size){CloseHandle(permit);return report(1,"FAIL: journal was not disabled by default.");}
 if(!journal.reset(true)){CloseHandle(permit);return report(1,"FAIL: synthetic journal opt-in failed.");}
 for(DWORD i=0;i<105;++i)cybtype::journal_record(cybtype::JournalKind::Correction);
 if(!journal.snapshot(stats)||stats.size!=100||stats.totals[1]!=105||stats.next!=5||!journal.reset(true)){
   CloseHandle(permit);return report(1,"FAIL: bounded synthetic ring/clear test.");
 }
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
 if(SUCCEEDED(hr))hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
 pump(400);
 TF_INPUTPROCESSORPROFILE active{};if(SUCCEEDED(hr))hr=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active);
 int rc=0;const char* reason="PASS: layout repair, undo, split repair, moved-caret safety, private field, pause, personal rules, displayed Tab suggestion and opt-in metadata journal in synthetic Windows probe.";
 if(FAILED(hr)||active.clsid!=CLSID_CybType){rc=77;reason="SKIP: Windows did not activate the test TSF profile in this runner session.";}
 else if(GetForegroundWindow()!=w||GetFocus()!=normal){rc=77;reason="SKIP: focus not retained after activating TSF.";}
 else if(!enter_test(w)){rc=77;reason="SKIP: synthetic keys could not be delivered to the owned test window.";}
 else if(!equals(normal,L"привет ")){rc=2;reason="FAIL: real input in ordinary test field was not converted.";}
 else if(!send_key(w,VK_F8)||!equals(normal,L"ghbdtn ")){rc=3;reason="FAIL: undo did not restore the synthetic word.";}
 else{
   SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
   if(!enter(w,"keybo ard ")||!equals(normal,L"keyboard ")){rc=7;reason="FAIL: real two-part word repair did not join the synthetic word.";}
   else if(!send_key(w,VK_HOME)||!send_key(w,VK_F8)||!equals(normal,L"keyboard ")){rc=8;reason="FAIL: moving the caret did not preserve text during undo.";}
   if(!rc){
   SetFocus(password);pump(200);
   if(GetFocus()!=password||!enter_test(w)||!equals(password,L"ghbdtn ")){rc=4;reason="FAIL: masked field did not preserve the synthetic raw text.";}
   else{
     cybtype::set_enabled(permit,false);SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
     if(GetFocus()!=normal||!enter_test(w)||!equals(normal,L"ghbdtn ")){rc=5;reason="FAIL: pause did not preserve the synthetic raw text.";}
   }
   }
 }
 if(!rc){
   if(!journal.snapshot(stats)||stats.size!=3||stats.totals[0]!=1||stats.totals[1]!=1||stats.totals[2]!=0||stats.totals[3]!=1){
     rc=19;reason="FAIL: unexpected journal entry from protected field, pause, or real correction.";
   }
 }
 if(!rc){
   std::string existing;
   if(cybtype::read_personal_file(existing)!=cybtype::ConfigStatus::Missing){rc=9;reason="FAIL: synthetic personal test requires an empty settings location; no changes made.";}
   else{
     std::uint32_t error=0;
     const std::string config="word|cybtypefixture\nexception|ghbdtn\nshortcut|dbr|Добрый день\n";
     if(!cybtype::save_personal_file(config,error)){rc=10;reason="FAIL: could not save synthetic personal dictionary.";}
     else{
       const auto path=cybtype::personal_path(false);
       struct Cleanup{std::wstring path;~Cleanup(){if(!path.empty())DeleteFileW(path.c_str());}} cleanup{path};
       cybtype::set_enabled(permit,true);SetWindowTextW(normal,L"");SetFocus(normal);pump(1400);
       if(!enter_test(w)||!equals(normal,L"ghbdtn ")){rc=11;reason="FAIL: personal exception did not preserve the synthetic word.";}
       else {
         send_key(w,VK_RETURN);SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
         if(!enter(w,"dbr ")||!equals(normal,L"Добрый день ")){rc=12;reason="FAIL: personal shortcut did not expand into the active editor.";}
         else if(!send_key(w,VK_F8)||!equals(normal,L"dbr ")){rc=13;reason="FAIL: undo did not restore the synthetic shortcut.";}
         else{
           SetWindowTextW(normal,L"");SetFocus(normal);pump(250);
           if(!enter(w,"cybty")){rc=14;reason="FAIL: could not enter suggestion prefix.";}
           else {
             HWND pop=FindWindowW(L"CybSpark.CybType.Suggestion.Preview",nullptr);
             DWORD pid=0;if(pop)GetWindowThreadProcessId(pop,&pid);
             wchar_t label[96]{};if(pop&&pid==GetCurrentProcessId())GetWindowTextW(pop,label,96);
             if(!pop||pid!=GetCurrentProcessId()||!IsWindowVisible(pop)||
                std::wstring_view(label).find(L"cybtypefixture")==std::wstring_view::npos){
               rc=15;reason="FAIL: personal completion was not visibly displayed in the probe.";
             }
             else if(!send_key(w,VK_TAB)||!equals(normal,L"cybtypefixture")){
               rc=16;reason="FAIL: Tab did not accept the displayed synthetic personal word.";
             }
             else if(!send_key(w,VK_F8)||!equals(normal,L"cybty")){
               rc=17;reason="FAIL: undo did not restore the typed prefix.";
             }
             else {
               SetFocus(password);SetWindowTextW(password,L"");pump(250);
               if(!enter(w,"dbr ")||!equals(password,L"dbr ")){
                 rc=18;reason="FAIL: protected field did not preserve synthetic personal abbreviation.";
               }
             }
           }
         }
       }
     }
   }
 }
 if(!rc){
   if(!journal.snapshot(stats)||stats.size!=7||stats.totals[0]!=1||stats.totals[1]!=2||stats.totals[2]!=1||stats.totals[3]!=3){
     out<<"journal actual: size="<<stats.size<<" layout="<<stats.totals[0]<<" correction="<<stats.totals[1]<<" completion="<<stats.totals[2]<<" undo="<<stats.totals[3]<<"\n";
     rc=20;reason="FAIL: actual correction/completion/undo journal counts differ.";
   }else if(!journal.reset(false)){rc=21;reason="FAIL: disabling journal did not clear it.";}
   else{
     cybtype::journal_record(cybtype::JournalKind::Layout);
     if(!journal.snapshot(stats)||stats.enabled||stats.size||stats.totals[0]||stats.totals[1]||stats.totals[2]||stats.totals[3]){
       rc=22;reason="FAIL: disabled journal allowed event or retained data.";
     }else out<<"PASS: 100-event bound, disabled by default, clear and disable; exactly seven real correction/undo events, no protected or paused inputs.\n";
   }
 }
 // Two released solo Shift presses use the same guarded undo as F8.
 // A single, mismatched Shift or different field must not undo.
 if(!rc){
   SetFocus(normal);send_key(w,VK_RETURN);SetWindowTextW(normal,L"");pump(300);
   if(!enter_test(w)||!equals(normal,L"привет ")||!send_shift(w)||!equals(normal,L"привет ")||
      !send_shift(w)||!equals(normal,L"ghbdtn ")){
     rc=40;reason="FAIL: real double Shift in active composition did not undo; single Shift must not undo.";
   }else{
     SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
     if(!enter_test(w)||!equals(normal,L"привет ")||!send_shift(w)||!send_shift(w,true)||!equals(normal,L"привет ")){
       rc=41;reason="FAIL: different physical Shift keys caused undo.";
     }else{
       send_key(w,VK_RETURN);SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
       if(!enter_test(w)||!send_shift(w)||!send_shift_letter(w,'A')||!equals(normal,L"привет A")||
          !send_shift(w)||!equals(normal,L"привет A")){
         rc=43;reason="FAIL: actual Shift+letter was consumed or caused unintended undo.";
       }else{
         SetFocus(password);SetWindowTextW(password,L"");pump(200);
         if(!enter_test(w)||!send_shift(w)||!send_shift(w)||!equals(password,L"ghbdtn ")||!equals(normal,L"привет A")){
           rc=42;reason="FAIL: double Shift affected a private field or previous editor.";
         }else out<<"PASS: actual double solo Shift undid active correction; single/mixed Shift, uppercase chord and private field unchanged.\n";
       }
     }
   }
 }
 // The opt-in profile switch is tested in the same isolated ordinary
 // field, after earlier personal-rule test fixture was removed.
 if(!rc){
   SetFocus(normal);send_key(w,VK_RETURN);SetWindowTextW(normal,L"");pump(1400);
   ComPtr<ITfInputProcessorProfiles> languages;
   HRESULT lr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf()));
   LANGID before=0;bool installed=false;
   if(SUCCEEDED(lr)&&SUCCEEDED(languages->GetCurrentLanguage(&before))){
     LANGID* list=nullptr;ULONG count=0;
     if(SUCCEEDED(languages->GetLanguageList(&list,&count))&&list){
       for(ULONG i=0;i<count;++i)if(list[i]==LangRu)installed=true;
       CoTaskMemFree(list);
     }
   }
   auto active_is=[&](LANGID expected,const GUID& profile){
     LANGID code=0;TF_INPUTPROCESSORPROFILE a{};
     return languages&&SUCCEEDED(languages->GetCurrentLanguage(&code))&&code==expected&&
         SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&a))&&a.clsid==CLSID_CybType&&a.guidProfile==profile;
   };
   if(installed&&before==LangEn&&GetForegroundWindow()==w&&GetFocus()==normal){
     HANDLE auto_switch=cybtype::create_layout_event();
     if(!auto_switch){rc=23;reason="FAIL: auto-language session toggle not available.";}
     else {
       // Off by default, then opt in. Undo must leave English unchanged.
       if(cybtype::auto_layout()||!cybtype::set_enabled(auto_switch,true)){rc=24;reason="FAIL: auto-language did not start off or could not enable.";}
       else if(!enter_test(w)||!equals(normal,L"привет ")||!active_is(LangEn,ProfileEn)||!send_key(w,VK_F8)||!equals(normal,L"ghbdtn ")||!active_is(LangEn,ProfileEn)){
         rc=25;reason="FAIL: auto-language opt-in did not preserve F8 before commit.";
       }else{
         SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
         if(!enter_test(w)||!equals(normal,L"привет ")||!send_key(w,VK_RETURN)||!active_is(LangRu,ProfileRu)){
           LANGID current=0;languages->GetCurrentLanguage(&current);out<<"auto-layout actual language="<<std::hex<<current<<"\n";
           rc=26;reason="FAIL: committing the layout repair did not activate the Russian CybType profile.";
         }else{
           SetWindowTextW(normal,L"");SetFocus(normal);pump(300);
           if(!enter(w,"hello")||!equals(normal,L"руддщ")||!send_key(w,VK_SPACE)||!equals(normal,L"hello ")||!send_key(w,VK_RETURN)||!active_is(LangEn,ProfileEn)){
             rc=27;reason="FAIL: reverse actual Russian-to-English profile switch was not verified.";
           }else {
             // A normal first word remains in the same owned composition.
             // Only the final repaired word determines the desired language.
             SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
             if(!enter(w,"hello ghbdtn ")||!equals(normal,L"Hello привет ")||!active_is(LangEn,ProfileEn)||
                !send_key(w,VK_RETURN)||!active_is(LangRu,ProfileRu)){
               rc=38;reason="FAIL: corrected final word after unchanged English prefix did not switch.";
             }else{
               SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
               if(!enter(w,"ghbdtn hello ")||!equals(normal,L"Привет hello ")||!active_is(LangRu,ProfileRu)||
                  !send_key(w,VK_RETURN)||!active_is(LangEn,ProfileEn)){
                 rc=39;reason="FAIL: corrected final word after unchanged Russian prefix did not switch.";
               }else out<<"PASS: actual profile transitions after an unchanged prefix in both directions.\n";
             }
             SetFocus(password);SetWindowTextW(password,L"");pump(200);
             if(!rc&&(!enter_test(w)||!equals(password,L"ghbdtn ")||!send_key(w,VK_RETURN)||!active_is(LangEn,ProfileEn))){
               rc=28;reason="FAIL: enabling profile switching affected a protected field.";
             }else if(!rc)out<<"PASS: actual English -> Russian -> English CybType profile transitions after Enter; F8 before Enter and private field preserved.\n";
           }
         }
       }
       if(!rc){
         HANDLE instant=cybtype::create_instant_event();
         if(!instant||!cybtype::set_enabled(instant,true)){rc=29;reason="FAIL: instant session toggle unavailable.";}
         else {
#ifdef CYBTYPE_TEST_DIAGNOSTICS
           // Real regression fixture: keep the exact focused RichEdit HWND,
           // send Space-down, then change its advertised scope before key-up.
           // The diagnostic counter lives in the loaded TSF DLL, not this exe.
           {
             SetFocus(normal);SetWindowTextW(normal,L"");pump(300);
             HMODULE dll=GetModuleHandleW(L"CybTypeTsf.dll");
             auto counts=diagnostic_counter_reader(dll);
             if(!counts)out<<"Required test-only diagnostic export missing.\n";
             unsigned beforeCount[64]{},queuedCount[64]{},afterCount[64]{};
             auto part=[&](DWORD flags){if(GetForegroundWindow()!=w||GetFocus()!=normal)return false;INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wVk=VK_SPACE;in.ki.dwFlags=flags;bool ok=SendInput(1,&in,sizeof(INPUT))==1;pump(100);return ok&&GetForegroundWindow()==w&&GetFocus()==normal;};
             bool sent=counts&&enter(w,"ghbdtn")&&counts(beforeCount,64)==Count&&part(0);
             bool queued=sent&&counts(queuedCount,64)==Count&&queuedCount[TransitionQueued]>beforeCount[TransitionQueued];
             bool flipped=sent&&SUCCEEDED(set_scope(normal,IS_PRIVATE));
             bool released=sent&&part(KEYEVENTF_KEYUP); // always release the synthetic key
             bool inspected=counts&&counts(afterCount,64)==Count;
             bool denied=inspected&&afterCount[TransitionFired]>queuedCount[TransitionFired]&&afterCount[TransitionRejected]>queuedCount[TransitionRejected]&&afterCount[NativeAnchorAttempt]==queuedCount[NativeAnchorAttempt]&&afterCount[InstantSwitched]==queuedCount[InstantSwitched]&&active_is(LangEn,ProfileEn);
             bool restored=SUCCEEDED(set_scope(normal,IS_TEXT));
             if(!sent||!queued||!flipped||!released||!denied||!restored){rc=37;reason="FAIL: fresh-scope regression did not prove same-HWND private transition blocks native anchor/switch.";}
             else out<<"PASS: same-HWND private scope at Space key-up prevents native anchor and profile switch.\n";
           }
#endif
           if(!rc){
           SetFocus(normal);SetWindowTextW(normal,L"");pump(300);
           bool entered=enter_test(w);pump(200);bool word_ok=equals(normal,L"привет "),language_ok=active_is(LangRu,ProfileRu);
           if(entered&&word_ok&&!language_ok&&active_is(LangEn,ProfileEn)){
             if(!send_key(w,VK_F8)||!equals(normal,L"привет ")||!active_is(LangEn,ProfileEn)){
               rc=30;reason="FAIL: declined fresh-scope switch retained a stale committed undo.";
             }else out<<"LIMITATION: RichEdit instant Space switch unavailable under fresh scope; corrected text committed, no profile switch or stale undo.\n";
           }else if(!entered||!word_ok||!language_ok){
             rc=30;reason="FAIL: instant Space did not produce corrected text or safe expected profile.";
           }else if(!send_key(w,VK_F8)||!equals(normal,L"ghbdtn ")||!active_is(LangEn,ProfileEn)){
             rc=31;reason="FAIL: F8 after Space did not restore exact word and prior profile.";
           }else{
             SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
             if(!enter_test(w)||!equals(normal,L"привет ")||!active_is(LangRu,ProfileRu)){
               rc=32;reason="FAIL: second instant layout repair did not switch.";
             }else if(!send_key(w,VK_HOME)||!send_key(w,VK_F8)||!equals(normal,L"привет ")||!active_is(LangRu,ProfileRu)){
               rc=33;reason="FAIL: moving caret did not invalidate committed undo.";
             }else{
               SetWindowTextW(normal,L"");SetFocus(normal);pump(200);
               if(!enter(w,"hello")||!equals(normal,L"руддщ")||!send_key(w,VK_SPACE)||!equals(normal,L"hello ")||!active_is(LangEn,ProfileEn)){
                 rc=34;reason="FAIL: reverse instant profile transition failed.";
               }else if(!send_key(w,VK_F8)||!equals(normal,L"руддщ ")||!active_is(LangRu,ProfileRu)){
                 rc=35;reason="FAIL: reverse F8 did not restore word and profile.";
               }else{
                 SetFocus(password);SetWindowTextW(password,L"");pump(200);
                 if(!enter(w,"hello ")||!equals(password,L"руддщ ")||!active_is(LangRu,ProfileRu)){
                   rc=36;reason="FAIL: instant mode affected private field or profile.";
                 }else out<<"PASS: instant Space profile switching in both directions, F8 restored committed word and prior profile, moved caret and private field safe.\n";
               }
             }
           }
           }
         }
         if(instant){cybtype::set_enabled(instant,false);CloseHandle(instant);}
       }
       cybtype::set_enabled(auto_switch,false);CloseHandle(auto_switch);
       if(!active_is(LangEn,ProfileEn)){
         languages->ChangeCurrentLanguage(LangEn);profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
       }
     }
   }else out<<"SKIP: auto-language transition not verified because Russian language or initial focus/profile was unavailable.\n";
 }
 cybtype::set_enabled(permit,false);CloseHandle(permit);
#ifdef CYBTYPE_TEST_DIAGNOSTICS
 // Query the in-process synthetic-test counters. No text is output.
 HMODULE dll=GetModuleHandleW(L"CybTypeTsf.dll");
 if(!dll)out<<"diagnostics: TSF DLL not loaded in this process\n";
 else{
   auto f=diagnostic_counter_reader(dll);
   unsigned values[64]{};unsigned n=f?f(values,64):0;

   for(unsigned k=0;k<n&&k<Count;++k)out<<diagnostic_counter_names[k]<<"="<<values[k]<<" ";
   out<<"\n";
 }
#endif
 return report(rc,reason);
}
}
int WINAPI wWinMain(HINSTANCE i,HINSTANCE,LPWSTR arguments,int n){
 const std::wstring_view arg=arguments?arguments:L"";
 const bool generic_test=arg==L"--universal-off"||arg==L"--universal-acceptance"||arg==L"--universal-live";
 struct TestEvent{HANDLE h=nullptr;~TestEvent(){if(h){cybtype::set_enabled(h,false);CloseHandle(h);}}} testPermit,testGlobal;
 if(generic_test){
   wchar_t ci[16]{},path[MAX_PATH]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);GetModuleFileNameW(nullptr,path,MAX_PATH);
   auto name=wcsrchr(path,L'\\');name=name?name+1:path;
   if(_wcsicmp(ci,L"true")!=0||(_wcsicmp(name,L"CybTypeGenericProbe.exe")!=0&&_wcsicmp(name,L"notepad.exe")!=0))return 77;
   testPermit.h=cybtype::create_control_event();testGlobal.h=cybtype::create_universal_event();
   if(!testPermit.h||!testGlobal.h||cybtype::universal_mode()||
      !cybtype::set_enabled(testPermit.h,true)||!cybtype::set_enabled(testGlobal.h,arg==L"--universal-acceptance"))return 2;
 }
 const HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(init))return 1;
 HMODULE rich=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!rich){CoUninitialize();return 5;}
 ComPtr<ITfThreadMgr> thread;
 TfClientId cid=TF_CLIENTID_NULL;
 if(FAILED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(thread.GetAddressOf())))||
    FAILED(thread->Activate(&cid))){FreeLibrary(rich);CoUninitialize();return 6;}
 WNDCLASSW c{};c.hInstance=i;c.lpfnWndProc=Wnd;c.lpszClassName=L"CybTypeTsfProbe";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
 if(!RegisterClassW(&c)){CoUninitialize();return 2;}
 auto w=CreateWindowW(c.lpszClassName,L"CybType — тестовое окно",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,730,580,nullptr,nullptr,i,nullptr);
 if(!w){CoUninitialize();return 3;}
 ShowWindow(w,n);SetFocus(normal);
 if(generic_test){
   int rc=universal_acceptance(w,arg==L"--universal-acceptance",testPermit.h,testGlobal.h,arg==L"--universal-live");
   DestroyWindow(w);thread->Deactivate();thread.Reset();FreeLibrary(rich);CoUninitialize();return rc;
 }
 if(arg==L"--stock-layouts"){
   int rc=stock_layout_acceptance(w);DestroyWindow(w);thread->Deactivate();thread.Reset();FreeLibrary(rich);CoUninitialize();return rc;
 }
 if(arguments&&std::wstring_view(arguments)==L"--post-uninstall"){
   int rc=post_uninstall(w);DestroyWindow(w);thread->Deactivate();thread.Reset();FreeLibrary(rich);CoUninitialize();return rc;
 }
 if(arguments&&std::wstring_view(arguments)==L"--acceptance"){int rc=acceptance(w);DestroyWindow(w);thread->Deactivate();thread.Reset();FreeLibrary(rich);CoUninitialize();return rc;}
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}thread->Deactivate();thread.Reset();FreeLibrary(rich);CoUninitialize();return static_cast<int>(msg.wParam);
}
