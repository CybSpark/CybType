#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <wrl/client.h>
#include <iostream>
#include <fstream>
#include <string>
#include <string_view>
#include "settings.hpp"
#include "tsf_ids.hpp"
#include "diagnostics.hpp"
using Microsoft::WRL::ComPtr;
namespace {
struct Search {DWORD pid;std::wstring token;HWND window=nullptr;};
BOOL CALLBACK find_top(HWND w,LPARAM p){
 auto& s=*reinterpret_cast<Search*>(p);DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(pid!=s.pid||!IsWindowVisible(w))return TRUE;
 wchar_t title[512]{};GetWindowTextW(w,title,512);
 if(std::wstring_view(title).find(s.token)==std::wstring_view::npos)return TRUE;
 s.window=w;return FALSE;
}
struct Child{HWND edit=nullptr;unsigned count=0;};
BOOL CALLBACK find_child(HWND w,LPARAM p){
 auto& s=*reinterpret_cast<Child*>(p);wchar_t name[128]{};
 if(!IsWindowVisible(w)||!IsWindowEnabled(w)||!GetClassNameW(w,name,128))return TRUE;
 const auto style=GetWindowLongPtrW(w,GWL_STYLE);
 if((_wcsicmp(name,L"Edit")==0||_wcsnicmp(name,L"RichEdit",8)==0)&&(style&ES_MULTILINE)&&!(style&(ES_PASSWORD|ES_READONLY))){
   s.edit=w;++s.count;
 }
 return TRUE;
}
bool text_equals(HWND edit,const wchar_t* expected){
 DWORD_PTR n=0;if(!SendMessageTimeoutW(edit,WM_GETTEXTLENGTH,0,0,SMTO_ABORTIFHUNG,500,&n)||n!=wcslen(expected)||n>100)return false;
 wchar_t b[101]{};DWORD_PTR got=0;
 if(!SendMessageTimeoutW(edit,WM_GETTEXT,101,reinterpret_cast<LPARAM>(b),SMTO_ABORTIFHUNG,500,&got))return false;
 return got==n&&std::wstring_view(b,got)==expected;
}
bool focused(HWND top,HWND edit,DWORD pid){
 if(GetForegroundWindow()!=top)return false;DWORD actual=0;
 DWORD tid=GetWindowThreadProcessId(top,&actual);if(!tid||actual!=pid)return false;
 GUITHREADINFO info{};info.cbSize=sizeof(info);
 return GetGUIThreadInfo(tid,&info)&&info.hwndFocus==edit;
}
// Hosted classic Notepad can expose a transitory TSF composition before its
// final text reaches WM_GETTEXT. Poll only the exact existing acceptance
// variants, for a bounded period, without repeating any key or changing focus.
bool wait_token(HWND top,HWND edit,DWORD pid,const wchar_t* expected,bool allow_newline){
 const std::wstring plain(expected),crlf=plain+L"\r\n",lf=plain+L"\n";
 const ULONGLONG deadline=GetTickCount64()+1500;
 unsigned consecutive=0;
 do{
   if(!focused(top,edit,pid))return false;
   const bool exact=text_equals(edit,plain.c_str())||
      (allow_newline&&(text_equals(edit,crlf.c_str())||text_equals(edit,lf.c_str())));
   if(exact){if(++consecutive==2)return true;}else consecutive=0;
   Sleep(40);
 }while(GetTickCount64()<deadline);
 return false;
}
const char* synthetic_token_state(HWND top,HWND edit,DWORD pid){
 if(!focused(top,edit,pid))return "focus-lost";
 if(text_equals(edit,L""))return "empty";
 if(text_equals(edit,L"ghbdtn ")||text_equals(edit,L"ghbdtn \r\n")||text_equals(edit,L"ghbdtn \n"))return "raw";
 if(text_equals(edit,L"привет ")||text_equals(edit,L"привет \r\n")||text_equals(edit,L"привет \n"))return "corrected";
 if(text_equals(edit,L"Привет ")||text_equals(edit,L"Привет \r\n")||text_equals(edit,L"Привет \n"))return "capitalized";
 return "other";
}
bool send(HWND top,HWND edit,DWORD pid,WORD vk){
 if(!focused(top,edit,pid))return false;
 INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=vk;in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,in,sizeof(INPUT))!=2)return false;Sleep(120);return focused(top,edit,pid);
}
bool shift_tap(HWND top,HWND edit,DWORD pid){
 // A physical left Shift tap, on the same unique hosted synthetic editor.
 if(!focused(top,edit,pid))return false;
 INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wScan=0x2a;in[0].ki.dwFlags=KEYEVENTF_SCANCODE;
 in[1]=in[0];in[1].ki.dwFlags|=KEYEVENTF_KEYUP;
 if(SendInput(2,in,sizeof(INPUT))!=2)return false;Sleep(120);return focused(top,edit,pid);
}
}
int wmain(){
 std::ofstream out("notepad-acceptance.txt",std::ios::trunc);
 const auto report=[&](int rc,const char* s){out<<s<<"\n";out.flush();std::cout<<s<<std::endl;return rc;};
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(_wcsicmp(ci,L"true")!=0)return report(77,"SKIP: only for disposable hosted CI.");
 wchar_t sys[MAX_PATH]{};if(!GetSystemDirectoryW(sys,MAX_PATH))return report(77,"SKIP: Windows system directory not available.");
 std::wstring exe=std::wstring(sys)+L"\\notepad.exe";
 if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES)return report(77,"SKIP: inbox Notepad executable unavailable on this Windows runner.");
 auto stem=L"CybType-CI-synthetic-"+std::to_wstring(GetCurrentProcessId());
 wchar_t full[MAX_PATH]{};if(!GetFullPathNameW((stem+L".txt").c_str(),MAX_PATH,full,nullptr))return report(77,"SKIP: cannot resolve synthetic file.");
 HANDLE file=CreateFileW(full,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return report(77,"SKIP: cannot create the empty synthetic file.");
 CloseHandle(file);
 struct FileGuard{const wchar_t* p;~FileGuard(){DeleteFileW(p);}} fg{full};
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return report(77,"SKIP: COM unavailable.");
 struct ComGuard{~ComGuard(){CoUninitialize();}} cg;
 HANDLE permit=cybtype::create_control_event();if(!permit)return report(77,"SKIP: could not create isolated permission.");
 struct PermissionGuard{HANDLE h;~PermissionGuard(){cybtype::set_enabled(h,false);CloseHandle(h);}} pg{permit};
 cybtype::set_enabled(permit,true);
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
 if(SUCCEEDED(hr))hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
 if(hr!=S_OK)return report(77,"SKIP: could not activate the test profile in this disposable session.");
 std::wstring command=L"\""+exe+L"\" \""+full+L"\"";STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))return report(77,"SKIP: could not start a dedicated Notepad process.");
 struct ProcessGuard{HANDLE h;~ProcessGuard(){if(WaitForSingleObject(h,0)==WAIT_TIMEOUT){TerminateProcess(h,0);WaitForSingleObject(h,5000);}CloseHandle(h);}} childGuard{pi.hProcess};
 HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(LONG)*Count,shared_counter_name(pi.dwProcessId).c_str());
 auto* shared=map?static_cast<LONG*>(MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(LONG)*Count)):nullptr;
 if(!shared){if(map)CloseHandle(map);CloseHandle(pi.hThread);return report(77,"SKIP: could not create PID-specific metadata counter mapping.");}
 struct CountersGuard{HANDLE h;LONG* data;std::ofstream& out;~CountersGuard(){

 for(unsigned k=0;k<Count;++k){out<<diagnostic_counter_names[k]<<"="<<data[k]<<" ";std::cout<<diagnostic_counter_names[k]<<"="<<data[k]<<" ";}
 out<<"\n";std::cout<<"\n";UnmapViewOfFile(data);CloseHandle(h);
 }} countersGuard{map,shared,out};
 ResumeThread(pi.hThread);CloseHandle(pi.hThread);
 Search s{pi.dwProcessId,stem,nullptr};
 for(int i=0;i<60&&!s.window;++i){EnumWindows(find_top,reinterpret_cast<LPARAM>(&s));Sleep(100);}
 if(!s.window)return report(77,"SKIP: unique synthetic Notepad window not found in the newly started process.");
 SetForegroundWindow(s.window);Sleep(400);
 Child controls;EnumChildWindows(s.window,find_child,reinterpret_cast<LPARAM>(&controls));
 if(controls.count!=1||!controls.edit)return report(77,"SKIP: no unique known multiline plain editor in this Notepad version.");
 wchar_t cls[128]{};GetClassNameW(controls.edit,cls,128);std::wcout<<L"Isolated editor class: "<<cls<<L"\n";
 if(!focused(s.window,controls.edit,s.pid))return report(77,"SKIP: dedicated Notepad editor does not own foreground keyboard focus.");
 if(!text_equals(controls.edit,L""))return report(77,"SKIP: dedicated synthetic editor was not confirmed empty.");
 for(WORD v:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N'),WORD(VK_SPACE)})
   if(!send(s.window,controls.edit,s.pid,v))return report(77,"SKIP: synthetic Notepad lost focus.");
 if(text_equals(controls.edit,L"привет ")){
   if(!send(s.window,controls.edit,s.pid,VK_F8)||!wait_token(s.window,controls.edit,s.pid,L"ghbdtn ",false))return report(3,"FAIL: synthetic Notepad undo did not restore original.");
 }else{
   // Legacy transitory TSF stores may display composing text before
   // WM_GETTEXT receives it; verify baseline commit and undo separately.
   const char* state=text_equals(controls.edit,L"")?"empty":text_equals(controls.edit,L"ghbdtn ")?"raw":"other";
   out<<"Text state before composition commit: "<<state<<"\n";
   if(!send(s.window,controls.edit,s.pid,VK_RETURN))return report(77,"SKIP: focus not retained for composition commit.");
   if(!wait_token(s.window,controls.edit,s.pid,L"привет ",true)){out<<"Post-commit synthetic state: "<<synthetic_token_state(s.window,controls.edit,s.pid)<<"\n";return report(2,"FAIL: synthetic Notepad did not commit corrected text.");}
   DWORD_PTR ignored=0;
   if(!focused(s.window,controls.edit,s.pid)||!SendMessageTimeoutW(controls.edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L""),SMTO_ABORTIFHUNG,500,&ignored)||!text_equals(controls.edit,L""))return report(77,"SKIP: could not reset the dedicated synthetic file for undo test.");
   for(WORD v:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N'),WORD(VK_SPACE)})
     if(!send(s.window,controls.edit,s.pid,v))return report(77,"SKIP: synthetic Notepad lost focus.");
   if(!send(s.window,controls.edit,s.pid,VK_F8)||!send(s.window,controls.edit,s.pid,VK_RETURN))return report(77,"SKIP: could not deliver undo then commit to the dedicated editor.");
   if(!wait_token(s.window,controls.edit,s.pid,L"ghbdtn ",true)){out<<"Post-undo synthetic state: "<<synthetic_token_state(s.window,controls.edit,s.pid)<<"\n";return report(3,"FAIL: synthetic Notepad did not commit the restored original after F8.");}
 }
 out<<"PASS: isolated classic Notepad corrected and undid synthetic layout through TSF composition.\n";
 // The legacy transitory context cannot guarantee fresh scope after Space.
 // Positive acceptance requires no Space switch and normal composition/F8.
 HANDLE layout=cybtype::create_layout_event(),instant=cybtype::create_instant_event();
 if(!layout||!instant){if(layout)CloseHandle(layout);if(instant)CloseHandle(instant);return report(4,"FAIL: session toggles unavailable.");}
 PermissionGuard lg{layout},ig{instant};
 cybtype::set_enabled(layout,true);cybtype::set_enabled(instant,true);
 auto active_language=[&](){return LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(GetWindowThreadProcessId(s.window,nullptr))));};
 DWORD_PTR ignored=0;
 if(!focused(s.window,controls.edit,s.pid)||!SendMessageTimeoutW(controls.edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L""),SMTO_ABORTIFHUNG,500,&ignored)||!text_equals(controls.edit,L""))return report(77,"SKIP: could not reset synthetic editor.");
 if(active_language()!=LangEn)return report(77,"SKIP: initial English language unavailable.");
 for(WORD v:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N'),WORD(VK_SPACE)})if(!send(s.window,controls.edit,s.pid,v))return report(77,"SKIP: synthetic editor lost focus.");
 if(active_language()!=LangEn)return report(5,"FAIL: classic Notepad switched at Space without fresh scope.");
 if(!send(s.window,controls.edit,s.pid,VK_F8)||!send(s.window,controls.edit,s.pid,VK_RETURN))return report(77,"SKIP: could not deliver F8/Enter in synthetic editor.");
 if(!wait_token(s.window,controls.edit,s.pid,L"ghbdtn ",true)||active_language()!=LangEn)return report(6,"FAIL: classic composition undo or pre-Enter layout failed.");
 out<<"PASS: real classic Notepad Enter-only safety; no Space profile switch, TSF composition and F8 before Enter verified.\n";
 // A second independent synthetic composition verifies the actual double
 // Shift hotkey, not just the portable timing state machine.
 const auto reset_synthetic=[&](){
   DWORD_PTR ignored=0;
   return focused(s.window,controls.edit,s.pid)&&
     SendMessageTimeoutW(controls.edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L""),SMTO_ABORTIFHUNG,500,&ignored)&&text_equals(controls.edit,L"");
 };
 if(!reset_synthetic())return report(77,"SKIP: could not reset the dedicated editor for double Shift.");
 for(WORD v:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N'),WORD(VK_SPACE)})
   if(!send(s.window,controls.edit,s.pid,v))return report(77,"SKIP: synthetic editor lost focus before double Shift.");
 if(!shift_tap(s.window,controls.edit,s.pid)||!shift_tap(s.window,controls.edit,s.pid)||!send(s.window,controls.edit,s.pid,VK_RETURN))
   return report(77,"SKIP: could not deliver two Shift taps and commit.");
 if(!wait_token(s.window,controls.edit,s.pid,L"ghbdtn ",true)||active_language()!=LangEn)
   return report(7,"FAIL: double Shift did not restore the synthetic token before Enter.");
 out<<"PASS: actual double Shift undid the synthetic correction.\n";
 // Revocation must leave ordinary input untouched. Neither keyboard layout
 // toggle is allowed to bypass the paused assistant.
 if(!reset_synthetic())return report(77,"SKIP: could not reset the dedicated editor for pause.");
 if(!cybtype::set_enabled(permit,false))return report(8,"FAIL: could not pause synthetic session.");
 for(WORD v:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N'),WORD(VK_SPACE)})
   if(!send(s.window,controls.edit,s.pid,v))return report(77,"SKIP: synthetic editor lost focus during pause.");
 if(!wait_token(s.window,controls.edit,s.pid,L"ghbdtn ",false)||active_language()!=LangEn)
   return report(9,"FAIL: paused helper altered synthetic Notepad input or layout.");
 return report(0,"PASS: classic Notepad correction, F8, double Shift and pause verified, no unsafe Space switch.");

}
