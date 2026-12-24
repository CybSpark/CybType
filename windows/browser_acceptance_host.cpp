#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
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
const char* counter_names[]={"activate","sink","test","keydown","permission","process","focus","disabled","readonly","noscope","badscope","scopeok","editdenied","beginrejected","changerejected","start","change","boundary","propertyApi","propertyEmpty","propertyOther","classicPath","classicRoot","classicStyle","classicMask","classicCount","classicView","classicOk","committedReady","committedRejected","transferAdopted","instantSwitched","transitionQueued","transitionFired","transitionCancelled","transitionRejected","nativeUndo"};
static_assert(std::size(counter_names)==Count);
}
int wmain(int argc,wchar_t**argv){
 auto skip=[](const char* reason){std::cout<<"SKIP "<<reason<<std::endl;return 77;};
 if(!ci_only())return skip("disposable GitHub-hosted CI only");
 if(argc!=6)return 2;
 const std::wstring exe=fullpath(argv[1]),profile=fullpath(argv[2]),url=argv[3],token=argv[4],mode=argv[5];
 if(!browser_path(exe)||!fixture_token(token)||!unquoted(exe)||!unquoted(profile)||!unquoted(url)||
    url.rfind(L"file:///",0)!=0||(mode!=L"on"&&mode!=L"off"))return 3;
 // Only a new profile directory nested under this runner's uniquely named temporary fixture.
 wchar_t temp[32768]{};auto n=GetEnvironmentVariableW(L"RUNNER_TEMP",temp,static_cast<DWORD>(std::size(temp)));
 if(!n||n>=std::size(temp))return 3;
 auto expected=fullpath(std::wstring(temp)+L"\\"+token+L"\\profile");
 if(expected.empty()||_wcsicmp(expected.c_str(),profile.c_str())!=0)return 3;
 std::error_code ec;
 if(!std::filesystem::is_directory(profile,ec)||ec||!std::filesystem::is_empty(profile,ec)||ec)return 3;
 if(cybtype::auto_layout()||cybtype::instant_layout())return skip("another layout session event is active");
 EventGuard permit(cybtype::create_control_event()),universal(cybtype::create_universal_event());
 if(!permit.handle||!universal.handle||!cybtype::set_enabled(permit.handle.h,true)||
    !cybtype::set_enabled(universal.handle.h,mode==L"on"))return skip("fresh consent events unavailable");
 HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(hr))return skip("COM unavailable");
 struct ComGuard{~ComGuard(){CoUninitialize();}} com;
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
 if(FAILED(hr))return skip("TSF profile manager unavailable");
 TF_INPUTPROCESSORPROFILE prior{};const bool restore=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&prior)==S_OK;
 struct RestoreGuard{
   ITfInputProcessorProfileMgr* p;TF_INPUTPROCESSORPROFILE prior;bool valid;
   ~RestoreGuard(){if(valid)p->ActivateProfile(prior.dwProfileType,prior.langid,prior.clsid,prior.guidProfile,prior.hkl,TF_IPPMF_FORSESSION);}
 } restoreGuard{profiles.Get(),prior,restore};
 hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION);
 if(hr!=S_OK)return skip("English test profile activation unavailable");
 // The job owns the fresh browser and its descendants. No existing process is ever enumerated for cleanup.
 Handle job(CreateJobObjectW(nullptr,nullptr));JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
 lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))return skip("isolated job unavailable");
 std::wstring command=quote(exe)+L" --user-data-dir="+quote(profile)+L" --remote-debugging-port=0 --remote-debugging-address=127.0.0.1 --no-first-run --no-default-browser-check --disable-background-networking --disable-component-update --disable-sync --disable-extensions --new-window "+quote(url);
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))return skip("browser process unavailable");
 Handle proc(pi.hProcess),thread(pi.hThread);
 if(!AssignProcessToJobObject(job.h,proc.h)){TerminateProcess(proc.h,1);WaitForSingleObject(proc.h,5000);return skip("cannot safely own browser process tree");}
 Handle map(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(LONG)*Count,shared_counter_name(pi.dwProcessId).c_str()));
 auto* shared=map?static_cast<LONG*>(MapViewOfFile(map.h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(LONG)*Count)):nullptr;
 if(!shared){TerminateJobObject(job.h,1);return skip("synthetic diagnostics map unavailable");}
 struct View{LONG* p;~View(){UnmapViewOfFile(p);}} view{shared};
 if(ResumeThread(thread.h)==DWORD(-1)){TerminateJobObject(job.h,1);return skip("browser launch failed");}
 Search s{pi.dwProcessId,token,nullptr,0};
 std::cout<<"READY "<<s.pid<<std::endl;
 for(std::string cmd;std::getline(std::cin,cmd);){
   if(cmd=="QUIT"){std::cout<<"OK"<<std::endl;break;}
   if(WaitForSingleObject(proc.h,0)!=WAIT_TIMEOUT){std::cout<<"SKIP owned browser exited"<<std::endl;break;}
   if(cmd=="FOCUS"){
     s.window=nullptr;s.count=0;EnumWindows(find_top,reinterpret_cast<LPARAM>(&s));
     if(s.count!=1){std::cout<<"SKIP exact unique browser window unavailable"<<std::endl;continue;}
     SetForegroundWindow(s.window);Sleep(250);std::cout<<(focused(s)?"OK":"SKIP exact browser focus unavailable")<<std::endl;continue;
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
