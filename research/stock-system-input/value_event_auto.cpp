// Disposable hosted CI, process-scoped native accessibility metadata events.
// No keyboard hook, no reading or writing any non-owned window, no logging
// of text, no user input. Parent launches the exact same synthetic child
// executable and admits only its positively known empty ordinary controls.
#include "owned_uia.hpp"
#include "../../windows/rules.hpp"
#include <array>
#include <string>
#include <string_view>
#include <vector>
#include <cwchar>
#include <new>
using cyb_lab_uia::pump;
namespace {
struct Wire {std::uint64_t root{},field{};DWORD pid{},tid{};};
static_assert(sizeof(Wire)==24);
bool write_all(HANDLE h,const void* data,DWORD n){
 DWORD done=0;return WriteFile(h,data,n,&done,nullptr)&&done==n;
}
bool read_all(HANDLE h,void* data,DWORD n){
 DWORD done=0;return ReadFile(h,data,n,&done,nullptr)&&done==n;
}
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(w,m,p,l);
}
int child(){
 const HANDLE input=GetStdHandle(STD_INPUT_HANDLE),output=GetStdHandle(STD_OUTPUT_HANDLE);
 if(input==INVALID_HANDLE_VALUE||output==INVALID_HANDLE_VALUE)return 2;
 const HMODULE lib=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!lib)return 3;
 WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=Wnd;c.lpszClassName=L"CybTypeCrossProcessOwnedFixture";
 if(!RegisterClassW(&c))return 4;
 const HWND root=CreateWindowW(c.lpszClassName,L"CybType empty child fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
   100,100,710,420,nullptr,nullptr,c.hInstance,nullptr);
 if(!root)return 5;
 auto make=[&](LPCWSTR name,DWORD style,int y){return CreateWindowExW(WS_EX_CLIENTEDGE,name,L"",
   WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,20,y,640,45,root,nullptr,c.hInstance,nullptr);};
 const std::array<HWND,5> fields{make(L"EDIT",ES_AUTOHSCROLL,20),make(L"RICHEDIT50W",ES_MULTILINE,80),
   make(L"EDIT",ES_PASSWORD,140),make(L"EDIT",ES_READONLY,200),make(L"EDIT",ES_AUTOHSCROLL,260)};
 for(auto f:fields)if(!f)return 6;
 ShowWindow(root,SW_SHOW);SetForegroundWindow(root);
 const auto deadline=GetTickCount64()+45000;
 int rc=0;
 while(GetTickCount64()<deadline&&IsWindow(root)){
   pump(5);
   DWORD avail=0;if(!PeekNamedPipe(input,nullptr,0,nullptr,&avail,nullptr))break;
   if(!avail)continue;
   char cmd=0;if(!read_all(input,&cmd,1))break;
   if(cmd=='q')break;
   // Reset only the known synthetic RichEdit for an independent latency trial.
   if(cmd=='r'){SetWindowTextW(fields[1],L"");cmd='1';}
   if(cmd<'0'||cmd>'4'){rc=7;break;}
   const HWND field=fields[cmd-'0'];
   // Commands only choose a fresh empty control within the child, never
   // contain characters, text, HWND or a target application.
   SetForegroundWindow(root);SetFocus(field);pump(150);
   if(GetForegroundWindow()!=root||GetFocus()!=field){rc=8;break;}
   const Wire msg{reinterpret_cast<UINT_PTR>(root),reinterpret_cast<UINT_PTR>(field),
     GetCurrentProcessId(),GetCurrentThreadId()};
   if(!write_all(output,&msg,sizeof(msg))){rc=9;break;}
 }
 DestroyWindow(root);FreeLibrary(lib);return rc;
}
struct Child {
 PROCESS_INFORMATION pi{};
 HANDLE tx=nullptr,rx=nullptr;
 bool start(){
   SECURITY_ATTRIBUTES sa{};sa.nLength=sizeof(sa);sa.bInheritHandle=TRUE;
   HANDLE child_in=nullptr,child_out=nullptr;
   if(!CreatePipe(&child_in,&tx,&sa,0)||!CreatePipe(&rx,&child_out,&sa,0)){
     if(child_in)CloseHandle(child_in);if(child_out)CloseHandle(child_out);return false;
   }
   if(!SetHandleInformation(tx,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(rx,HANDLE_FLAG_INHERIT,0)){
     CloseHandle(child_in);CloseHandle(child_out);return false;
   }
   std::array<wchar_t,32768> exe{};
   const DWORD len=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
   if(!len||len>=exe.size()){CloseHandle(child_in);CloseHandle(child_out);return false;}
   std::wstring cmd=L"\""+std::wstring(exe.data(),len)+L"\" --child";
   SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
   if(!bytes){CloseHandle(child_in);CloseHandle(child_out);return false;}
   std::vector<unsigned char> storage(bytes);
   auto* attrs=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
   if(!InitializeProcThreadAttributeList(attrs,1,0,&bytes)){
     CloseHandle(child_in);CloseHandle(child_out);return false;
   }
   HANDLE allowed[]={child_in,child_out};
   STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
   si.StartupInfo.hStdInput=child_in;si.StartupInfo.hStdOutput=child_out;si.StartupInfo.hStdError=child_out;
   si.lpAttributeList=attrs;
   const bool ok=UpdateProcThreadAttribute(attrs,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,allowed,sizeof(allowed),nullptr,nullptr)&&
      CreateProcessW(exe.data(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_SUSPENDED,nullptr,nullptr,&si.StartupInfo,&pi);
   DeleteProcThreadAttributeList(attrs);CloseHandle(child_in);CloseHandle(child_out);
   if(!ok)return false;
   // This child can use normal foreground activation; no thread attachment,
   // focus-stealing tricks or system-wide settings changes.
   AllowSetForegroundWindow(pi.dwProcessId);
   return ResumeThread(pi.hThread)!=static_cast<DWORD>(-1);
 }
 bool choose(char command,Wire& wire){
   if(!pi.hProcess||WaitForSingleObject(pi.hProcess,0)!=WAIT_TIMEOUT||!write_all(tx,&command,1))return false;
   const auto deadline=GetTickCount64()+5000;
   while(GetTickCount64()<deadline&&WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT){
     DWORD avail=0;if(!PeekNamedPipe(rx,nullptr,0,nullptr,&avail,nullptr))return false;
     if(avail>=sizeof(wire))return read_all(rx,&wire,sizeof(wire));
     Sleep(10);
   }
   return false;
 }
 ~Child(){
   if(pi.hProcess){
     if(WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT){
       const char q='q';if(tx)write_all(tx,&q,1);
       if(WaitForSingleObject(pi.hProcess,2000)==WAIT_TIMEOUT){TerminateProcess(pi.hProcess,90);WaitForSingleObject(pi.hProcess,2000);}
     }
     CloseHandle(pi.hProcess);
   }
   if(pi.hThread)CloseHandle(pi.hThread);if(tx)CloseHandle(tx);if(rx)CloseHandle(rx);
 }
};
struct Scope {
 const Child& child;
 HWND root=nullptr;DWORD tid=0;
 bool identity(const Wire& w)const{
   if(!root||!tid||!child.pi.hProcess||WaitForSingleObject(child.pi.hProcess,0)!=WAIT_TIMEOUT||
      w.pid!=child.pi.dwProcessId||w.tid!=tid||w.root!=reinterpret_cast<UINT_PTR>(root))return false;
   const auto field=reinterpret_cast<HWND>(static_cast<UINT_PTR>(w.field));
   DWORD a=0,b=0;
   return field&&IsWindow(field)&&IsWindow(root)&&GetAncestor(field,GA_ROOT)==root&&
      GetWindowThreadProcessId(root,&a)==tid&&a==w.pid&&
      GetWindowThreadProcessId(field,&b)==tid&&b==w.pid;
 }
 bool focus(const Wire& w)const{
   if(!identity(w)||GetForegroundWindow()!=root)return false;
   const auto field=reinterpret_cast<HWND>(static_cast<UINT_PTR>(w.field));
   GUITHREADINFO info{};info.cbSize=sizeof(info);
   return IsWindowVisible(field)&&IsWindowEnabled(field)&&GetGUIThreadInfo(tid,&info)&&info.hwndFocus==field;
 }
};

constexpr UINT AutoHotkey=WM_APP+81;
HWINEVENTHOOK event_hook=nullptr;
const Scope* allowed_scope=nullptr;
Wire allowed{};
bool on=false,queued=false,editing=false;
DWORD last_signal=0;
unsigned signals=0,uia_signals=0,repairs=0,toggles=0,ignored=0;
std::wstring last_confirmed;
// TextChanged events are provider capability signals, not typed characters.
// The handler is attached only to the exact owned, proven fixture element.
class UiaEvents final:public IUIAutomationEventHandler {
 std::atomic<ULONG> refs{1};
public:
 std::atomic<unsigned> events{0};
 std::atomic<DWORD> newest{0};
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id==IID_IUnknown||id==IID_IUIAutomationEventHandler){*out=static_cast<IUIAutomationEventHandler*>(this);AddRef();return S_OK;}
   return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{const ULONG n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement*,EVENTID id)override{
   if(id==UIA_Text_TextChangedEventId){newest.store(GetTickCount());events.fetch_add(1);}
   return S_OK;
 }
};
ComPtr<IUIAutomation> automation;
ComPtr<IUIAutomationElement> subscribed_element;
ComPtr<UiaEvents> subscribed_handler;
void unsubscribe(){
 if(automation&&subscribed_element&&subscribed_handler)
   automation->RemoveAutomationEventHandler(UIA_Text_TextChangedEventId,subscribed_element.Get(),subscribed_handler.Get());
 subscribed_element.Reset();subscribed_handler.Reset();
}
void clear_record(){last_confirmed.clear();queued=false;}
void stop(){
 unsubscribe();
 on=false;clear_record();allowed={};
 if(event_hook){UnhookWinEvent(event_hook);event_hook=nullptr;}
}
void CALLBACK value_event(HWINEVENTHOOK hook,DWORD event,HWND wnd,LONG object,LONG child,DWORD tid,DWORD tick){
 // No input/character data is received. No text/API query or edit here.
 if(!on||editing||hook!=event_hook||event!=EVENT_OBJECT_VALUECHANGE||
    !allowed_scope||!wnd||reinterpret_cast<UINT_PTR>(wnd)!=allowed.field||tid!=allowed.tid||
    object!=OBJID_CLIENT||child!=CHILDID_SELF){++ignored;return;}
 ++signals;last_signal=tick;queued=true;
}
bool message(HWND hwnd,UINT m,WPARAM p,LPARAM l,DWORD_PTR& result){
 result=0;
 return SendMessageTimeoutW(hwnd,m,p,l,SMTO_ABORTIFHUNG|SMTO_BLOCK,60,&result)!=0;
}
bool exact_scope(){
 if(!on||!allowed_scope||!allowed_scope->focus(allowed))return false;
 const auto w=reinterpret_cast<HWND>(static_cast<UINT_PTR>(allowed.field));
 const auto style=GetWindowLongPtrW(w,GWL_STYLE);
 return (style&(ES_PASSWORD|ES_READONLY))==0;
}
bool snapshot(std::wstring& text,DWORD& start,DWORD& end){
 if(!exact_scope())return false;
 const auto w=reinterpret_cast<HWND>(static_cast<UINT_PTR>(allowed.field));
 DWORD_PTR n=0,s=0,got=0;
 // Only explicitly known disposable child, initially empty, bounded to
 // 80 UTF-16 units. Not a general rule for reading foreign/user documents.
 if(!message(w,WM_GETTEXTLENGTH,0,0,n)||n>80||!exact_scope())return false;
 wchar_t buffer[81]{};
 if(!message(w,WM_GETTEXT,81,reinterpret_cast<LPARAM>(buffer),got)||got!=n||!exact_scope()||
    !message(w,EM_GETSEL,0,0,s)||s==static_cast<DWORD_PTR>(-1)||!exact_scope())return false;
 start=LOWORD(s);end=HIWORD(s);
 if(start>n||end>n)return false;
 text.assign(buffer,static_cast<std::size_t>(n));SecureZeroMemory(buffer,sizeof(buffer));
 return true;
}
bool subscribe_text(){
 if(!automation||!exact_scope())return false;
 const auto field=reinterpret_cast<HWND>(static_cast<UINT_PTR>(allowed.field));
 ComPtr<IUIAutomationCacheRequest> cache;
 if(FAILED(automation->CreateCacheRequest(cache.GetAddressOf()))||!cache||
    FAILED(cache->put_TreeScope(TreeScope_Element))||
    FAILED(cache->put_AutomationElementMode(AutomationElementMode_Full)))return false;
 for(auto id:{UIA_ProcessIdPropertyId,UIA_NativeWindowHandlePropertyId,UIA_ControlTypePropertyId})
   if(FAILED(cache->AddProperty(id)))return false;
 ComPtr<IUIAutomationElement> el;
 if(FAILED(automation->ElementFromHandleBuildCache(field,cache.Get(),el.GetAddressOf()))||!el||!exact_scope())return false;
 const auto pid=cyb_lab_uia::number(el.Get(),UIA_ProcessIdPropertyId);
 const auto hwnd=cyb_lab_uia::number(el.Get(),UIA_NativeWindowHandlePropertyId);
 const auto kind=cyb_lab_uia::number(el.Get(),UIA_ControlTypePropertyId);
 const auto password=cyb_lab_uia::boolean(el.Get(),UIA_IsPasswordPropertyId);
 const auto readonly=cyb_lab_uia::boolean(el.Get(),UIA_ValueIsReadOnlyPropertyId);
 const auto focus=cyb_lab_uia::boolean(el.Get(),UIA_HasKeyboardFocusPropertyId);
 const auto text=cyb_lab_uia::boolean(el.Get(),UIA_IsTextPatternAvailablePropertyId);
 if(!pid||*pid!=static_cast<long>(allowed.pid)||!hwnd||static_cast<std::uint32_t>(*hwnd)!=static_cast<std::uint32_t>(allowed.field)||
    !kind||(*kind!=UIA_EditControlTypeId&&*kind!=UIA_DocumentControlTypeId)||
    !password||*password||!readonly||*readonly||!focus||!*focus||!text||!*text||!exact_scope())return false;
 ComPtr<UiaEvents> handler;
 handler.Attach(new(std::nothrow) UiaEvents);
 if(!handler)return false;
 const HRESULT hr=automation->AddAutomationEventHandler(UIA_Text_TextChangedEventId,el.Get(),TreeScope_Element,nullptr,handler.Get());
 if(FAILED(hr))return false;
 subscribed_element=el;subscribed_handler=handler;return true;
}
bool enable(const Scope& scope,const Wire& w,bool known_ordinary){
 if(on){stop();++toggles;return false;}
 if(!known_ordinary||!scope.focus(w))return false;
 allowed_scope=&scope;allowed=w;on=true;
 std::wstring before;DWORD a=0,b=0;
 if(!snapshot(before,a,b)||!before.empty()||a||b){stop();return false;}
 event_hook=SetWinEventHook(EVENT_OBJECT_VALUECHANGE,EVENT_OBJECT_VALUECHANGE,nullptr,value_event,
    w.pid,w.tid,WINEVENT_OUTOFCONTEXT);
 const bool subscribed=subscribe_text();
 if(!event_hook&&!subscribed){stop();return false;}
 std::cout<<"Event capabilities: native="<<(event_hook!=nullptr)<<" UIA TextChanged="<<subscribed<<"\n";
 ++toggles;return true;
}
void apply_if_event(){
 if(!on||!queued)return;
 queued=false;
 if(!exact_scope()){stop();return;}
 // Drop very old events; no extension of authority and no blind repeat.
 if(GetTickCount()-last_signal>250)return;
 std::wstring before;DWORD a=0,b=0;
 if(!snapshot(before,a,b)||a!=b||b!=before.size()||before.empty()||
    before.back()!=L' '||before==last_confirmed)return;
 std::size_t first=before.size()-1;
 while(first&&before[first-1]!=L' ')--first;
 const auto segment=std::wstring_view(before).substr(first);
 if(segment.size()<4||!cybtype::plain_word(segment.substr(0,segment.size()-1)))return;
 const auto fixed=cybtype::correct_word_boundary(segment,cybtype::Mode::Smart).text;
 if(fixed==segment||fixed.size()!=segment.size())return;
 // Exact fresh re-read before selecting this own synthetic token.
 std::wstring again;DWORD x=0,y=0;
 if(!snapshot(again,x,y)||again!=before||x!=a||y!=b)return;
 const auto field=reinterpret_cast<HWND>(static_cast<UINT_PTR>(allowed.field));
 DWORD_PTR ignored_result=0,selection=0;
 editing=true;
 const bool selected=message(field,EM_SETSEL,static_cast<WPARAM>(first),static_cast<LPARAM>(b),ignored_result)&&
   exact_scope()&&message(field,EM_GETSEL,0,0,selection)&&LOWORD(selection)==first&&HIWORD(selection)==b;
 std::wstring selected_text;DWORD s=0,e=0;
 const bool proven=selected&&snapshot(selected_text,s,e)&&selected_text==before&&s==first&&e==b&&exact_scope();
 bool replaced=false;
 if(proven)replaced=message(field,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(fixed.c_str()),ignored_result);
 editing=false;
 if(!replaced){if(proven&&exact_scope())message(field,EM_SETSEL,b,b,ignored_result);stop();return;}
 const std::wstring expected=before.substr(0,first)+fixed;
 std::wstring after;DWORD c=0,d=0;
 if(!snapshot(after,c,d)||after!=expected||c!=expected.size()||d!=c){stop();return;}
 last_confirmed=after;++repairs;
}
void dispatch(DWORD ms){
 const auto end=GetTickCount64()+ms;
 do{
   pump(5);
   if(on&&!exact_scope()){stop();return;}
   if(on&&subscribed_handler){
     const auto n=subscribed_handler->events.exchange(0);
     if(n){uia_signals+=n;last_signal=subscribed_handler->newest.load();queued=true;}
   }
   apply_if_event();
 }while(GetTickCount64()<end);
}
bool type_fixture(const Scope& scope,const Wire& w,std::string_view keys,DWORD boundary_wait=45){
 for(char ch:keys){
   if(!scope.focus(w))return false;
   INPUT pair[2]{};pair[0].type=pair[1].type=INPUT_KEYBOARD;
   pair[0].ki.wVk=pair[1].ki.wVk=ch==' '?VK_SPACE:static_cast<WORD>(ch-'a'+'A');
   pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
   if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
   dispatch(ch==' '?boundary_wait:45);
 }
 dispatch(180);return scope.focus(w);
}
bool literal(const Scope& scope,const Wire& w,std::wstring_view value){
 if(!scope.focus(w))return false;
 // Tester only: exact known synthetic child field, not an external app.
 const auto hwnd=reinterpret_cast<HWND>(static_cast<UINT_PTR>(w.field));
 DWORD_PTR n=0,got=0;
 if(!message(hwnd,WM_GETTEXTLENGTH,0,0,n)||n!=value.size()||n>80)return false;
 wchar_t buf[81]{};
 if(!message(hwnd,WM_GETTEXT,81,reinterpret_cast<LPARAM>(buf),got)||got!=n)return false;
 const bool same=std::wstring_view(buf)==value;SecureZeroMemory(buf,sizeof(buf));return same&&scope.focus(w);
}
}
int wmain(int argc,wchar_t** argv){
 if(!cyb_lab_uia::hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted CI only.\n";return 77;}
 if(argc==2&&std::wcscmp(argv[1],L"--child")==0)return child();
 if(argc!=1)return 2;
 if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 17;
 if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(automation.GetAddressOf())))||!automation)return 18;
 Child target;if(!target.start())return 3;
 Wire edit{},rich{},masked{},ro{},unknown{};
 if(!target.choose('0',edit))return 4;
 Scope scope{target,reinterpret_cast<HWND>(static_cast<UINT_PTR>(edit.root)),edit.tid};
 if(!scope.identity(edit)||LOWORD(reinterpret_cast<UINT_PTR>(GetKeyboardLayout(edit.tid)))!=0x0409)return 5;
 if(!enable(scope,edit,true))return 6;
 // One activation, two actual delivered ordinary words in sequence.
 if(!type_fixture(scope,edit,"ghbdtn recieve ")||!literal(scope,edit,L"привет receive ")||repairs!=2||toggles!=1){
   std::cerr<<"FAIL: event auto Edit: signals="<<signals<<" repairs="<<repairs<<" active="<<on<<"\n";stop();return 7;
 }
 std::cout<<"PASS: one activation corrected two delivered words in native Edit via value-change metadata; no keyboard observation. signals="<<signals<<"\n";
 stop();++toggles;
 if(!type_fixture(scope,edit,"ghbdtn ")||!literal(scope,edit,L"привет receive ghbdtn ")||repairs!=2||toggles!=2)return 8;
 std::cout<<"PASS: pause left subsequent input literal.\n";
 // The same native implementation must either actually correct RichEdit
 // or positively report that its event provider is not supported.
 if(!target.choose('1',rich)||!enable(scope,rich,true))return 9;
 const auto pre=repairs;const auto initial_signals=signals,initial_uia=uia_signals;
 if(!type_fixture(scope,rich,"recieve ghbdtn "))return 10;
 const bool rich_ok=literal(scope,rich,L"receive привет ")&&repairs==pre+2;
 const bool literal_ok=literal(scope,rich,L"recieve ghbdtn ")&&repairs==pre;
 const bool partial=(literal(scope,rich,L"receive ghbdtn ")||literal(scope,rich,L"recieve привет "))&&repairs==pre+1;
 std::cout<<"RichEdit auto event capability: corrected="<<rich_ok<<" literal="<<literal_ok<<" partial="<<partial
     <<" repairs="<<repairs-pre<<" events="<<signals-initial_signals<<" UIA-events="<<uia_signals-initial_uia<<"\n";
 if(!rich_ok&&!literal_ok&&!partial){stop();return 11;}
 if(rich_ok)std::cout<<"PASS: one activation also corrected two words through standard UIA/provider events in RichEdit.\n";
 else{
   stop();
   if(!target.choose('r',rich)||!enable(scope,rich,true))return 19;
   const auto before=repairs;
   if(!type_fixture(scope,rich,"recieve ghbdtn ",180))return 20;
   const bool full=literal(scope,rich,L"receive привет ")&&repairs==before+2;
   const bool none=literal(scope,rich,L"recieve ghbdtn ")&&repairs==before;
   const bool some=(literal(scope,rich,L"receive ghbdtn ")||literal(scope,rich,L"recieve привет "))&&repairs==before+1;
   std::cout<<"RichEdit 180ms boundary-pause diagnostic: corrected="<<full<<" literal="<<none<<" partial="<<some
       <<" repairs="<<repairs-before<<"\n";
   // Literal/partial is an honest capability limitation, not a pass of
   // full automatic correction. Unexpected output remains a failed test.
   if(!full&&!none&&!some){stop();return 21;}
 }
 if(!target.choose('4',unknown))return 15;
 dispatch(80);
 if(on||event_hook)return 16;
 std::cout<<"PASS: losing focus invalidated the active event scope.\n";
 if(!target.choose('2',masked)||enable(scope,masked,false)||
    !target.choose('3',ro)||enable(scope,ro,false)||
    !target.choose('4',unknown)||enable(scope,unknown,false))return 12;
 // Focus loss invalidates authority: no arbitrary other child is read.
 if(!enable(scope,unknown,false)&&on)return 13;
 std::cout<<"PASS: protected, readonly and unknown purpose refused; scope never extended outside owned child.\n";
 stop();automation.Reset();CoUninitialize();return 0;
}
