#pragma once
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
namespace cyb_lab_uia {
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
// The UIA pointer must correspond to this exact synthetic field. Only a
// native HWND with positive keyboard focus and exact returned identity is admitted.
Verdict inspect(IUIAutomation* uia,IUIAutomationCacheRequest* cache, const Ticket& ticket) {
  const HWND field=ticket.field;
  if(!owner(field))return Verdict::OwnerDenied;
  if(!focused(field))return Verdict::FocusDenied;
  // This route deliberately supports ONLY a native HWND that itself owns
  // keyboard focus. Do not query the desktop-wide focused element: its
  // provider may delay or return a different app after a focus change.
  // Exact native focus, cached UIA HWND/PID/HasKeyboardFocus, and repeated
  // native checks are required; HWND-less accessibility nodes are denied.
  ComPtr<IUIAutomationElement> expected;
  if(FAILED(uia->ElementFromHandleBuildCache(field,cache,expected.GetAddressOf()))||!expected||
     !focused(field))return Verdict::ElementDenied;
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
  if(!focused(field))return Verdict::FocusDenied;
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
  struct Request {Ticket ticket;ULONGLONG issued;DWORD fixture_delay;};
  std::mutex mutex_;
  std::condition_variable signal_;
  std::optional<Request> request_;
  std::optional<Sample> result_;
  bool ready_=false,stop_=false,busy_=false;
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
      if(job.fixture_delay)Sleep(job.fixture_delay); // synthetic regression only; counted in TTL
      if(uia&&cache)result.result=inspect(uia.Get(),cache.Get(),job.ticket);
      result.finished=GetTickCount64();
      if(result.result==Verdict::Allowed&&(result.finished<result.started||
        result.finished-result.started>request_limit))result.result=Verdict::Slow;
      {
        std::lock_guard<std::mutex> lock(mutex_);result_=result;busy_=false;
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
  // UI thread posts only an owned ticket; the UIA lookup happens exclusively
  // on the COM worker. A request still running or an unconsumed result makes
  // a new attempt fail closed instead of queueing obsolete work.
  bool submit(Ticket ticket,ULONGLONG issued,DWORD fixture_delay=0){
    if(!owner(ticket.field)||!focused(ticket.field))return false;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if(busy_||request_||result_)return false;
      busy_=true;request_=Request{ticket,issued,fixture_delay};
    }
    signal_.notify_one();
    return true;
  }
  std::optional<Sample> poll(){
    std::lock_guard<std::mutex> lock(mutex_);
    auto copy=result_;result_.reset();return copy;
  }
  bool idle(){
    std::lock_guard<std::mutex> lock(mutex_);
    return !busy_&&!request_&&!result_;
  }
  Sample sample(Ticket ticket){
    Sample refusal{};refusal.ticket=ticket;
    if(!owner(ticket.field)){refusal.result=Verdict::OwnerDenied;return refusal;}
    if(!focused(ticket.field)){refusal.result=Verdict::FocusDenied;return refusal;}
    if(!submit(ticket,GetTickCount64()))return refusal;
    const auto deadline=GetTickCount64()+5000;
    for(;;){
      if(auto result=poll())return *result;
      if(GetTickCount64()>=deadline){std::cerr<<"FAIL: metadata worker timeout\n";ExitProcess(23);}
      pump(5);
    }
  }
};
} // namespace cyb_lab_uia
