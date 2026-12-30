// Read-only, disposable Windows CI experiment. No text retrieval, input
// hooks, SendInput, document/clipboard access, or readings from other apps.
// Every UIA property is requested only from an exact, owned fixture HWND.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <cstdint>
#include <iostream>
#include <optional>
#include <thread>

using Microsoft::WRL::ComPtr;
namespace {
HWND root=nullptr;
DWORD owner_thread=0, owner_process=0;
std::uint64_t focus_epoch=0;
constexpr ULONGLONG request_limit=250, proof_limit=150;

enum class Verdict {
  Unknown, OwnerDenied, FocusDenied, ElementDenied, IdentityDenied,
  PropertyDenied, Protected, ReadOnly, Ambiguous, Slow, Allowed
};
const char* verdict(Verdict v) {
  switch(v) {
    case Verdict::OwnerDenied:return "owner";
    case Verdict::FocusDenied:return "focus";
    case Verdict::ElementDenied:return "element";
    case Verdict::IdentityDenied:return "identity";
    case Verdict::PropertyDenied:return "unsupported-property";
    case Verdict::Protected:return "protected";
    case Verdict::ReadOnly:return "read-only";
    case Verdict::Ambiguous:return "ambiguous-purpose";
    case Verdict::Slow:return "stale-sample";
    case Verdict::Allowed:return "allowed";
    default:return "unknown";
  }
}
bool hosted(){
  wchar_t a[32]{},b[64]{};
  return GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)&&_wcsicmp(a,L"true")==0&&
    GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)&&_wcsicmp(b,L"github-hosted")==0;
}
struct Ticket {HWND field;std::uint64_t epoch;bool fixture_ordinary;};
struct Sample {Ticket ticket{};Verdict result=Verdict::Unknown;ULONGLONG started=0,finished=0;};
bool owner(HWND field) {
  DWORD fp=0,rp=0;
  if(!root||!field||!IsWindow(field)||GetAncestor(field,GA_ROOT)!=root||
     GetWindowThreadProcessId(field,&fp)!=owner_thread||fp!=owner_process||
     GetWindowThreadProcessId(root,&rp)!=owner_thread||rp!=owner_process)return false;
  return true;
}
bool focused(HWND field){
  if(!owner(field)||GetForegroundWindow()!=root||!IsWindowVisible(field)||!IsWindowEnabled(field))return false;
  GUITHREADINFO info{};info.cbSize=sizeof(info);
  return GetGUIThreadInfo(owner_thread,&info)&&info.hwndFocus==field;
}
std::optional<long> number(IUIAutomationElement* e,PROPERTYID id) {
  VARIANT v{};VariantInit(&v);
  const HRESULT hr=e->GetCachedPropertyValueEx(id,TRUE,&v);
  const auto result=(SUCCEEDED(hr)&&v.vt==VT_I4)?std::optional<long>(v.lVal):std::nullopt;
  VariantClear(&v);return result;
}
std::optional<bool> boolean(IUIAutomationElement* e,PROPERTYID id) {
  VARIANT v{};VariantInit(&v);
  const HRESULT hr=e->GetCurrentPropertyValueEx(id,TRUE,&v);
  std::optional<bool> result;
  if(SUCCEEDED(hr)&&v.vt==VT_BOOL&&(v.boolVal==VARIANT_TRUE||v.boolVal==VARIANT_FALSE))
    result=v.boolVal==VARIANT_TRUE;
  VariantClear(&v);return result;
}
// The UIA pointer must correspond to this exact synthetic field. Do not query
// the focused-element result: focus may move between the two native checks.
Verdict inspect(IUIAutomation* uia,IUIAutomationCacheRequest* cache, const Ticket& ticket) {
  const HWND field=ticket.field;
  if(!owner(field))return Verdict::OwnerDenied;
  if(!focused(field))return Verdict::FocusDenied;
  ComPtr<IUIAutomationElement> expected, active;
  if(FAILED(uia->ElementFromHandleBuildCache(field,cache,expected.GetAddressOf()))||!expected||
     !focused(field)||FAILED(uia->GetFocusedElement(active.GetAddressOf()))||!active||
     !focused(field))return Verdict::ElementDenied;
  BOOL same=FALSE;
  if(FAILED(uia->CompareElements(expected.Get(),active.Get(),&same))||!same||
     !focused(field))return Verdict::IdentityDenied;
  active.Reset();
  const auto pid=number(expected.Get(),UIA_ProcessIdPropertyId);
  const auto handle=number(expected.Get(),UIA_NativeWindowHandlePropertyId);
  if(!pid||*pid!=static_cast<long>(owner_process)||!handle||
     static_cast<std::uint32_t>(*handle)!=static_cast<std::uint32_t>(reinterpret_cast<UINT_PTR>(field))||
     !focused(field))return Verdict::IdentityDenied;
  const auto password=boolean(expected.Get(),UIA_IsPasswordPropertyId);
  const LONG_PTR style=GetWindowLongPtrW(field,GWL_STYLE);
  if((password&&*password)||(style&ES_PASSWORD))return Verdict::Protected;
  if(!password||!focused(field))return Verdict::PropertyDenied;
  const auto control=number(expected.Get(),UIA_ControlTypePropertyId);
  const auto has_focus=boolean(expected.Get(),UIA_HasKeyboardFocusPropertyId);
  const auto keyboard=boolean(expected.Get(),UIA_IsKeyboardFocusablePropertyId);
  const auto enabled=boolean(expected.Get(),UIA_IsEnabledPropertyId);
  const auto read_only=boolean(expected.Get(),UIA_ValueIsReadOnlyPropertyId);
  if((style&ES_READONLY)||(read_only&&*read_only))return Verdict::ReadOnly;
  if(!control||(*control!=UIA_EditControlTypeId&&*control!=UIA_DocumentControlTypeId)||
     !has_focus||!*has_focus||!keyboard||!*keyboard||!enabled||!*enabled||
     !read_only||!focused(field))return Verdict::PropertyDenied;
  // A positive ordinary-purpose signal is NOT derived from IsPassword=false.
  // This lab knows its empty fixture's purpose explicitly. A real adapter
  // would need independent positive evidence; unknown/ambiguous is denied.
  if(!ticket.fixture_ordinary)return Verdict::Ambiguous;
  ComPtr<IUIAutomationElement> last;
  same=FALSE;
  if(FAILED(uia->GetFocusedElement(last.GetAddressOf()))||!last||!focused(field)||
     FAILED(uia->CompareElements(expected.Get(),last.Get(),&same))||!same||
     !focused(field))return Verdict::FocusDenied;
  return Verdict::Allowed;
}
void pump(DWORD ms){
  const auto deadline=GetTickCount64()+ms;MSG m{};
  do {
    while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
    Sleep(2);
  }while(GetTickCount64()<deadline);
}
// Persistent COM worker; no first-use setup on the hot path. The cache
// request batches only the eight explicit metadata properties, for one
// element. Never request names, values, text patterns or descendants.
class Sampler {
  struct Request {Ticket ticket;ULONGLONG issued;};
  std::mutex mutex_;
  std::condition_variable signal_;
  std::optional<Request> request_;
  std::optional<Sample> result_;
  bool ready_=false,stop_=false;
  std::thread worker_;
  void run() {
    const HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ComPtr<IUIAutomation> uia;
    ComPtr<IUIAutomationCacheRequest> cache;
    if(SUCCEEDED(init)&&SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(uia.GetAddressOf())))&&uia&&
       SUCCEEDED(uia->CreateCacheRequest(cache.GetAddressOf()))&&cache){
      if(FAILED(cache->put_TreeScope(TreeScope_Element))||
         FAILED(cache->put_AutomationElementMode(AutomationElementMode_Full)))cache.Reset();
      const PROPERTYID properties[]={UIA_ProcessIdPropertyId,UIA_NativeWindowHandlePropertyId,
        UIA_IsPasswordPropertyId,UIA_ControlTypePropertyId,UIA_HasKeyboardFocusPropertyId,
        UIA_IsKeyboardFocusablePropertyId,UIA_IsEnabledPropertyId,UIA_ValueIsReadOnlyPropertyId};
      for(auto id:properties){if(cache&&FAILED(cache->AddProperty(id)))cache.Reset();}
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);ready_=true;
    }
    while(true){
      Request job{};
      {
        std::unique_lock<std::mutex> lock(mutex_);
        signal_.wait(lock,[&]{return stop_||request_.has_value();});
        if(stop_)break;
        job=*request_;request_.reset();
      }
      Sample result{};result.ticket=job.ticket;result.started=job.issued;
      if(uia&&cache)result.result=inspect(uia.Get(),cache.Get(),job.ticket);
      result.finished=GetTickCount64();
      if(result.result==Verdict::Allowed&&(result.finished<result.started||
        result.finished-result.started>request_limit))result.result=Verdict::Slow;
      {
        std::lock_guard<std::mutex> lock(mutex_);result_=result;
      }
    }
    cache.Reset();uia.Reset();if(SUCCEEDED(init))CoUninitialize();
  }
public:
  Sampler():worker_([this]{run();}) {
    const auto deadline=GetTickCount64()+5000;
    for(;;){
      {std::lock_guard<std::mutex> lock(mutex_);if(ready_)break;}
      if(GetTickCount64()>=deadline){std::cerr<<"FAIL: metadata worker setup timeout\n";ExitProcess(23);}
      pump(5);
    }
  }
  ~Sampler(){
    {std::lock_guard<std::mutex> lock(mutex_);stop_=true;}
    signal_.notify_one();worker_.join();
  }
  Sample sample(Ticket ticket){
    Sample refusal{};refusal.ticket=ticket;
    if(!owner(ticket.field)){refusal.result=Verdict::OwnerDenied;return refusal;}
    if(!focused(ticket.field)){refusal.result=Verdict::FocusDenied;return refusal;}
    {
      std::lock_guard<std::mutex> lock(mutex_);
      result_.reset();request_=Request{ticket,GetTickCount64()};
    }
    signal_.notify_one();
    const auto deadline=GetTickCount64()+5000;
    for(;;){
      {std::lock_guard<std::mutex> lock(mutex_);if(result_)return *result_;}
      if(GetTickCount64()>=deadline){std::cerr<<"FAIL: metadata worker timeout\n";ExitProcess(23);}
      pump(5);
    }
  }
};
bool admit(const Sample& proof,ULONGLONG now){
  return proof.result==Verdict::Allowed&&proof.ticket.fixture_ordinary&&
    proof.ticket.epoch==focus_epoch&&focused(proof.ticket.field)&&
    now>=proof.finished&&now-proof.finished<=proof_limit;
}
bool focus(HWND field){
  ++focus_epoch;
  if(!owner(field))return false;
  SetFocus(field);pump(200);return focused(field);
}
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
  if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
  return DefWindowProcW(w,m,p,l);
}
}
int wmain(){
  if(!hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted CI only\n";return 77;}
  owner_thread=GetCurrentThreadId();owner_process=GetCurrentProcessId();
  HMODULE richlib=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!richlib)return 2;
  WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=Wnd;c.lpszClassName=L"CybTypeOwnedMetadataLab";
  if(!RegisterClassW(&c))return 3;
  root=CreateWindowW(c.lpszClassName,L"CybType empty metadata fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
    90,100,710,520,nullptr,nullptr,c.hInstance,nullptr);
  if(!root)return 4;
  auto make=[&](LPCWSTR name,DWORD style,int y){
    return CreateWindowExW(WS_EX_CLIENTEDGE,name,L"",WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,
      20,y,640,45,root,nullptr,c.hInstance,nullptr);
  };
  HWND edit=make(L"EDIT",ES_AUTOHSCROLL,20);
  HWND rich=make(L"RICHEDIT50W",ES_MULTILINE,80);
  HWND masked=make(L"EDIT",ES_PASSWORD|ES_AUTOHSCROLL,140);
  HWND readonly=make(L"EDIT",ES_READONLY,200);
  HWND unknown=make(L"EDIT",ES_AUTOHSCROLL,260);
  HWND button=make(L"BUTTON",BS_PUSHBUTTON,320);
  if(!edit||!rich||!masked||!readonly||!unknown||!button)return 5;
  ShowWindow(root,SW_SHOW);SetForegroundWindow(root);
  Sampler sampler;
  auto test=[&](HWND field,bool ordinary,const char* name){
    if(!focus(field)){std::cerr<<"FAIL: fixture focus "<<name<<"\n";ExitProcess(24);}
    const auto s=sampler.sample(Ticket{field,focus_epoch,ordinary});
    std::cout<<name<<": "<<verdict(s.result)<<" sampled="<<(s.finished>=s.started?s.finished-s.started:0)<<"ms\n";
    return s;
  };
  int rc=0;
  const auto cold=test(edit,true,"ordinary-edit-cold");
  // A slow first provider use never grants permission. Re-request with a
  // new epoch and the now-warm persistent worker; do not extend TTL.
  if(cold.result!=Verdict::Allowed&&cold.result!=Verdict::Slow)rc=9;
  if(cold.result==Verdict::Slow&&admit(cold,GetTickCount64()))rc=9;
  const auto first=test(edit,true,"ordinary-edit-warm");
  if(!admit(first,GetTickCount64()))rc=10;
  if(!rc){
    const auto next=test(rich,true,"ordinary-richedit");
    // A provider without an explicit read-only metadata property is denied.
    // Accept either a genuine positive proof or a specific conservative
    // refusal, NOT an arbitrary failure nor a falsely claimed pass.
    if(next.result!=Verdict::Allowed&&next.result!=Verdict::PropertyDenied)rc=11;
    if(next.result==Verdict::Allowed&&!admit(next,GetTickCount64()))rc=12;
    if(admit(first,GetTickCount64()))rc=13;
    if(!focus(edit)||admit(first,GetTickCount64()))rc=14;
  }
  if(!rc){
    const auto fresh=test(edit,true,"ordinary-edit-fresh");
    if(!admit(fresh,GetTickCount64()))rc=15;
    pump(180);
    if(admit(fresh,GetTickCount64()))rc=16;
  }
  if(!rc){
    const auto p=test(masked,true,"empty-password-control");
    if(p.result!=Verdict::Protected||admit(p,GetTickCount64()))rc=17;
    const auto ro=test(readonly,true,"empty-readonly-control");
    if(ro.result!=Verdict::ReadOnly||admit(ro,GetTickCount64()))rc=18;
    const auto u=test(unknown,false,"ordinary-looking-unknown-purpose");
    if(u.result!=Verdict::Ambiguous||admit(u,GetTickCount64()))rc=19;
    const auto non=test(button,true,"non-text-control");
    if(non.result!=Verdict::PropertyDenied||admit(non,GetTickCount64()))rc=20;
    const auto wrong=sampler.sample(Ticket{edit,focus_epoch,true});
    if(wrong.result!=Verdict::FocusDenied||admit(wrong,GetTickCount64()))rc=21;
    const auto outside=sampler.sample(Ticket{GetDesktopWindow(),focus_epoch,true});
    if(outside.result!=Verdict::OwnerDenied||admit(outside,GetTickCount64()))rc=22;
  }
  DestroyWindow(root);FreeLibrary(richlib);
  if(rc){std::cerr<<"FAIL: owned metadata stage "<<rc<<"\n";return rc;}
  std::cout<<"PASS: actual Windows UI Automation metadata-only positive owned Edit proof; protected, read-only, ambiguous, stale, changed/returned focus and non-owned cases refused. No text or keys read.\n";
  return 0;
}
