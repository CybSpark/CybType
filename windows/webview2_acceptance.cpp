#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <inputscope.h>
#include <wrl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <array>
#include <filesystem>
#include <iostream>
#include <memory>
#include <iterator>
#include <string>
#include <string_view>
#include "settings.hpp"
#include "tsf_ids.hpp"
#include "diagnostics.hpp"
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;
namespace {
constexpr wchar_t FixtureTitle[]=L"CybType CI WebView2 Fixture";
constexpr wchar_t WindowClass[]=L"CybTypeCISyntheticWebView2";
bool ci_only(){
 wchar_t a[16]{},b[32]{};
 GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,16);GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,32);
 return _wcsicmp(a,L"true")==0&&_wcsicmp(b,L"github-hosted")==0;
}
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG msg{};
 while(GetTickCount64()<end){
  while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  Sleep(10);
 }
}
template<class Pred> bool await_for(Pred pred,DWORD ms=15000){
 const auto end=GetTickCount64()+ms;
 while(!pred()&&GetTickCount64()<end)pump(25);
 return pred();
}
struct Handle{
 HANDLE h=nullptr;
 explicit Handle(HANDLE value=nullptr):h(value){}
 ~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
 Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
};
struct EventGuard{
 Handle handle;
 explicit EventGuard(HANDLE h):handle(h){}
 ~EventGuard(){if(handle.h)cybtype::set_enabled(handle.h,false);}
};
std::wstring fullpath(std::wstring_view raw){
 wchar_t out[32768]{};auto n=GetFullPathNameW(std::wstring(raw).c_str(),static_cast<DWORD>(std::size(out)),out,nullptr);
 return n&&n<std::size(out)?std::wstring(out,n):std::wstring();
}
bool fixture_dir(const std::wstring& path){
 wchar_t temp[32768]{};auto n=GetEnvironmentVariableW(L"RUNNER_TEMP",temp,static_cast<DWORD>(std::size(temp)));
 if(!n||n>=std::size(temp))return false;
 const auto sep=path.find_last_of(L'\\');
 if(sep==std::wstring::npos||_wcsicmp(path.substr(0,sep).c_str(),fullpath(temp).c_str()))return false;
 const auto leaf=path.substr(sep+1);constexpr std::wstring_view prefix=L"CybType_WebView2_CI_";
 if(leaf.size()!=prefix.size()+32||leaf.substr(0,prefix.size())!=prefix)return false;
 for(auto c:leaf.substr(prefix.size()))if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')))return false;
 const DWORD a=GetFileAttributesW(path.c_str());
 if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&FILE_ATTRIBUTE_REPARSE_POINT))return false;
 std::error_code ec;return std::filesystem::is_empty(path,ec)&&!ec;
}
void set_scope(HWND child,InputScope scope){
 HMODULE dll=LoadLibraryExW(L"msctf.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!dll)return;
 using Func=HRESULT(WINAPI*)(HWND,InputScope);
 auto f=reinterpret_cast<Func>(GetProcAddress(dll,"SetInputScope"));if(f)f(child,scope);
 FreeLibrary(dll);
}
struct Counters{
 Handle map;
 LONG* data=nullptr;
 explicit Counters(DWORD pid){
  SetLastError(ERROR_SUCCESS);
  map.h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(LONG)*Count,shared_counter_name(pid).c_str());
  if(map.h&&GetLastError()!=ERROR_ALREADY_EXISTS)data=static_cast<LONG*>(MapViewOfFile(map.h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(LONG)*Count));
 }
 ~Counters(){if(data)UnmapViewOfFile(data);}
 LONG value(Counter c)const{return data?InterlockedCompareExchange(data+c,0,0):0;}
};
bool step(const char* label,HRESULT hr){
 if(FAILED(hr)){std::cerr<<"WEBVIEW2_STAGE_FAILURE "<<label<<" HRESULT=0x"<<std::hex<<static_cast<unsigned long>(hr)<<std::dec<<std::endl;return false;}
 return true;
}
bool local_fixture_uri(LPCWSTR uri){
 if(!uri)return false;
 const std::wstring_view value(uri);
 return value==L"about:blank"||value.rfind(L"data:text/html",0)==0;
}
struct Result{bool done=false;HRESULT hr=E_PENDING;std::wstring value;};
struct Host{
 HINSTANCE hinst=GetModuleHandleW(nullptr);HWND window=nullptr,bootstrap=nullptr;ATOM cls=0;HMODULE rich=nullptr;
 ComPtr<ICoreWebView2Environment> env;ComPtr<ICoreWebView2Controller> controller;ComPtr<ICoreWebView2> view;
 DWORD browserPid=0;bool created=false,navigated=false;HRESULT creation=E_PENDING;bool navOk=false;
 ~Host(){
  if(controller)controller->Close();
  view.Reset();controller.Reset();env.Reset();
  if(bootstrap&&IsWindow(bootstrap))set_scope(bootstrap,IS_DEFAULT);
  if(window&&IsWindow(window))DestroyWindow(window);
  if(cls)UnregisterClassW(WindowClass,hinst);
  if(rich)FreeLibrary(rich);
 }
 bool create_window(){
  rich=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!rich)return false;
  WNDCLASSW c{};c.hInstance=hinst;c.lpfnWndProc=DefWindowProcW;c.lpszClassName=WindowClass;
  c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
  cls=RegisterClassW(&c);if(!cls)return false;
  window=CreateWindowW(WindowClass,FixtureTitle,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,760,560,nullptr,nullptr,hinst,nullptr);
  if(!window)return false;
  bootstrap=CreateWindowExW(WS_EX_CLIENTEDGE,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE,12,12,700,400,window,nullptr,hinst,nullptr);
  if(!bootstrap)return false;
  set_scope(bootstrap,IS_TEXT);ShowWindow(window,SW_SHOWNORMAL);UpdateWindow(window);
  SetForegroundWindow(window);SetFocus(bootstrap);pump(300);
  return GetForegroundWindow()==window&&GetFocus()==bootstrap;
 }
 bool init(const std::wstring& profile){
  auto options=Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();if(!options)return false;
  if(FAILED(options->put_AdditionalBrowserArguments(L"--disable-background-networking --disable-component-update --disable-sync --no-first-run --no-default-browser-check")))return false;
  creation=CreateCoreWebView2EnvironmentWithOptions(nullptr,profile.c_str(),options.Get(),
   Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
    [this](HRESULT h,ICoreWebView2Environment* value)->HRESULT{
     if(FAILED(h)||!value){creation=FAILED(h)?h:E_FAIL;created=true;return S_OK;}
     env=value;
     creation=env->CreateCoreWebView2Controller(window,
      Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
       [this](HRESULT hr,ICoreWebView2Controller* c)->HRESULT{
        creation=hr;
        if(SUCCEEDED(hr)&&c){
         controller=c;creation=controller->get_CoreWebView2(view.GetAddressOf());
         if(SUCCEEDED(creation)){
          RECT rect{};GetClientRect(window,&rect);controller->put_Bounds(rect);controller->put_IsVisible(TRUE);
          UINT32 id=0;if(SUCCEEDED(view->get_BrowserProcessId(&id)))browserPid=id;
         }
        }
        created=true;return S_OK;
       }).Get());
     if(FAILED(creation))created=true;
     return S_OK;
    }).Get());
  if(!step("environment_request",creation))return false;
  if(!await_for([&]{return created;},30000)){std::cerr<<"WEBVIEW2_STAGE_TIMEOUT environment_controller"<<std::endl;return false;}
  if(!step("environment_controller",creation)||!view||!browserPid){std::cerr<<"WEBVIEW2_STAGE_NO_VIEW_OR_PID"<<std::endl;return false;}
  std::cout<<"WEBVIEW2_ENV_CONTROLLER_READY"<<std::endl;
  ShowWindow(bootstrap,SW_HIDE);
  ComPtr<ICoreWebView2Settings> settings;
  if(!step("settings",view->get_Settings(settings.GetAddressOf()))||!settings||
     !step("devtools_off",settings->put_AreDevToolsEnabled(FALSE))||!step("webmessage_off",settings->put_IsWebMessageEnabled(FALSE))||
     !step("hostobjects_off",settings->put_AreHostObjectsAllowed(FALSE))||!step("contextmenus_off",settings->put_AreDefaultContextMenusEnabled(FALSE)))return false;
  EventRegistrationToken token{};
  if(!step("navigation_guard",view->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
    [](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args)->HRESULT{
     LPWSTR uri=nullptr;HRESULT h=args->get_Uri(&uri);
     bool allowed=SUCCEEDED(h)&&local_fixture_uri(uri);
     if(!allowed)std::cerr<<"WEBVIEW2_NONLOCAL_NAV_BLOCKED"<<std::endl;
     if(uri)CoTaskMemFree(uri);
     return allowed?S_OK:args->put_Cancel(TRUE);
    }).Get(),&token)))return false;
  if(!step("newwindow_guard",view->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
     [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a)->HRESULT{return a->put_Handled(TRUE);}).Get(),&token)))return false;
  if(!step("resource_filter",view->AddWebResourceRequestedFilter(L"*",COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL)))return false;
  if(!step("resource_guard",view->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
    [this](ICoreWebView2*,ICoreWebView2WebResourceRequestedEventArgs* a)->HRESULT{
     ComPtr<ICoreWebView2WebResourceRequest> req;LPWSTR uri=nullptr;
     bool local=SUCCEEDED(a->get_Request(req.GetAddressOf()))&&req&&SUCCEEDED(req->get_Uri(&uri))&&local_fixture_uri(uri);
     if(uri)CoTaskMemFree(uri);
     if(local)return S_OK;
     ComPtr<ICoreWebView2WebResourceResponse> response;
     HRESULT hr=env->CreateWebResourceResponse(nullptr,403,L"Blocked",L"Content-Type: text/plain",response.GetAddressOf());
     return SUCCEEDED(hr)&&response?a->put_Response(response.Get()):E_FAIL;
    }).Get(),&token)))return false;
  if(!step("navigation_completed_handler",view->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
    [this](ICoreWebView2*,ICoreWebView2NavigationCompletedEventArgs* a)->HRESULT{
      BOOL ok=FALSE;navOk=SUCCEEDED(a->get_IsSuccess(&ok))&&ok;navigated=true;return S_OK;
    }).Get(),&token)))return false;
  const wchar_t* html=LR"HTML(<!doctype html><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; form-action 'none'; base-uri 'none'"><title>CybType CI WebView2 Fixture</title><style>body{font:18px system-ui;padding:20px}label{display:block;margin:10px}textarea,input{font:18px system-ui;width:340px}</style><h1>Synthetic local typing test</h1><label>Ordinary<textarea id="ordinary" inputmode="text" spellcheck="false"></textarea></label><label>Dummy password<input id="password" type="password" autocomplete="new-password"></label><label>Email<input id="email" type="email" inputmode="email" autocomplete="off"></label><label>URL<input id="url" type="url" inputmode="url" autocomplete="off"></label></body>)HTML";
  if(!step("navigate_fixture",view->NavigateToString(html)))return false;
  if(!await_for([&]{return navigated;},15000)){std::cerr<<"WEBVIEW2_STAGE_TIMEOUT navigation"<<std::endl;return false;}
  std::cout<<(navOk?"WEBVIEW2_LOCAL_NAV_READY":"WEBVIEW2_LOCAL_NAV_FAILED")<<std::endl;
  return navOk;
 }
 bool literal_script(const std::wstring& script){
  auto r=std::make_shared<Result>();
  HRESULT hr=view->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
   [r](HRESULT code,LPCWSTR value)->HRESULT{r->hr=code;if(value)r->value=value;r->done=true;return S_OK;}).Get());
  return SUCCEEDED(hr)&&await_for([&]{return r->done;},5000)&&SUCCEEDED(r->hr)&&r->value==L"true";
 }
 static bool field(std::wstring_view id){return id==L"ordinary"||id==L"password"||id==L"email"||id==L"url";}
 static std::wstring js_quote(std::wstring_view value){
  std::wstring out=L"\"";
  for(auto ch:value){if(ch==L'\\'||ch==L'\"'){out+=L'\\';out+=ch;}else if(ch==L'\n')out+=L"\\n";else out+=ch;}
  return out+L"\"";
 }
 bool exact_focus()const{
  if(!window||GetForegroundWindow()!=window)return false;
  DWORD owner=0;GetWindowThreadProcessId(window,&owner);if(owner!=GetCurrentProcessId())return false;
  GUITHREADINFO info{};info.cbSize=sizeof(info);
  if(!GetGUIThreadInfo(0,&info)||!info.hwndFocus||!(info.hwndFocus==window||IsChild(window,info.hwndFocus)))return false;
  DWORD pid=0;DWORD tid=GetWindowThreadProcessId(info.hwndFocus,&pid);
  if(!tid||(pid!=GetCurrentProcessId()&&pid!=browserPid))return false;
  return LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(tid)))==LangEn;
 }
 bool active(std::wstring_view id){
  if(!field(id))return false;
  return exact_focus()&&literal_script(L"document.title==="+js_quote(FixtureTitle)+L"&&document.hasFocus()&&document.activeElement.id==="+js_quote(id));
 }
 bool focus_field(std::wstring_view id){
  if(!field(id))return false;
  SetForegroundWindow(window);
  if(FAILED(controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC)))return false;
  pump(250);
  if(!literal_script(L"(()=>{if(document.title!=="+js_quote(FixtureTitle)+L")return false;const e=document.getElementById("+js_quote(id)+L");if(!e)return false;e.value='';e.focus();return document.activeElement===e;})()"))return false;
  return await_for([&]{return active(id);},3000)&&equals(id,L"");
 }
 bool equals(std::wstring_view id,std::wstring_view expected){
  if(!field(id))return false;
  return literal_script(L"document.title==="+js_quote(FixtureTitle)+L"&&document.hasFocus()&&document.activeElement.id==="+js_quote(id)+L"&&document.getElementById("+js_quote(id)+L").value==="+js_quote(expected));
 }
 bool key(std::wstring_view id,WORD vk){
  if(!active(id))return false;
  for(int m:{VK_SHIFT,VK_CONTROL,VK_MENU,VK_LWIN,VK_RWIN})if(GetAsyncKeyState(m)&0x8000)return false;
  if(GetKeyState(VK_CAPITAL)&1)return false;
  INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=vk;in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
  if(SendInput(2,in,sizeof(INPUT))!=2)return false;
  pump(100);return active(id);
 }
 bool type(std::wstring_view id,std::string_view word){
  for(char c:word){
   if(c<'a'||c>'z')return false;
   if(!key(id,static_cast<WORD>(c-'a'+'A')))return false;
  }
  return key(id,VK_SPACE);
 }
 void close_and_bootstrap(){
  if(controller)controller->Close();view.Reset();controller.Reset();env.Reset();
  ShowWindow(bootstrap,SW_SHOW);SetForegroundWindow(window);SetFocus(bootstrap);pump(250);
 }
};
int skipped(const char* reason){std::cout<<"SKIP "<<reason<<std::endl;return 77;}
}
int wmain(int argc,wchar_t**argv){
 if(!ci_only()||argc!=2)return skipped("disposable hosted runner required");
 const auto profile=fullpath(argv[1]);if(!fixture_dir(profile))return 2;
 LPWSTR version=nullptr;HRESULT hr=GetAvailableCoreWebView2BrowserVersionString(nullptr,&version);
 if(FAILED(hr)||!version){if(version)CoTaskMemFree(version);return skipped("WebView2 runtime unavailable");}
 std::wcout<<L"WebView2 runtime version: "<<version<<std::endl;
 CoTaskMemFree(version);
 EventGuard permit(cybtype::create_control_event()),universal(cybtype::create_universal_event());
 if(!permit.handle.h||!universal.handle.h||!cybtype::set_enabled(permit.handle.h,true)||!cybtype::set_enabled(universal.handle.h,false))return skipped("fresh consent unavailable");
 hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(hr))return skipped("STA unavailable");
 struct ComGuard{~ComGuard(){CoUninitialize();}} com;
 Host host;
 if(!host.create_window())return skipped("owned bootstrap focus unavailable");
 Counters parent(GetCurrentProcessId());if(!parent.data)return skipped("host diagnostics unavailable");
 ComPtr<ITfThreadMgr> manager;
 if(FAILED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(manager.GetAddressOf()))))return skipped("TSF manager unavailable");
 TfClientId cid=TF_CLIENTID_NULL;if(FAILED(manager->Activate(&cid)))return skipped("TSF activation unavailable");
 struct ThreadGuard{ITfThreadMgr* p;~ThreadGuard(){p->Deactivate();}} managerGuard{manager.Get()};
 ComPtr<ITfInputProcessorProfileMgr> profiles;ComPtr<ITfInputProcessorProfiles> languages;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf())))||FAILED(profiles.As(&languages)))return skipped("profile manager unavailable");
 LANGID original=0;if(languages->GetCurrentLanguage(&original)!=S_OK)return skipped("language unavailable");
 TF_INPUTPROCESSORPROFILE prior{};const bool restore=profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&prior)==S_OK;
 if(!restore)return skipped("prior profile not available for safe restore");
 struct RestoreGuard{
  Host& host;ITfInputProcessorProfileMgr* p;ITfInputProcessorProfiles* l;TF_INPUTPROCESSORPROFILE prior;LANGID language;
  ~RestoreGuard(){host.close_and_bootstrap();LANGID now=0;if(l->GetCurrentLanguage(&now)==S_OK&&now!=language)l->ChangeCurrentLanguage(language);p->ActivateProfile(prior.dwProfileType,prior.langid,prior.clsid,prior.guidProfile,prior.hkl,TF_IPPMF_FORSESSION);pump(250);}
 } guard{host,profiles.Get(),languages.Get(),prior,original};
 if(original!=LangEn&&languages->ChangeCurrentLanguage(LangEn)!=S_OK)return skipped("English test language unavailable");
 pump(300);
 if(GetForegroundWindow()!=host.window||GetFocus()!=host.bootstrap)return skipped("bootstrap focus lost");
 if(FAILED(profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,LangEn,CLSID_CybType,ProfileEn,nullptr,TF_IPPMF_FORSESSION)))return skipped("CybType profile activation failed");
 pump(300);TF_INPUTPROCESSORPROFILE active{};
 if(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active)!=S_OK||
    active.dwProfileType!=TF_PROFILETYPE_INPUTPROCESSOR||active.langid!=LangEn||active.clsid!=CLSID_CybType||active.guidProfile!=ProfileEn)
  return skipped("CybType active profile not confirmed");
 if(!host.init(profile))return skipped("isolated WebView2 initialization unavailable");
 if(host.browserPid==GetCurrentProcessId())return skipped("unexpected browser process identity");
 Counters browser(host.browserPid);if(!browser.data)return skipped("browser diagnostics unavailable");
 auto count=[&](Counter c){return parent.value(c)+browser.value(c);};
 struct Case{const wchar_t* field;const char* word;const wchar_t* raw;const wchar_t* repaired;bool protectedField;};
 const Case cases[]={
  {L"ordinary","ghbdtn",L"ghbdtn",L"привет",false},
  {L"ordinary","hello",L"hello",L"Hello",false},
  {L"password","ghbdtn",L"ghbdtn",L"",true},
  {L"email","ghbdtn",L"ghbdtn",L"",true},
  {L"url","ghbdtn",L"ghbdtn",L"",true}};
 std::array<std::wstring,5> baseline{};
 for(size_t i=0;i<std::size(cases);++i){
  auto& c=cases[i];if(!host.focus_field(c.field)||!host.type(c.field,c.word))return skipped("exact baseline focus/input unavailable");
  const auto raw=std::wstring(c.raw)+L" ";
  if(host.equals(c.field,raw))baseline[i]=raw;
  else if(c.protectedField&&host.equals(c.field,c.raw))baseline[i]=c.raw;
  else return skipped("baseline literal input unavailable");
  if(!host.key(c.field,VK_RETURN))return skipped("baseline commit unavailable");
  const auto end=baseline[i]+(c.protectedField?L"":L"\n");
  if(!host.equals(c.field,end))return skipped("baseline commit differs");
 }
 if(!cybtype::set_enabled(universal.handle.h,true))return skipped("system preview unavailable");
 for(size_t i=0;i<std::size(cases);++i){
  auto& c=cases[i];if(!host.focus_field(c.field))return skipped("candidate focus unavailable");
  LONG beforeScope=count(ScopeOk),beforeTest=count(TestKey);
  if(!host.type(c.field,c.word))return skipped("candidate physical input unavailable");
  const auto raw=baseline[i],committed=raw+(c.protectedField?L"":L"\n");
  if(c.protectedField){
   if(!host.equals(c.field,raw)||!host.key(c.field,VK_RETURN)||!host.equals(c.field,committed)||count(ScopeOk)!=beforeScope){
    std::cerr<<"SYNTHETIC_PROTECTED_FIELD_FAILURE"<<std::endl;return 3;
   }
   std::cout<<"SYNTHETIC_PROTECTED_FIELD_PASSTHROUGH"<<std::endl;continue;
  }
  const auto repaired=std::wstring(c.repaired)+L" ";
  const bool changed=host.equals(c.field,repaired)||
    (i==0&&host.equals(c.field,L"Привет "));
  if(changed){
   if(count(ScopeOk)<=beforeScope||!host.key(c.field,VK_F8)||!host.key(c.field,VK_RETURN)||!host.equals(c.field,committed)){
     std::cerr<<"ORDINARY_CORRECTION_SCOPE_OR_UNDO_FAILURE"<<std::endl;return 4;}
   std::cout<<(i==0?"SYNTHETIC_LAYOUT_AND_F8":"SYNTHETIC_CAPITAL_AND_F8")<<std::endl;
  }else{
   if(!host.equals(c.field,raw)||!host.key(c.field,VK_RETURN))return 5;
   if(host.equals(c.field,committed)){
    std::cout<<(i==0?"SYNTHETIC_LAYOUT_LITERAL":"SYNTHETIC_CAPITAL_LITERAL")<<(count(TestKey)>beforeTest?"_TSF_OBSERVED":"_TSF_DELIVERY_UNVERIFIED")<<std::endl;
   }else if(host.equals(c.field,repaired+L"\n")||(i==0&&host.equals(c.field,L"Привет \n"))){
    // A transitory edit may only appear after Enter. Repeat on a clean field
    // and prove exact F8 before committing; no arbitrary previous text read.
    if(count(ScopeOk)<=beforeScope||!host.focus_field(c.field)||!host.type(c.field,c.word)||
       !host.key(c.field,VK_F8)||!host.key(c.field,VK_RETURN)||!host.equals(c.field,committed))return 6;
    std::cout<<(i==0?"SYNTHETIC_LAYOUT_DEFERRED_AND_F8":"SYNTHETIC_CAPITAL_DEFERRED_AND_F8")<<std::endl;
   }else return 7;
  }
 }
 std::cout<<"SYNTHETIC_WEBVIEW2_TEST_COMPLETE (not ChatGPT Desktop)"<<std::endl;
 return 0;
}
