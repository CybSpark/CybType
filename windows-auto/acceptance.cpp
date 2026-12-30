// Test-only executable, never included in the portable distribution.
// Launches exact classic System32 Notepad with newly created empty synthetic
// file; only this explicit process is eligible. Real hotkey + real delivered
// synthetic typing, no recording of physical input or other application.
#include "auto_session.hpp"
#include <iostream>
#include <string>
#include <string_view>
#include <array>
#include <oleauto.h>
using Microsoft::WRL::ComPtr;
namespace {
constexpr int HotkeyId=9;
bool hosted(){
 wchar_t a[32]{},b[64]{};
 return GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)&&_wcsicmp(a,L"true")==0&&
        GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)&&_wcsicmp(b,L"github-hosted")==0;
}
struct Child {
 PROCESS_INFORMATION pi{};
 std::wstring file,token,exe;
 bool start(){
   wchar_t sys[MAX_PATH]{},full[MAX_PATH]{};
   if(!GetSystemDirectoryW(sys,MAX_PATH))return false;
   exe=std::wstring(sys)+L"\\notepad.exe";
   if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES)return false;
   token=L"CybType-ValueEvent-CI-"+std::to_wstring(GetCurrentProcessId());
   if(!GetFullPathNameW((token+L".txt").c_str(),MAX_PATH,full,nullptr))return false;
   file=full;
   const HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
   if(h==INVALID_HANDLE_VALUE){file.clear();return false;}
   CloseHandle(h);
   std::wstring cmd=L"\""+exe+L"\" \""+file+L"\"";
   STARTUPINFOW si{};si.cb=sizeof(si);
   if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))return false;
   AllowSetForegroundWindow(pi.dwProcessId);
   if(ResumeThread(pi.hThread)==static_cast<DWORD>(-1))return false;
   return true;
 }
 bool identity()const{
   if(!pi.hProcess||WaitForSingleObject(pi.hProcess,0)!=WAIT_TIMEOUT)return false;
   wchar_t image[MAX_PATH]{};DWORD len=MAX_PATH;
   return QueryFullProcessImageNameW(pi.hProcess,0,image,&len)&&_wcsicmp(image,exe.c_str())==0;
 }
 ~Child(){
   // Terminate only the exact newly launched synthetic process, never
   // another instance and never a real document. No save interaction.
   if(pi.hProcess){if(WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT){
      TerminateProcess(pi.hProcess,0);WaitForSingleObject(pi.hProcess,5000);}
     CloseHandle(pi.hProcess);}
   if(pi.hThread)CloseHandle(pi.hThread);
   if(!file.empty())DeleteFileW(file.c_str());
 }
};
struct TopSearch{const Child& owner;HWND root=nullptr;unsigned count=0;};
BOOL CALLBACK find_top(HWND w,LPARAM p){
 auto& s=*reinterpret_cast<TopSearch*>(p);DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(pid!=s.owner.pi.dwProcessId||!IsWindowVisible(w))return TRUE;
 // Read only the title of the exact newly launched process to prove it is
 // showing the synthetic file, not any other process or open document.
 wchar_t title[512]{};GetWindowTextW(w,title,512);
 if(std::wstring_view(title).find(s.owner.token)==std::wstring_view::npos)return TRUE;
 s.root=w;++s.count;return TRUE;
}
struct EditSearch{DWORD pid;HWND edit=nullptr;unsigned count=0;};
BOOL CALLBACK find_edit(HWND w,LPARAM p){
 auto& s=*reinterpret_cast<EditSearch*>(p);DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(pid!=s.pid||!IsWindowVisible(w)||!IsWindowEnabled(w)||!IsWindowUnicode(w))return TRUE;
 wchar_t name[64]{};
 const auto style=GetWindowLongPtrW(w,GWL_STYLE);
 if(GetClassNameW(w,name,64)&&_wcsicmp(name,L"Edit")==0&&(style&ES_MULTILINE)&&!(style&(ES_PASSWORD|ES_READONLY))){
   s.edit=w;++s.count;}
 return TRUE;
}
struct Scope {
 const Child& owner;HWND root,edit;DWORD tid;
 bool exact()const{
   if(!owner.identity()||!root||!edit||!tid||GetForegroundWindow()!=root||
     !IsWindowVisible(edit)||!IsWindowEnabled(edit)||!IsWindowUnicode(edit)||GetAncestor(edit,GA_ROOT)!=root)return false;
   DWORD a=0,b=0;
   if(GetWindowThreadProcessId(root,&a)!=tid||GetWindowThreadProcessId(edit,&b)!=tid||
      a!=owner.pi.dwProcessId||b!=owner.pi.dwProcessId)return false;
   wchar_t name[64]{};const auto style=GetWindowLongPtrW(edit,GWL_STYLE);
   if(!GetClassNameW(edit,name,64)||_wcsicmp(name,L"Edit")||(style&(ES_PASSWORD|ES_READONLY))||!(style&ES_MULTILINE))return false;
   GUITHREADINFO info{};info.cbSize=sizeof(info);return GetGUIThreadInfo(tid,&info)&&info.hwndFocus==edit;
 }
};

const Scope* owned=nullptr;cybauto::Session* session=nullptr;bool toggle_failed=false;unsigned toggles=0;
void dispatch(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG m{};
 do{
   while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
     if(m.message==WM_HOTKEY&&m.wParam==HotkeyId){
       if(!owned||!owned->exact()){toggle_failed=true;continue;}
       if(session->active()){session->pause();++toggles;}
       else if(session->enable_current()&&session->field()==owned->edit)++toggles;
       else toggle_failed=true;
     }else{TranslateMessage(&m);DispatchMessageW(&m);}
   }
   if(session)session->poll();Sleep(5);
 }while(GetTickCount64()<end);
}
bool send(WORD vk){
 if(!owned||!owned->exact())return false;
 INPUT pair[2]{};pair[0].type=pair[1].type=INPUT_KEYBOARD;pair[0].ki.wVk=pair[1].ki.wVk=vk;pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
 dispatch(vk==VK_SPACE?160:60);return owned->exact();
}
bool type(std::string_view word){
 for(char ch:word)if(!send(ch==' '?VK_SPACE:static_cast<WORD>(ch-'a'+'A')))return false;
 return true;
}
bool chord(){
 if(!owned||!owned->exact())return false;
 INPUT seq[6]{};const WORD keys[]={VK_CONTROL,VK_MENU,VK_F9,VK_F9,VK_MENU,VK_CONTROL};
 for(int i=0;i<6;++i){seq[i].type=INPUT_KEYBOARD;seq[i].ki.wVk=keys[i];if(i>=3)seq[i].ki.dwFlags=KEYEVENTF_KEYUP;}
 if(SendInput(6,seq,sizeof(INPUT))!=6)return false;
 dispatch(180);return owned->exact()&&!toggle_failed;
}
bool line_equals(unsigned index,std::wstring_view expected){
 if(!owned||!owned->exact())return false;
 auto msg=[&](UINT m,WPARAM p,LPARAM l,DWORD_PTR& result){
   return owned->exact()&&SendMessageTimeoutW(owned->edit,m,p,l,SMTO_BLOCK|SMTO_ABORTIFHUNG,100,&result)!=0&&owned->exact();};
 DWORD_PTR base=0,n=0,got=0;
 if(!msg(EM_LINEINDEX,index,0,base)||base==static_cast<DWORD_PTR>(-1)||
    !msg(EM_LINELENGTH,base,0,n)||n!=expected.size()||n>80)return false;
 wchar_t buffer[81]{};buffer[0]=80;
 return msg(EM_GETLINE,index,reinterpret_cast<LPARAM>(buffer),got)&&got==n&&std::wstring_view(buffer,got)==expected;
}
LANGID active_language(){return LOWORD(reinterpret_cast<UINT_PTR>(GetKeyboardLayout(owned->tid)));}
}
int wmain(){
 if(!hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted CI only.\n";return 77;}
 Child child;if(!child.start()){std::cout<<"UNAVAILABLE: classic Notepad launch failed.\n";return 77;}
 TopSearch found{child};
 for(int i=0;i<60&&child.identity();++i){found.root=nullptr;found.count=0;EnumWindows(find_top,reinterpret_cast<LPARAM>(&found));if(found.count==1)break;Sleep(100);}
 if(found.count!=1||!child.identity()){std::cout<<"UNAVAILABLE: exact dedicated classic Notepad process/window not present.\n";return 77;}
 SetForegroundWindow(found.root);Sleep(300);
 EditSearch e{child.pi.dwProcessId};EnumChildWindows(found.root,find_edit,reinterpret_cast<LPARAM>(&e));
 if(e.count!=1){std::cout<<"UNAVAILABLE: no unique native Unicode Edit in launched Notepad.\n";return 77;}
 Scope verified{child,found.root,e.edit,GetWindowThreadProcessId(found.root,nullptr)};owned=&verified;
 if(!owned->exact()||active_language()!=0x0409){std::cout<<"UNAVAILABLE: foreground stock English layout not proven.\n";return 77;}
 if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 3;
 ComPtr<IUIAutomation> automation;if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(automation.GetAddressOf()))))return 4;
 int result=0;
 {
   cybauto::Session local(automation.Get());session=&local;
   if(!RegisterHotKey(nullptr,HotkeyId,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F9))return 5;
   if(!chord()||!local.active()||toggles!=1){std::cerr<<"FAIL: real hotkey did not enable exact empty native field.\n";result=10;}
   if(!result&&(!type("ghbdtn ")||!line_equals(0,L"привет ")||local.repairs()!=1||!local.active()||
      active_language()!=0x0419||local.switches()!=1)){
     std::cerr<<"FAIL: English-to-Russian correction/switch. repairs="<<local.repairs()<<" switches="<<local.switches()<<" active="<<local.active()<<"\n";result=11;}
   if(!result&&(!type("hello ")||!line_equals(0,L"привет hello ")||local.repairs()!=2||!local.active()||
      active_language()!=0x0409||local.switches()!=2)){
     std::cerr<<"FAIL: Russian-to-English correction/switch. repairs="<<local.repairs()<<" switches="<<local.switches()<<" active="<<local.active()<<"\n";result=12;}
   if(!result&&(!send(VK_RETURN)||!type("hello recieve ")||!line_equals(0,L"привет hello ")||
      !line_equals(1,L"Hello receive ")||local.repairs()!=4||toggles!=1||local.switches()!=2)){
     std::cerr<<"FAIL: automatic first capitals/typo on second line. repairs="<<local.repairs()<<" switches="<<local.switches()<<"\n";result=13;}
   if(!result)std::cout<<"PASS: one hotkey enabled real Notepad correction and both actual native layout directions, four corrections over two lines.\n";
   if(!result&&(!chord()||local.active()||toggles!=2||!type("ghbdtn ")||!line_equals(1,L"Hello receive ghbdtn "))){
     std::cerr<<"FAIL: pause did not leave next word literal.\n";result=14;}
   if(!result)std::cout<<"PASS: second chord disabled; next word remained literal.\n";
   if(!result&&local.enable_current()){local.pause();result=15;}
   if(!result)std::cout<<"PASS: existing nonempty field refused before subscription.\n";
   local.pause();UnregisterHotKey(nullptr,HotkeyId);session=nullptr;
 }
 automation.Reset();CoUninitialize();return result;
}
