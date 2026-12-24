#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <inputscope.h>
#include <msctf.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <string_view>
#include <filesystem>
#include <iterator>
#include <limits>
#include "settings.hpp"
#include "tsf_ids.hpp"
#include "diagnostics.hpp"
using Microsoft::WRL::ComPtr;
namespace {
bool ci_only(){
 wchar_t actions[16]{},hosted[32]{};
 GetEnvironmentVariableW(L"GITHUB_ACTIONS",actions,16);
 GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",hosted,32);
 return _wcsicmp(actions,L"true")==0&&_wcsicmp(hosted,L"github-hosted")==0;
}
struct Handle {
 HANDLE h=nullptr;
 explicit Handle(HANDLE value=nullptr):h(value){}
 ~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
 Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete;
 explicit operator bool()const{return h&&h!=INVALID_HANDLE_VALUE;}
};
struct EventGuard{
 Handle handle;
 explicit EventGuard(HANDLE h):handle(h){}
 ~EventGuard(){if(handle)cybtype::set_enabled(handle.h,false);}
};
std::wstring fullpath(std::wstring_view input){
 wchar_t buffer[32768]{};std::wstring name(input);
 DWORD n=GetFullPathNameW(name.c_str(),static_cast<DWORD>(std::size(buffer)),buffer,nullptr);
 return n&&n<std::size(buffer)?std::wstring(buffer,n):std::wstring();
}
bool browser_path(const std::wstring& path){
 for(const auto* env:{L"ProgramFiles",L"ProgramFiles(x86)",L"ProgramW6432"}){
   wchar_t base[32768]{};auto n=GetEnvironmentVariableW(env,base,static_cast<DWORD>(std::size(base)));
   if(!n||n>=std::size(base))continue;
   for(const auto* suffix:{L"\\Google\\Chrome\\Application\\chrome.exe",L"\\Microsoft\\Edge\\Application\\msedge.exe"}){
     auto candidate=fullpath(std::wstring(base)+suffix);
     if(!candidate.empty()&&_wcsicmp(candidate.c_str(),path.c_str())==0)return true;
   }
 }
 return false;
}
bool fixture_token(std::wstring_view token){
 if(token.size()!=43||token.substr(0,11)!=L"CybType_CI_")return false;
 for(wchar_t c:token.substr(11))if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')))return false;
 return true;
}
bool unquoted(std::wstring_view s){return !s.empty()&&s.find_first_of(L"\"\r\n")==std::wstring_view::npos;}
std::wstring quote(const std::wstring& s){return L"\""+s+L"\"";}
struct Search{DWORD pid;std::wstring token;HWND window=nullptr;unsigned count=0;};
bool title_matches(HWND w,const std::wstring& token){
 wchar_t title[512]{},cls[128]{};
 if(!IsWindowVisible(w)||!GetClassNameW(w,cls,128)||_wcsicmp(cls,L"Chrome_WidgetWin_1")!=0||!GetWindowTextW(w,title,512))return false;
 const std::wstring_view t(title);
 return t==token||(t.size()>token.size()+3&&t.substr(0,token.size())==token&&t.substr(token.size(),3)==L" - ");
}
BOOL CALLBACK find_top(HWND w,LPARAM p){
 auto& s=*reinterpret_cast<Search*>(p);DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(pid==s.pid&&title_matches(w,s.token)){s.window=w;++s.count;}
 return TRUE;
}
bool focused(const Search& s){
 if(!s.window||!IsWindow(s.window)||GetForegroundWindow()!=s.window||!title_matches(s.window,s.token))return false;
 DWORD pid=0;DWORD tid=GetWindowThreadProcessId(s.window,&pid);if(!tid||pid!=s.pid)return false;
 GUITHREADINFO info{};info.cbSize=sizeof(info);
 if(!GetGUIThreadInfo(tid,&info)||!info.hwndFocus||
    !(info.hwndFocus==s.window||IsChild(s.window,info.hwndFocus)))return false;
 DWORD focusPid=0;GetWindowThreadProcessId(info.hwndFocus,&focusPid);return focusPid==s.pid;
}
bool send_key(const Search& s,WORD vk){
 if(!focused(s))return false;
 const auto tid=GetWindowThreadProcessId(s.window,nullptr);
 if(LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(tid)))!=LangEn)return false;
 for(int k:{VK_SHIFT,VK_CONTROL,VK_MENU,VK_LWIN,VK_RWIN})if(GetAsyncKeyState(k)&0x8000)return false;
 if(GetKeyState(VK_CAPITAL)&1)return false;
 INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=vk;in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,in,sizeof(INPUT))!=2)return false;
 Sleep(100);return focused(s);
}
WORD key_for(std::string_view c){
 if(c.size()==1&&std::string_view("GHBDTN").find(c[0])!=std::string_view::npos)return static_cast<WORD>(c[0]);
 if(c=="SPACE")return VK_SPACE;
 if(c=="ENTER")return VK_RETURN;
 if(c=="F8")return VK_F8;
 return 0;
}
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG msg{};
 while(GetTickCount64()<end){
   while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
   Sleep(10);
 }
}
struct Module {
 HMODULE h;
 explicit Module(HMODULE value):h(value){}
 ~Module(){if(h)FreeLibrary(h);}
 Module(const Module&)=delete;Module& operator=(const Module&)=delete;
};
void set_bootstrap_scope(HWND field,InputScope scope){
 Module msctf(LoadLibraryExW(L"msctf.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32));
 if(!msctf.h)return;
 using SetScope=HRESULT(WINAPI*)(HWND,InputScope);
 auto f=reinterpret_cast<SetScope>(GetProcAddress(msctf.h,"SetInputScope"));
 if(f)f(field,scope);
}
struct Bootstrap {
 HINSTANCE instance=GetModuleHandleW(nullptr);
 static constexpr const wchar_t* className=L"CybTypeBrowserAcceptanceBootstrap";
 HWND window=nullptr,field=nullptr;ATOM registered=0;
 Bootstrap()=default;
 Bootstrap(const Bootstrap&)=delete;Bootstrap& operator=(const Bootstrap&)=delete;
 bool create(){
   WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=DefWindowProcW;c.lpszClassName=className;
   c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
   registered=RegisterClassW(&c);if(!registered)return false;
   window=CreateWindowW(className,L"CybType CI bootstrap (no input)",WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT,CW_USEDEFAULT,500,240,nullptr,nullptr,instance,nullptr);
   if(!window)return false;
   field=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE,
      16,16,450,140,window,reinterpret_cast<HMENU>(101),instance,nullptr);
   if(!field)return false;
   set_bootstrap_scope(field,IS_TEXT);
   ShowWindow(window,SW_SHOWNORMAL);UpdateWindow(window);SetFocus(field);return true;
 }
 bool focused()const{return window&&field&&GetForegroundWindow()==window&&GetFocus()==field;}
 bool focus(){
   if(!window||!field||!IsWindow(window)||!IsWindow(field))return false;
   pump(250);SetForegroundWindow(window);SetFocus(field);pump(250);return focused();
 }
 ~Bootstrap(){
   if(field&&IsWindow(field))set_bootstrap_scope(field,IS_DEFAULT);
   if(window&&IsWindow(window))DestroyWindow(window);
   if(registered)UnregisterClassW(className,instance);
 }
};
// Node owns this anonymous pipe. Pump the bootstrap STA while waiting so it
// remains responsive to focus changes rather than blocking on std::getline.
bool read_command(HANDLE input,std::string& pending,std::string& cmd){
 for(;;){
   auto n=pending.find('\n');
   if(n!=std::string::npos){cmd=pending.substr(0,n);pending.erase(0,n+1);if(!cmd.empty()&&cmd.back()=='\r')cmd.pop_back();return true;}
   DWORD available=0;
   if(!PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr))return false;
   if(!available){pump(25);continue;}
   char buffer[64];DWORD got=0;
   const DWORD count=available<sizeof(buffer)?available:static_cast<DWORD>(sizeof(buffer));
   if(!ReadFile(input,buffer,count,&got,nullptr)||!got)return false;
   pending.append(buffer,got);if(pending.size()>256)return false;
 }
}
const char* counter_names[]={"activate","sink","test","keydown","permission","process","focus","disabled","readonly","noscope","badscope","scopeok","editdenied","beginrejected","changerejected","start","change","boundary","propertyApi","propertyEmpty","propertyOther","classicPath","classicRoot","classicStyle","classicMask","classicCount","classicView","classicOk","committedReady","committedRejected","transferAdopted","instantSwitched","transitionQueued","transitionFired","transitionCancelled","transitionRejected","nativeUndo"};
static_assert(std::size(counter_names)==Count);
}
int wmain(int argc,wchar_t**argv){
 auto skip=[](const char* reason){std::cout<<"SKIP "<<reason<<std::endl;return 77;};
 auto skip_hr=[](const char* reason,HRESULT hr){
   std::cout<<"SKIP "<<reason<<" (HRESULT=0x"<<std::hex<<static_cast<unsigned long>(hr)<<std::dec<<")"<<std::endl;
   return 77;
 };
 if(!ci_only())return skip("disposable GitHub-hosted CI only");
 if(argc!=6)return 2;
 HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
 if(!input||input==INVALID_HANDLE_VALUE||GetFileType(input)!=FILE_TYPE_PIPE)return skip("isolated command channel unavailable");
 const std::wstring exe=fullpath(argv[1]),profile=fullpath(argv[2]),url=argv[3],token=argv[4],mode=argv[5];
 if(!browser_path(exe)||!fixture_token(token)||!unquoted(exe)||!unquoted(profile)||!unquoted(url)||
    url.rfind(L"file:///",0)!=0||(mode!=L"on"&&mode!=L"off"))return 3;
 // Only a new profile directory nested under this runner's uniquely named temporary fixture.
 wchar_t temp[32768]{};auto n=GetEnvironmentVariableW(L"RUNNER_TEMP",temp,static_cast<DWORD>(std::size(temp)));
 if(!n||n>=std::size(temp))return 3;
 auto expected=fullpath(std::wstring(temp)+L"\\"+token+L"\\profile");
 if(expected.empty()||_wcsicmp(expected.c_str(),profile.c_str())!=0)return 3;
 // Independently validate the URL resolves to the same fresh fixture tree.
 wchar_t localPage[32768]{};DWORD pageLen=static_cast<DWORD>(std::size(localPage));
 if(FAILED(PathCreateFromUrlW(url.c_str(),localPage,&pageLen,0)))return 3;
 const auto expectedPage=fullpath(std::wstring(temp)+LR"(\)"+token+LR"(\fixture.html)");
 if(expectedPage.empty()||_wcsicmp(expectedPage.c_str(),fullpath(localPage).c_str())!=0)return 3;
 DWORD pageAttrs=GetFileAttributesW(expectedPage.c_str()),profileAttrs=GetFileAttributesW(profile.c_str());
 if(pageAttrs==INVALID_FILE_ATTRIBUTES||(pageAttrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||
    profileAttrs==INVALID_FILE_ATTRIBUTES||!(profileAttrs&FILE_ATTRIBUTE_DIRECTORY)||(profileAttrs&FILE_ATTRIBUTE_REPARSE_POINT))return 3;
 std::error_code ec;
 if(!std::filesystem::is_directory(profile,ec)||ec||!std::filesystem::is_empty(profile,ec)||ec)return 3;
 if(cybtype::auto_layout()||cybtype::instant_layout())return skip("another layout session event is active");
 EventGuard permit(cybtype::create_control_event()),universal(cybtype::create_universal_event());
 if(!permit.handle||!universal.handle||!cybtype::set_enabled(permit.handle.h,true)||
    !cybtype::set_enabled(universal.handle.h,mode==L"on"))return skip("fresh consent events unavailable");
 HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(hr))return skip_hr("COM unavailable",hr);
 struct ComGuard{~ComGuard(){CoUninitialize();}} com;
 Module rich(LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32));
 if(!rich.h)return skip_hr("bootstrap RichEdit unavailable",HRESULT_FROM_WIN32(GetLastError()));
 // A TSF manager must be activated on this STA, just as in the owned GUI probe.
 ComPtr<ITfThreadMgr> manager;
 hr=CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(manager.GetAddressOf()));
 if(FAILED(hr))return skip_hr("TSF thread manager unavailable",hr);
 TfClientId cid=TF_CLIENTID_NULL;
 hr=manager->Activate(&cid);
 if(FAILED(hr))return skip_hr("TSF thread manager activation unavailable",hr);
 struct ThreadGuard{ITfThreadMgr* p;~ThreadGuard(){p->Deactivate();}} managerGuard{manager.Get()};
 // Mirror the verified probe: use our own visible document and exact focus
 // before selecting the profile. No test input ever goes to this window.
 Bootstrap bootstrap;
 if(!bootstrap.create())return skip("own bootstrap RichEdit document unavailable");
 if(!bootstrap.focus())return skip("own bootstrap foreground or focus unavailable");
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
 if(FAILED(hr))return skip_hr("TSF profile manager unavailable",hr);
 ComPtr<ITfInputProcessorProfiles> languages;
 hr=profiles.As(&languages);
 if(FAILED(hr))return skip_hr("TSF language interface unavailable",hr);
 LANGID originalLanguage=0;
 hr=languages->GetCurrentLanguage(&originalLanguage);
 if(hr!=S_OK)return skip_hr("current test language unavailable",hr);
 TF_INPUTPROCESSORPROFILE prior{};
 const bool restore=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&prior)==S_OK;
 struct RestoreGuard{
   ITfInputProcessorProfileMgr* p;ITfInputProcessorProfiles* l;Bootstrap* bootstrap;
   TF_INPUTPROCESSORPROFILE prior;LANGID language;bool valid;
   ~RestoreGuard(){
     // Restore only from our still-owned document after closing the browser job.
     bootstrap->focus();
     LANGID now=0;
     if(l->GetCurrentLanguage(&now)==S_OK&&now!=language)l->ChangeCurrentLanguage(language);
     if(valid)p->ActivateProfile(prior.dwProfileType,prior.langid,prior.clsid,prior.guidProfile,prior.hkl,TF_IPPMF_FORSESSION);
     pump(300);
   }
 } restoreGuard{profiles.Get(),languages.Get(),&bootstrap,prior,originalLanguage,restore};
 // This change is allowed only after the disposable-host guard at entry.
 if(originalLanguage!=LangEn){
   hr=languages->ChangeCurrentLanguage(LangEn);
   if(hr!=S_OK)return skip_hr("English test language switch unavailable",hr);
   pump(400);
 }
 LANGID currentLanguage=0;
 hr=languages->GetCurrentLanguage(&currentLanguage);
 if(hr!=S_OK)return skip_hr("English test language verification unavailable",hr);
 if(currentLanguage!=LangEn)return skip_hr("English test language not active",S_FALSE);
 if(!bootstrap.focused())return skip("own bootstrap focus lost before profile activation");
 hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
 if(FAILED(hr))return skip_hr("English test profile activation unavailable",hr);
 const HRESULT activateResult=hr;
 pump(400);
 TF_INPUTPROCESSORPROFILE active{};
 hr=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active);
 if(hr!=S_OK)return skip_hr("active English test profile query unavailable",hr);
 if(active.dwProfileType!=TF_PROFILETYPE_INPUTPROCESSOR||active.langid!=LangEn||active.clsid!=CLSID_CybType||active.guidProfile!=ProfileEn)
   return skip_hr("English test profile not active after activation",activateResult);
 if(!bootstrap.focused())return skip("own bootstrap focus lost after profile activation");
 // The job owns the fresh browser and its descendants. No existing process is ever enumerated for cleanup.
 Handle job(CreateJobObjectW(nullptr,nullptr));JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
 lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))return skip("isolated job unavailable");
 std::wstring command=quote(exe)+L" --user-data-dir="+quote(profile)+L" --remote-debugging-port=0 --remote-debugging-address=127.0.0.1 --no-first-run --no-default-browser-check --disable-background-networking --disable-component-update --disable-sync --disable-extensions --new-window "+quote(url);
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))return skip("browser process unavailable");
 Handle proc(pi.hProcess),thread(pi.hThread);
 if(!AssignProcessToJobObject(job.h,proc.h)){TerminateProcess(proc.h,1);WaitForSingleObject(proc.h,5000);return skip("cannot safely own browser process tree");}
 SetLastError(ERROR_SUCCESS);
 Handle map(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(LONG)*Count,shared_counter_name(pi.dwProcessId).c_str()));
 const bool freshMap=map&&GetLastError()!=ERROR_ALREADY_EXISTS;
 auto* shared=freshMap?static_cast<LONG*>(MapViewOfFile(map.h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(LONG)*Count)):nullptr;
 if(!shared){TerminateJobObject(job.h,1);return skip("synthetic diagnostics map unavailable");}
 struct View{LONG* p;~View(){UnmapViewOfFile(p);}} view{shared};
 if(ResumeThread(thread.h)==DWORD(-1)){TerminateJobObject(job.h,1);return skip("browser launch failed");}
 Search s{pi.dwProcessId,token,nullptr,0};
 std::cout<<"READY "<<s.pid<<std::endl;
 std::string pending,cmd;
 while(read_command(input,pending,cmd)){
   if(cmd=="QUIT"){std::cout<<"OK"<<std::endl;break;}
   if(WaitForSingleObject(proc.h,0)!=WAIT_TIMEOUT){std::cout<<"SKIP owned browser exited"<<std::endl;break;}
   if(cmd=="FOCUS"){
     s.window=nullptr;s.count=0;EnumWindows(find_top,reinterpret_cast<LPARAM>(&s));
     if(s.count!=1){std::cout<<"SKIP exact unique browser window unavailable"<<std::endl;continue;}
     SetForegroundWindow(s.window);pump(250);std::cout<<(focused(s)?"OK":"SKIP exact browser focus unavailable")<<std::endl;continue;
   }
   if(cmd=="CHECK"){std::cout<<(focused(s)?"OK":"SKIP browser focus lost")<<std::endl;continue;}
   if(cmd=="STATS"){
     std::cout<<"STATS {";
     for(unsigned i=0;i<Count;++i)std::cout<<(i?",":"")<<"\""<<counter_names[i]<<"\":"<<InterlockedCompareExchange(shared+i,0,0);
     std::cout<<"}"<<std::endl;continue;
   }
   if(cmd.rfind("KEY ",0)==0){WORD key=key_for(std::string_view(cmd).substr(4));if(!key){std::cout<<"ERROR nonfixture key"<<std::endl;continue;}
     std::cout<<(send_key(s,key)?"OK":"SKIP real keyboard delivery or exact focus failed")<<std::endl;continue;}
   std::cout<<"ERROR nonfixture command"<<std::endl;
 }
 // Termination is limited to the job created here; its initial process is waited on before session cleanup.
 TerminateJobObject(job.h,0);WaitForSingleObject(proc.h,5000);return 0;
}
