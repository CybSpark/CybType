// Read-only provider experiment. Disposable hosted CI, exact launched browser
// and one synthetic local control. No global keyboard hooks or real user data.
// Whole-value writes are permitted ONLY for the single-line owned fixture.
#include "owned_uia.hpp"
#include <tlhelp32.h>
#include <string>
#include <string_view>
#include <array>
#include <vector>
#include <cwchar>
using cyb_lab_uia::pump;
namespace {
std::optional<long> number(IUIAutomationElement* e,PROPERTYID id){
 VARIANT v{};const HRESULT hr=e->GetCurrentPropertyValueEx(id,TRUE,&v);
 auto n=SUCCEEDED(hr)&&v.vt==VT_I4?std::optional<long>(v.lVal):std::nullopt;
 VariantClear(&v);return n;
}
bool in_tree(DWORD p,DWORD owner){
 if(!p||!owner)return false;
 HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 if(s==INVALID_HANDLE_VALUE)return false;
 std::vector<std::pair<DWORD,DWORD>> list;
 PROCESSENTRY32W e{};e.dwSize=sizeof(e);
 if(Process32FirstW(s,&e))do{list.emplace_back(e.th32ProcessID,e.th32ParentProcessID);}while(Process32NextW(s,&e));
 CloseHandle(s);
 for(unsigned depth=0;depth<16;++depth){
   if(p==owner)return true;
   DWORD next=0;for(auto a:list)if(a.first==p){next=a.second;break;}
   if(!next||next==p)break;p=next;
 }
 return false;
}
struct Scope {
 DWORD owner{};HANDLE process{};HWND root{};std::wstring token;
 bool live()const{return process&&WaitForSingleObject(process,0)==WAIT_TIMEOUT;}
 bool root_ok(HWND h)const{
   if(!live()||!h||!IsWindow(h)||GetAncestor(h,GA_ROOT)!=h)return false;
   DWORD p=0;GetWindowThreadProcessId(h,&p);
   if(p!=owner)return false;
   wchar_t title[512]{};GetWindowTextW(h,title,512);
   return std::wstring_view(title).find(token)!=std::wstring_view::npos;
 }
 bool focus()const{return root_ok(root)&&GetForegroundWindow()==root;}
 bool owns(IUIAutomation* uia,IUIAutomationElement* e)const{
   if(!focus()||!e)return false;
   auto pid=number(e,UIA_ProcessIdPropertyId);
   if(!pid||*pid<=0||!in_tree(static_cast<DWORD>(*pid),owner))return false;
   ComPtr<IUIAutomationElement> expected;ComPtr<IUIAutomationTreeWalker> walker;
   if(FAILED(uia->ElementFromHandle(root,expected.GetAddressOf()))||!expected||
      FAILED(uia->get_RawViewWalker(walker.GetAddressOf()))||!walker)return false;
   ComPtr<IUIAutomationElement> node=e;
   for(unsigned i=0;i<32&&node&&focus();++i){
     BOOL same=FALSE;
     if(FAILED(uia->CompareElements(node.Get(),expected.Get(),&same)))return false;
     if(same)return focus();
     ComPtr<IUIAutomationElement> parent;
     if(FAILED(walker->GetParentElement(node.Get(),parent.GetAddressOf())))break;
     node=parent;
   }
   return false;
 }
 bool exact(IUIAutomation* uia,IUIAutomationElement* e)const{
   if(!owns(uia,e))return false;
   ComPtr<IUIAutomationElement> current;BOOL same=FALSE;
   return SUCCEEDED(uia->GetFocusedElement(current.GetAddressOf()))&&current&&
     focus()&&SUCCEEDED(uia->CompareElements(e,current.Get(),&same))&&same&&focus();
 }
};
BOOL CALLBACK find_root(HWND h,LPARAM p){
 auto& s=*reinterpret_cast<Scope*>(p);if(s.root_ok(h)){s.root=h;return FALSE;}return TRUE;
}
const char* bit(std::optional<bool> x){return !x?"unknown":*x?"yes":"no";}
struct EventHandler final : IUIAutomationEventHandler {
 std::atomic<ULONG> refs{1},count{0};std::atomic<bool> enabled{true};
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id==IID_IUnknown||id==__uuidof(IUIAutomationEventHandler)){
     *out=static_cast<IUIAutomationEventHandler*>(this);AddRef();return S_OK;}
   return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement*,EVENTID event)override{
   if(enabled&&event==UIA_Text_TextChangedEventId)++count;return S_OK;
 }
};
struct Caret {std::optional<bool> active,collapsed,end;};
Caret caret(IUIAutomationElement* e,bool check_end=false){
 Caret c;ComPtr<IUIAutomationTextPattern2> pattern;ComPtr<IUIAutomationTextRange> range;
 BOOL active=FALSE;int relation=1;
 if(FAILED(e->GetCurrentPatternAs(UIA_TextPattern2Id,IID_PPV_ARGS(pattern.GetAddressOf())))||!pattern||
    FAILED(pattern->GetCaretRange(&active,range.GetAddressOf()))||!range)return c;
 c.active=active!=FALSE;
 if(SUCCEEDED(range->CompareEndpoints(TextPatternRangeEndpoint_Start,range.Get(),TextPatternRangeEndpoint_End,&relation)))
   c.collapsed=relation==0;
 if(check_end){
   ComPtr<IUIAutomationTextRange> whole;
   if(SUCCEEDED(pattern->get_DocumentRange(whole.GetAddressOf()))&&whole&&
     SUCCEEDED(range->CompareEndpoints(TextPatternRangeEndpoint_End,whole.Get(),TextPatternRangeEndpoint_End,&relation)))
       c.end=relation==0;
 }
 return c;
}
bool yes(std::optional<bool> b){return b&&*b;}
bool no(std::optional<bool> b){return b&&!*b;}
bool admitted(IUIAutomation* uia, const Scope& s,IUIAutomationElement* e){
 const auto kind=number(e,UIA_ControlTypePropertyId);
 return kind&&(*kind==UIA_EditControlTypeId||*kind==UIA_DocumentControlTypeId)&&
   no(cyb_lab_uia::boolean(e,UIA_IsPasswordPropertyId))&&no(cyb_lab_uia::boolean(e,UIA_ValueIsReadOnlyPropertyId))&&
   yes(cyb_lab_uia::boolean(e,UIA_HasKeyboardFocusPropertyId))&&yes(cyb_lab_uia::boolean(e,UIA_IsEnabledPropertyId))&&
   yes(cyb_lab_uia::boolean(e,UIA_IsKeyboardFocusablePropertyId))&&s.exact(uia,e);
}
// Only the known local single-line input has a whole-value write experiment.
// The source string is supplied by the inert fixture script; never generalize
// SetValue to external controls, rich text, or values of unknown provenance.
bool exact_fixture_value(IUIAutomationValuePattern* p,std::wstring_view expected){
 BSTR v=nullptr;const HRESULT hr=p->get_CurrentValue(&v);
 const bool same=SUCCEEDED(hr)&&v&&std::wstring_view(v,SysStringLen(v))==expected;
 SysFreeString(v);return same;
}
int inspect(Scope& s,std::wstring_view kind){
 if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 3;
 ComPtr<IUIAutomation> uia;ComPtr<IUIAutomationElement> field;
 if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(uia.GetAddressOf())))||!uia)return 4;
 const auto until=GetTickCount64()+7000;
 while(GetTickCount64()<until){
   if(s.focus()&&SUCCEEDED(uia->GetFocusedElement(field.ReleaseAndGetAddressOf()))&&field&&s.owns(uia.Get(),field.Get())){
     auto k=number(field.Get(),UIA_ControlTypePropertyId);
     if(k&&(*k==UIA_EditControlTypeId||*k==UIA_DocumentControlTypeId)&&
       yes(cyb_lab_uia::boolean(field.Get(),UIA_HasKeyboardFocusPropertyId)))break;
   }
   field.Reset();pump(100);
 }
 if(!field||!s.exact(uia.Get(),field.Get())){std::cout<<"CAP: owned focused provider unavailable; denied\n";return 0;}
 const auto start=GetTickCount64();
 auto pwd=cyb_lab_uia::boolean(field.Get(),UIA_IsPasswordPropertyId),ro=cyb_lab_uia::boolean(field.Get(),UIA_ValueIsReadOnlyPropertyId);
 auto t=cyb_lab_uia::boolean(field.Get(),UIA_IsTextPatternAvailablePropertyId),t2=cyb_lab_uia::boolean(field.Get(),UIA_IsTextPattern2AvailablePropertyId),v=cyb_lab_uia::boolean(field.Get(),UIA_IsValuePatternAvailablePropertyId);
 std::cout<<"CAP: password="<<bit(pwd)<<" read-only="<<bit(ro)<<" text="<<bit(t)<<" text2="<<bit(t2)<<" value="<<bit(v);
 if(kind==L"password"||kind==L"readonly"){
   std::cout<<" protected-purpose-denied; no text/caret/event request\n";return 0;
 }
 if(!admitted(uia.Get(),s,field.Get())){
   std::cout<<" insufficient editable metadata; denied\n";return 0;
 }
 const auto c=caret(field.Get(),kind==L"input");
 std::cout<<" caret-active="<<bit(c.active)<<" collapsed="<<bit(c.collapsed)<<" end="<<bit(c.end)<<" sample-ms="<<(GetTickCount64()-start)<<"\n";
 ComPtr<IUIAutomationValuePattern> value;
 const bool one_line=kind==L"input"&&yes(v)&&yes(c.active)&&yes(c.collapsed)&&yes(c.end)&&
   SUCCEEDED(field->GetCurrentPatternAs(UIA_ValuePatternId,IID_PPV_ARGS(value.GetAddressOf())))&&value&&
   admitted(uia.Get(),s,field.Get())&&exact_fixture_value(value.Get(),L"");
 auto* handler=new EventHandler();
 const bool subscribed=SUCCEEDED(uia->AddAutomationEventHandler(UIA_Text_TextChangedEventId,field.Get(),TreeScope_Element,nullptr,handler));
 std::cout<<"TextChanged subscription="<<(subscribed?"yes":"no")<<" empty-one-line-admitted="<<(one_line?"yes":"no")<<"\n";
 // The fixture updates its own known synthetic text after a timer, no keys,
 // clipboard or application-specific editing backend.
 const auto deadline=GetTickCount64()+16000;
 bool attempted=false,verified=false;
 while(GetTickCount64()<deadline&&s.focus()){
   if(!s.exact(uia.Get(),field.Get()))break;
   if(handler->count.load()){
     if(one_line&&admitted(uia.Get(),s,field.Get())){
       auto old=caret(field.Get(),true);
       if(yes(old.active)&&yes(old.collapsed)&&yes(old.end)&&
          exact_fixture_value(value.Get(),L"recieve ")&&s.exact(uia.Get(),field.Get())){
         attempted=true;
         // Known single-line synthetic input only. No rich document overwrite.
         if(SUCCEEDED(value->SetValue(L"receive "))&&s.exact(uia.Get(),field.Get())){
           auto now=caret(field.Get(),true);
           verified=exact_fixture_value(value.Get(),L"receive ")&&yes(now.active)&&yes(now.collapsed)&&yes(now.end)&&s.exact(uia.Get(),field.Get());
         }
       }
     }
     break;
   }
   pump(120);
 }
 handler->enabled=false;
 if(subscribed)uia->RemoveAutomationEventHandler(UIA_Text_TextChangedEventId,field.Get(),handler);
 std::cout<<"TextChanged callbacks="<<handler->count.load()<<" fixture-write-attempted="<<(attempted?"yes":"no")<<" exact-postcondition="<<(verified?"yes":"no")<<"\n";
 handler->Release();return 0;
}
}
int wmain(int argc,wchar_t**argv){
 if(!cyb_lab_uia::hosted()||argc!=4)return 77;
 const DWORD pid=wcstoul(argv[1],nullptr,10);const std::wstring token=argv[2],kind=argv[3];
 if(!pid||token.rfind(L"CybType-lab-",0)!=0||token.size()>100||
   (kind!=L"input"&&kind!=L"textarea"&&kind!=L"rich"&&kind!=L"password"&&kind!=L"readonly"))return 2;
 Scope s{pid,OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid),nullptr,token};
 if(!s.process)return 2;
 wchar_t image[32768]{};DWORD len=32768;
 if(!QueryFullProcessImageNameW(s.process,0,image,&len)||
    (std::wstring_view(image,len).find(L"\\msedge.exe")==std::wstring_view::npos&&std::wstring_view(image,len).find(L"\\chrome.exe")==std::wstring_view::npos)){
   CloseHandle(s.process);return 2;
 }
 const auto deadline=GetTickCount64()+15000;
 while(!s.root&&s.live()&&GetTickCount64()<deadline){EnumWindows(find_root,reinterpret_cast<LPARAM>(&s));pump(100);}
 if(!s.root){std::cout<<"CAP: no owned browser root; denied\n";CloseHandle(s.process);return 0;}
 if(!s.focus()){SetForegroundWindow(s.root);pump(250);}
 if(!s.focus()){std::cout<<"CAP: owned foreground unavailable; denied\n";CloseHandle(s.process);return 0;}
 std::cout<<"Owned browser fixture root confirmed\n";
 const int rc=inspect(s,kind);
 CloseHandle(s.process);return rc;
}
