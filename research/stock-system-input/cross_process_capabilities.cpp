// Disposable hosted CI only. No hooks, input injection, user data or external
// document access. Child is this exact executable with its own empty controls.
// The parent reads identity and capability metadata only, never text or values.
#include "owned_uia.hpp"
#include <array>
#include <string>
#include <string_view>
#include <vector>
#include <cwchar>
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
enum class Purpose {Ordinary,Protected,ReadOnly,Unknown};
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
const char* bit(const std::optional<bool>& v){return !v?"unknown":*v?"yes":"no";}
struct Cap {
 const char* status="not-checked";
 std::optional<bool> text,text2,value,has_caret,collapsed;
 std::optional<long> selection;
 ULONGLONG ms=0;bool queried=false,patterns=false;
};
Cap inspect(IUIAutomation* uia,IUIAutomationCacheRequest* cache,const Scope& scope,const Wire& w,Purpose purpose){
 Cap cap;
 const auto begin=GetTickCount64();
 auto finish=[&](const char* status){cap.status=status;cap.ms=GetTickCount64()-begin;return cap;};
 if(!scope.identity(w))return finish("owner-refused");
 if(!scope.focus(w))return finish("focus-refused");
 if(purpose==Purpose::Unknown)return finish("purpose-refused");
 const auto field=reinterpret_cast<HWND>(static_cast<UINT_PTR>(w.field));
 const auto style=GetWindowLongPtrW(field,GWL_STYLE);
 if(style&ES_PASSWORD)return finish("protected");
 if(style&ES_READONLY)return finish("read-only");
 if(purpose!=Purpose::Ordinary)return finish("purpose-refused");
 cap.queried=true;
 ComPtr<IUIAutomationElement> element;
 if(FAILED(uia->ElementFromHandleBuildCache(field,cache,element.GetAddressOf()))||!element||!scope.focus(w))
    return finish("element-refused");
 const auto pid=cyb_lab_uia::number(element.Get(),UIA_ProcessIdPropertyId);
 const auto handle=cyb_lab_uia::number(element.Get(),UIA_NativeWindowHandlePropertyId);
 if(!pid||*pid!=static_cast<long>(w.pid)||!handle||static_cast<std::uint32_t>(*handle)!=static_cast<std::uint32_t>(w.field))
    return finish("identity-refused");
 const auto password=cyb_lab_uia::boolean(element.Get(),UIA_IsPasswordPropertyId);
 const auto ro=cyb_lab_uia::boolean(element.Get(),UIA_ValueIsReadOnlyPropertyId);
 const auto focus=cyb_lab_uia::boolean(element.Get(),UIA_HasKeyboardFocusPropertyId);
 const auto kind=cyb_lab_uia::number(element.Get(),UIA_ControlTypePropertyId);
 if(password&&*password)return finish("protected");
 if(ro&&*ro)return finish("read-only");
 if(!password||!ro||!focus||!*focus||!kind||
   (*kind!=UIA_EditControlTypeId&&*kind!=UIA_DocumentControlTypeId)||!scope.focus(w))return finish("metadata-unknown");
 // No content property, Name, Value, DocumentRange, GetText, event listener,
 // provider traversal, selection mutation, clipboard access or injection.
 cap.patterns=true;
 cap.text=cyb_lab_uia::boolean(element.Get(),UIA_IsTextPatternAvailablePropertyId);
 cap.text2=cyb_lab_uia::boolean(element.Get(),UIA_IsTextPattern2AvailablePropertyId);
 cap.value=cyb_lab_uia::boolean(element.Get(),UIA_IsValuePatternAvailablePropertyId);
 if(!scope.focus(w))return finish("focus-refused");
 if(cap.text&&*cap.text){
   ComPtr<IUIAutomationTextPattern> pattern;
   SupportedTextSelection selection{};
   if(SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPatternId,IID_PPV_ARGS(pattern.GetAddressOf())))&&pattern&&
     scope.focus(w)&&SUCCEEDED(pattern->get_SupportedTextSelection(&selection)))
       cap.selection=static_cast<long>(selection);
 }
 if(cap.text2&&*cap.text2&&scope.focus(w)){
   ComPtr<IUIAutomationTextPattern2> pattern;
   ComPtr<IUIAutomationTextRange> range;
   BOOL active=FALSE;int relation=1;
   if(SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPattern2Id,IID_PPV_ARGS(pattern.GetAddressOf())))&&pattern&&
      scope.focus(w)&&SUCCEEDED(pattern->GetCaretRange(&active,range.GetAddressOf()))&&range){
     cap.has_caret=active!=FALSE;
     // Compare the endpoints of the returned zero-length range only.
     if(*cap.has_caret&&scope.focus(w)&&
       SUCCEEDED(range->CompareEndpoints(TextPatternRangeEndpoint_Start,range.Get(),TextPatternRangeEndpoint_End,&relation)))
        cap.collapsed=relation==0;
   }
 }
 if(!scope.focus(w))return finish("focus-refused");
 return finish("observed-only");
}
void print(const char* label,const Cap& c){
 std::cout<<label<<": "<<c.status<<" text="<<bit(c.text)<<" text2="<<bit(c.text2)<<" value-pattern="<<bit(c.value)
   <<" selection="<<(c.selection?std::to_string(*c.selection):"unknown")
   <<" caret-active="<<bit(c.has_caret)<<" caret-collapsed="<<bit(c.collapsed)
   <<" sampled="<<c.ms<<"ms within-250ms="<<(c.ms<=cyb_lab_uia::request_limit?"yes":"no")<<"\n";
}
}
int wmain(int argc,wchar_t** argv){
 if(!cyb_lab_uia::hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted CI only.\n";return 77;}
 if(argc==2&&std::wcscmp(argv[1],L"--child")==0)return child();
 if(argc!=1)return 2;
 Child target;
 if(!target.start()){std::cerr<<"FAIL: owned child launch "<<GetLastError()<<"\n";return 3;}
 const HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 if(FAILED(hr))return 4;
 ComPtr<IUIAutomation> uia;ComPtr<IUIAutomationCacheRequest> cache;
 if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(uia.GetAddressOf())))||!uia||
    FAILED(uia->CreateCacheRequest(cache.GetAddressOf()))||!cache)return 5;
 if(FAILED(cache->put_TreeScope(TreeScope_Element))||
    FAILED(cache->put_AutomationElementMode(AutomationElementMode_Full)))return 6;
 for(auto id:{UIA_ProcessIdPropertyId,UIA_NativeWindowHandlePropertyId,UIA_ControlTypePropertyId})
   if(FAILED(cache->AddProperty(id)))return 7;
 Wire edit{},rich{},masked{},ro{},unknown{};
 if(!target.choose('0',edit)||edit.pid!=target.pi.dwProcessId)return 8;
 Scope scope{target,reinterpret_cast<HWND>(static_cast<UINT_PTR>(edit.root)),edit.tid};
 const auto a=inspect(uia.Get(),cache.Get(),scope,edit,Purpose::Ordinary);print("cross-process native Edit cold",a);
 const auto aw=inspect(uia.Get(),cache.Get(),scope,edit,Purpose::Ordinary);print("cross-process native Edit warm",aw);
 if(!target.choose('1',rich))return 9;
 const auto b=inspect(uia.Get(),cache.Get(),scope,rich,Purpose::Ordinary);print("cross-process RichEdit",b);
 auto old=inspect(uia.Get(),cache.Get(),scope,edit,Purpose::Ordinary);print("lost-focus Edit",old);
 Wire wrong=rich;wrong.pid=GetCurrentProcessId();
 auto forged=inspect(uia.Get(),cache.Get(),scope,wrong,Purpose::Ordinary);print("wrong owner",forged);
 if(!target.choose('2',masked))return 10;
 auto p=inspect(uia.Get(),cache.Get(),scope,masked,Purpose::Protected);print("empty password",p);
 if(!target.choose('3',ro))return 11;
 auto r=inspect(uia.Get(),cache.Get(),scope,ro,Purpose::ReadOnly);print("empty read-only",r);
 if(!target.choose('4',unknown))return 12;
 auto u=inspect(uia.Get(),cache.Get(),scope,unknown,Purpose::Unknown);print("unknown purpose",u);
 auto is_observed=[](const Cap& c){return std::string_view(c.status)=="observed-only"&&c.queried&&c.patterns;};
 const bool observed=is_observed(a)||is_observed(aw)||is_observed(b);
 const bool denied=[](const Cap& x){return !x.queried&&!x.patterns;} (old)&&
    !forged.queried&&!p.queried&&!r.queried&&!u.queried&&
    std::string_view(old.status)=="focus-refused"&&std::string_view(forged.status)=="owner-refused"&&
    std::string_view(p.status)=="protected"&&std::string_view(r.status)=="read-only"&&std::string_view(u.status)=="purpose-refused";
 cache.Reset();uia.Reset();CoUninitialize();
 if(!observed||!denied){std::cerr<<"FAIL: cross-process metadata evidence or refusal missing.\n";return 13;}
 std::cout<<"PASS: read-only cross-process capabilities observed solely in the launched empty synthetic child; protected, readonly, unknown, wrong-owner and lost-focus refused before a UIA query. No text acquired; no edit authority.\n";
 return 0;
}
