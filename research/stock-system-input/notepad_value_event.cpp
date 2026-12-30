// Disposable hosted CI, real classic System32 Notepad in a unique newly
// launched process editing only our just-created empty synthetic file.
// One registered hotkey toggles process-scoped value-change metadata.
// No keyboard hook, clipboard access, physical input tracking, arbitrary
// app/window scanning for text, user files, or prior document context.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <string_view>
#include <iostream>
#include <array>
#include "../../windows/rules.hpp"
namespace {
constexpr int HotkeyId=101;
constexpr std::size_t Cap=80;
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
const Scope* scope=nullptr;
HWINEVENTHOOK event_hook=nullptr;
bool on=false,queued=false,editing=false,failed_edit=false;
DWORD signal_time=0;
unsigned events=0,repairs=0,toggles=0,write_failures=0;
unsigned longest_ms=0;
unsigned last_end=0;
std::wstring last_line;
void stop(){
 on=false;queued=false;last_end=0;last_line.clear();
 if(event_hook){UnhookWinEvent(event_hook);event_hook=nullptr;}
}
void CALLBACK value_event(HWINEVENTHOOK hook,DWORD event,HWND wnd,LONG object,LONG child,DWORD tid,DWORD tick){
 // Process-filtered metadata only; no key, content, other app or COM query.
 if(on&&!editing&&hook==event_hook&&event==EVENT_OBJECT_VALUECHANGE&&scope&&
    wnd==scope->edit&&tid==scope->tid&&object==OBJID_CLIENT&&child==CHILDID_SELF){
   queued=true;signal_time=tick;++events;
 }
}
bool msg(UINT message,WPARAM wp,LPARAM lp,DWORD_PTR& result){
 result=0;
 return scope&&scope->exact()&&SendMessageTimeoutW(scope->edit,message,wp,lp,SMTO_BLOCK|SMTO_ABORTIFHUNG,60,&result)!=0&&scope->exact();
}
struct Line {unsigned number=0,base=0,start=0,end=0;std::wstring str;};
bool read_line(unsigned line,Line& out){
 DWORD_PTR base=0,length=0,n=0;
 if(!msg(EM_LINEINDEX,line,0,base)||base==static_cast<DWORD_PTR>(-1)||base>65535||
    !msg(EM_LINELENGTH,base,0,length)||length>Cap)return false;
 wchar_t buffer[Cap+1]{};buffer[0]=static_cast<wchar_t>(Cap);
 const bool ok=msg(EM_GETLINE,line,reinterpret_cast<LPARAM>(buffer),n)&&n==length&&n<=Cap;
 if(ok){out.number=line;out.base=static_cast<unsigned>(base);out.str.assign(buffer,static_cast<std::size_t>(n));}
 SecureZeroMemory(buffer,sizeof(buffer));return ok;
}
bool snapshot(Line& out){
 DWORD_PTR selection=0,line=0,again=0;
 if(!msg(EM_GETSEL,0,0,selection)||selection==static_cast<DWORD_PTR>(-1))return false;
 const auto a=LOWORD(selection),b=HIWORD(selection);
 if(!msg(EM_LINEFROMCHAR,b,0,line)||line==static_cast<DWORD_PTR>(-1)||line>65535||
    !read_line(static_cast<unsigned>(line),out)||!msg(EM_GETSEL,0,0,again)||again!=selection)return false;
 out.start=a;out.end=b;
 return b>=out.base&&b<=out.base+out.str.size();
}
bool same(const Line& a,const Line& b){return a.number==b.number&&a.base==b.base&&a.start==b.start&&a.end==b.end&&a.str==b.str;}
bool enable(){
 if(on){stop();++toggles;return true;}
 if(!scope||!scope->exact())return false;
 // Exact owned synthetic file must be empty at initial opt-in.
 DWORD_PTR n=0;Line a;
 if(!msg(WM_GETTEXTLENGTH,0,0,n)||n!=0||!snapshot(a)||a.start||a.end||!a.str.empty())return false;
 event_hook=SetWinEventHook(EVENT_OBJECT_VALUECHANGE,EVENT_OBJECT_VALUECHANGE,nullptr,value_event,
     scope->owner.pi.dwProcessId,scope->tid,WINEVENT_OUTOFCONTEXT);
 if(!event_hook)return false;
 on=true;++toggles;return true;
}
void apply(){
 if(!on||!queued)return;
 queued=false;
 if(!scope||!scope->exact()){stop();return;}
 const DWORD signal=signal_time;
 if(GetTickCount()-signal>250)return;
 Line a;
 if(!snapshot(a)||a.start!=a.end||a.end!=a.base+a.str.size()||a.str.empty()||a.str.back()!=L' '||
    (a.end==last_end&&a.str==last_line))return;
 std::size_t start=a.str.size()-1;
 while(start&&a.str[start-1]!=L' ')--start;
 const std::wstring_view part=std::wstring_view(a.str).substr(start);
 if(part.size()<4||!cybtype::plain_word(part.substr(0,part.size()-1)))return;
 const auto out=cybtype::correct_word_boundary(part,cybtype::Mode::Smart).text;
 if(out==part||out.size()!=part.size())return;
 Line again;if(!snapshot(again)||!same(a,again)||!scope->exact())return;
 const auto lo=a.base+static_cast<unsigned>(start),hi=a.end;
 DWORD_PTR ignored=0,selection=0;
 editing=true;
 const bool set=msg(EM_SETSEL,lo,hi,ignored)&&msg(EM_GETSEL,0,0,selection)&&LOWORD(selection)==lo&&HIWORD(selection)==hi;
 Line marked;
 const bool proven=set&&snapshot(marked)&&marked.number==a.number&&marked.base==a.base&&marked.str==a.str&&
    marked.start==lo&&marked.end==hi&&scope->exact();
 // Standard, targeted native Edit operation, not foreground SendInput
 // for replacement. It preserves the host's undo mechanism; no clipboard.
 const bool replaced=proven&&msg(EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(out.c_str()),ignored);
 editing=false;
 if(!replaced){if(proven)msg(EM_SETSEL,hi,hi,ignored);++write_failures;failed_edit=true;stop();return;}
 Line checked;const std::wstring expected=a.str.substr(0,start)+out;
 if(!snapshot(checked)||checked.number!=a.number||checked.base!=a.base||checked.str!=expected||
    checked.start!=hi||checked.end!=hi){++write_failures;failed_edit=true;stop();return;}
 last_end=hi;last_line=expected;++repairs;
 const auto latency=GetTickCount()-signal;if(latency>longest_ms)longest_ms=latency;
}
bool toggle_failed=false;
void dispatch(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG m{};
 do {
   while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
     if(m.message==WM_HOTKEY&&m.wParam==HotkeyId){if(!enable())toggle_failed=true;}
     else {TranslateMessage(&m);DispatchMessageW(&m);}
   }
   if(on&&(!scope||!scope->exact()))stop();
   apply();Sleep(3);
 }while(GetTickCount64()<end);
}
bool send(WORD vk){
 if(!scope||!scope->exact())return false;
 INPUT pair[2]{};pair[0].type=pair[1].type=INPUT_KEYBOARD;pair[0].ki.wVk=pair[1].ki.wVk=vk;pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
 dispatch(vk==VK_SPACE?110:55);return scope->exact()&&!failed_edit;
}
bool type(std::string_view word){
 for(char ch:word)if(!send(ch==' '?VK_SPACE:static_cast<WORD>(ch-'a'+'A')))return false;
 return true;
}
bool chord(){
 if(!scope||!scope->exact())return false;
 INPUT seq[6]{};const WORD keys[]={VK_CONTROL,VK_MENU,VK_F9,VK_F9,VK_MENU,VK_CONTROL};
 for(int i=0;i<6;++i){seq[i].type=INPUT_KEYBOARD;seq[i].ki.wVk=keys[i];if(i>=3)seq[i].ki.dwFlags=KEYEVENTF_KEYUP;}
 if(SendInput(6,seq,sizeof(INPUT))!=6)return false;
 dispatch(150);return scope->exact()&&!toggle_failed;
}
bool line_equals(unsigned index,std::wstring_view expected){
 Line l;return read_line(index,l)&&l.str==expected;
}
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
 Scope verified{child,found.root,e.edit,GetWindowThreadProcessId(found.root,nullptr)};scope=&verified;
 if(!scope->exact()||LOWORD(reinterpret_cast<UINT_PTR>(GetKeyboardLayout(verified.tid)))!=0x0409){
   std::cout<<"UNAVAILABLE: exact foreground and stock English layout not proven.\n";return 77;}
 if(!RegisterHotKey(nullptr,HotkeyId,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F9)){std::cout<<"UNAVAILABLE: test chord taken.\n";return 77;}
 struct Guard{~Guard(){stop();UnregisterHotKey(nullptr,HotkeyId);}} guard;
 if(!chord()||!on||toggles!=1){std::cerr<<"FAIL: one real hotkey activation.\n";return 10;}
 if(!type("ghbdtn recieve ")||!line_equals(0,L"привет receive ")||repairs!=2){
   std::cerr<<"FAIL: first line auto repairs="<<repairs<<" signals="<<events<<" failures="<<write_failures<<"\n";return 11;}
 if(!send(VK_RETURN)||!type("recieve ghbdtn ")||!line_equals(0,L"привет receive ")||
    !line_equals(1,L"receive привет ")||repairs!=4||toggles!=1){
   std::cerr<<"FAIL: second line auto repairs="<<repairs<<" signals="<<events<<" failures="<<write_failures<<"\n";return 12;}
 std::cout<<"PASS: actual classic System32 Notepad, one real global chord enabled four consecutive corrections across two lines; native stock EN; no clipboard or input observation. events="<<events<<" max-ms="<<longest_ms<<"\n";
 if(!chord()||on||toggles!=2||!type("ghbdtn ")||!line_equals(1,L"receive привет ghbdtn ")||repairs!=4){
   std::cerr<<"FAIL: pause did not leave next word literal.\n";return 13;}
 std::cout<<"PASS: second chord disabled the session; subsequent text remained literal.\n";
 Scope unrelated{child,found.root,found.root,verified.tid};
 scope=&unrelated; // root itself is not the known ordinary document field
 if(enable()||on||event_hook)return 14;
 scope=&verified;
 std::cout<<"PASS: non-Edit target refused before subscription or text read.\n";
 return 0;
}
