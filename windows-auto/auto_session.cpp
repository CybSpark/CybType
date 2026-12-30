#include "auto_session.hpp"
#include "../windows/rules.hpp"
#include <oleauto.h>
#include <array>
#include <new>
#include <string_view>
#include <algorithm>
namespace cybauto {
using Microsoft::WRL::ComPtr;
namespace {
constexpr unsigned MaxLine=512;
bool edit_class(HWND field){
 wchar_t cls[64]{};
 if(!GetClassNameW(field,cls,64)||!IsWindowUnicode(field))return false;
 // Generic native edit capability, not a list of programs. No browser or
 // document-class guessing. Unknown controls are not actively queried.
 return _wcsicmp(cls,L"Edit")==0||_wcsicmp(cls,L"RichEdit50W")==0||_wcsicmp(cls,L"RichEdit20W")==0;
}
bool stock(HKL key){
 const auto raw=reinterpret_cast<UINT_PTR>(key);
 return raw&&LOWORD(raw)==HIWORD(raw)&&(LOWORD(raw)==0x0409||LOWORD(raw)==0x0419);
}
bool boolean(IUIAutomationElement* e,PROPERTYID id,bool expected){
 VARIANT v{};VariantInit(&v);
 const auto hr=e->GetCurrentPropertyValueEx(id,TRUE,&v);
 const bool same=SUCCEEDED(hr)&&v.vt==VT_BOOL&&v.boolVal==(expected?VARIANT_TRUE:VARIANT_FALSE);
 VariantClear(&v);return same;
}
bool number(IUIAutomationElement* e,PROPERTYID id,LONG& result){
 VARIANT v{};VariantInit(&v);const auto hr=e->GetCachedPropertyValueEx(id,TRUE,&v);
 const bool ok=SUCCEEDED(hr)&&v.vt==VT_I4;if(ok)result=v.lVal;VariantClear(&v);return ok;
}
void wipe(std::wstring& s){if(!s.empty())SecureZeroMemory(s.data(),s.size()*sizeof(wchar_t));s.clear();}
bool exact_sentence(std::wstring_view text,unsigned offset){
 return offset==0||(offset>=2&&text[offset-1]==L' '&&(text[offset-2]==L'.'||text[offset-2]==L'!'||text[offset-2]==L'?'));
}
LANGID language(std::wstring_view text){
 while(!text.empty()&&text.back()==L' ')text.remove_suffix(1);
 const auto pos=text.rfind(L' ');if(pos!=std::wstring_view::npos)text.remove_prefix(pos+1);
 if(!cybtype::plain_word(text))return 0;
 return ((text.front()>=L'A'&&text.front()<=L'Z')||(text.front()>=L'a'&&text.front()<=L'z'))?0x0409:0x0419;
}
bool verified_output(std::wstring_view text){
 if(text.empty()||text.size()>80||text.back()!=L' ')return false;
 text.remove_suffix(1);
 const auto sep=text.find(L' ');
 if(sep==std::wstring_view::npos)return cybtype::plain_word(text);
 auto a=text.substr(0,sep);if(!a.empty()&&a.back()==L',')a.remove_suffix(1);
 return cybtype::plain_word(a)&&cybtype::plain_word(text.substr(sep+1));
}
}
class Session::Handler final:public IUIAutomationEventHandler{
 std::atomic<ULONG> refs{1};
public:
 std::atomic<unsigned> events{0};std::atomic<DWORD> newest{0};
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
   if(!out)return E_POINTER;*out=nullptr;
   if(id==IID_IUnknown||id==IID_IUIAutomationEventHandler){*out=static_cast<IUIAutomationEventHandler*>(this);AddRef();return S_OK;}
   return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement*,EVENTID id)override{
   // Metadata signal only. Never read an event payload or sender content.
   if(id==UIA_Text_TextChangedEventId){newest.store(GetTickCount());events.fetch_add(1);}
   return S_OK;
 }
};
Session* Session::instance_=nullptr;
Session::Session(IUIAutomation* a):automation_(a){}
Session::~Session(){clear();}
bool Session::active()const{return on_;}
bool Session::exact()const{
 if(!on_||!process_||!root_||!field_||WaitForSingleObject(process_,0)!=WAIT_TIMEOUT||
    GetForegroundWindow()!=root_||GetAncestor(field_,GA_ROOT)!=root_||!IsWindowVisible(field_)||
    !IsWindowEnabled(field_)||!edit_class(field_)||!stock(GetKeyboardLayout(tid_)))return false;
 DWORD a=0,b=0;
 GUITHREADINFO info{};info.cbSize=sizeof(info);
 const auto style=GetWindowLongPtrW(field_,GWL_STYLE);
 return GetWindowThreadProcessId(root_,&a)==tid_&&GetWindowThreadProcessId(field_,&b)==tid_&&
   a==pid_&&b==pid_&&GetGUIThreadInfo(tid_,&info)&&info.hwndFocus==field_&&!(style&(ES_PASSWORD|ES_READONLY));
}
bool Session::send(UINT m,WPARAM p,LPARAM l,DWORD_PTR& result)const{
 result=0;
 return exact()&&SendMessageTimeoutW(field_,m,p,l,SMTO_BLOCK|SMTO_ABORTIFHUNG,60,&result)!=0&&exact();
}
bool Session::metadata(){
 if(!automation_||!exact())return false;
 ComPtr<IUIAutomationCacheRequest> cache;
 if(FAILED(automation_->CreateCacheRequest(cache.GetAddressOf()))||!cache||
    FAILED(cache->put_TreeScope(TreeScope_Element))||
    FAILED(cache->put_AutomationElementMode(AutomationElementMode_Full)))return false;
 for(auto id:{UIA_ProcessIdPropertyId,UIA_NativeWindowHandlePropertyId,UIA_ControlTypePropertyId})
   if(FAILED(cache->AddProperty(id)))return false;
 ComPtr<IUIAutomationElement> el;
 if(FAILED(automation_->ElementFromHandleBuildCache(field_,cache.Get(),el.GetAddressOf()))||!el||!exact())return false;
 LONG pid=0,handle=0,kind=0;
 if(!number(el.Get(),UIA_ProcessIdPropertyId,pid)||static_cast<DWORD>(pid)!=pid_||
    !number(el.Get(),UIA_NativeWindowHandlePropertyId,handle)||static_cast<std::uint32_t>(handle)!=static_cast<std::uint32_t>(reinterpret_cast<UINT_PTR>(field_))||
    !number(el.Get(),UIA_ControlTypePropertyId,kind)||(kind!=UIA_EditControlTypeId&&kind!=UIA_DocumentControlTypeId)||
    !boolean(el.Get(),UIA_IsPasswordPropertyId,false)||!boolean(el.Get(),UIA_ValueIsReadOnlyPropertyId,false)||
    !boolean(el.Get(),UIA_HasKeyboardFocusPropertyId,true)||!boolean(el.Get(),UIA_IsEnabledPropertyId,true)||!exact())return false;
 element_=el;return true;
}
void CALLBACK Session::value_event(HWINEVENTHOOK hook,DWORD event,HWND field,LONG object,LONG child,DWORD tid,DWORD tick){
 auto* s=instance_;
 if(s&&s->on_&&!s->editing_&&hook==s->event_&&event==EVENT_OBJECT_VALUECHANGE&&
    field==s->field_&&tid==s->tid_&&object==OBJID_CLIENT&&child==CHILDID_SELF){
   s->tick_=tick;s->queued_=true;
 }
}
bool Session::subscribe(){
 if(!exact()||!element_)return false;
 instance_=this;
 event_=SetWinEventHook(EVENT_OBJECT_VALUECHANGE,EVENT_OBJECT_VALUECHANGE,nullptr,value_event,pid_,tid_,WINEVENT_OUTOFCONTEXT);
 if(boolean(element_.Get(),UIA_IsTextPatternAvailablePropertyId,true)&&exact()){
   ComPtr<Handler> h;h.Attach(new(std::nothrow) Handler);
   if(h&&SUCCEEDED(automation_->AddAutomationEventHandler(UIA_Text_TextChangedEventId,element_.Get(),TreeScope_Element,nullptr,h.Get())))handler_=h;
 }
 return exact()&&(event_||handler_);
}
void Session::clear(){
 on_=false;queued_=editing_=false;
 if(instance_==this)instance_=nullptr;
 if(event_){UnhookWinEvent(event_);event_=nullptr;}
 if(automation_&&handler_&&element_)automation_->RemoveAutomationEventHandler(UIA_Text_TextChangedEventId,element_.Get(),handler_.Get());
 handler_.Reset();element_.Reset();
 if(process_){CloseHandle(process_);process_=nullptr;}
 root_=field_=nullptr;pid_=tid_=0;wipe(last_.text);last_={};
}
void Session::pause(const wchar_t* why){clear();status_=why;}
bool Session::enable_current(){
 if(on_)return false;
 clear();
 root_=GetForegroundWindow();tid_=root_?GetWindowThreadProcessId(root_,&pid_):0;
 GUITHREADINFO info{};info.cbSize=sizeof(info);
 if(!tid_||!pid_||pid_==GetCurrentProcessId()||!GetGUIThreadInfo(tid_,&info)||!info.hwndFocus){
   pause(L"Выбери пустое обычное поле в редакторе и нажми Ctrl+Alt+F9.");return false;}
 field_=info.hwndFocus;
 // No process access beyond a lifetime handle. No process memory or DLLs.
 process_=OpenProcess(SYNCHRONIZE,FALSE,pid_);
 on_=process_!=nullptr;
 if(!exact()||!metadata()){pause(L"Это поле не подтверждено как обычное редактируемое поле. Ничего не прочитано.");return false;}
 // Explicit user consent to this exact empty field only. Do not read old
 // documents or contents before the hotkey; no automatic app switching.
 DWORD_PTR n=0;Line initial;
 if(!send(WM_GETTEXTLENGTH,0,0,n)||n!=0||!snapshot(initial)||initial.start||initial.end||!initial.text.empty()){
   pause(L"Для предварительной версии включай режим в пустом обычном поле.");return false;}
 last_=std::move(initial);repairs_=switches_=0;
 if(!subscribe()){pause(L"Редактор не предоставляет подтверждённое событие изменения текста.");return false;}
 status_=L"Автоисправление включено в этом поле. Смена фокуса ставит его на паузу.";return true;
}
bool Session::read_line(unsigned line,Line& out)const{
 DWORD_PTR base=0,n=0,got=0;
 if(!send(EM_LINEINDEX,line,0,base)||base==static_cast<DWORD_PTR>(-1)||base>65535||
    !send(EM_LINELENGTH,base,0,n)||n>MaxLine)return false;
 wchar_t buffer[MaxLine+1]{};buffer[0]=static_cast<wchar_t>(MaxLine);
 const bool ok=send(EM_GETLINE,line,reinterpret_cast<LPARAM>(buffer),got)&&got==n&&got<=MaxLine;
 if(ok){out.number=line;out.base=static_cast<unsigned>(base);out.text.assign(buffer,static_cast<std::size_t>(n));}
 SecureZeroMemory(buffer,sizeof(buffer));return ok;
}
bool Session::snapshot(Line& l)const{
 DWORD_PTR sel=0,line=0,again=0;
 if(!send(EM_GETSEL,0,0,sel)||sel==static_cast<DWORD_PTR>(-1))return false;
 const auto a=LOWORD(sel),b=HIWORD(sel);
 if(!send(EM_LINEFROMCHAR,b,0,line)||line==static_cast<DWORD_PTR>(-1)||line>65535||
    !read_line(static_cast<unsigned>(line),l)||!send(EM_GETSEL,0,0,again)||again!=sel)return false;
 l.start=a;l.end=b;return b>=l.base&&b<=l.base+l.text.size();
}
bool Session::transition(const Line& a)const{
 if(a.start!=a.end||a.end!=a.base+a.text.size())return false;
 // Only suffix insertion/deletion of the current line, or an explicit new
 // line after the prior end. Arbitrary navigation or earlier edits pause.
 if(a.number==last_.number&&a.base==last_.base){
   const auto shorter=std::min(a.text.size(),last_.text.size());
   return a.text.compare(0,shorter,last_.text,0,shorter)==0;
 }
 return a.number==last_.number+1&&(a.base==last_.end+1||a.base==last_.end+2);
}
bool Session::switch_stock(LANGID lang){
 if(!lang||!exact())return false;
 if(LOWORD(reinterpret_cast<UINT_PTR>(GetKeyboardLayout(tid_)))==lang)return true;
 std::array<HKL,64> keys{};const int n=GetKeyboardLayoutList(static_cast<int>(keys.size()),keys.data());
 if(n<=0||n>=static_cast<int>(keys.size()))return false;
 HKL target=nullptr;
 for(int k=0;k<n;++k){const auto h=reinterpret_cast<UINT_PTR>(keys[k]);if(LOWORD(h)==lang&&HIWORD(h)==lang){target=keys[k];break;}}
 if(!target||!exact())return false;
 // Official standard input-language request, to the verified focused
 // control only, no loading, reordering or creating keyboard profiles.
 if(!PostMessageW(field_,WM_INPUTLANGCHANGEREQUEST,0,reinterpret_cast<LPARAM>(target)))return false;
 const auto due=GetTickCount64()+150;
 while(GetTickCount64()<due){
   if(!exact())return false;
   if(GetKeyboardLayout(tid_)==target){++switches_;return true;}
   Sleep(3);
 }
 return false;
}
void Session::process_event(){
 queued_=false;if(!exact()){pause(L"Фокус изменился. Автоисправление приостановлено.");return;}
 if(GetTickCount()-tick_>250)return;
 Line a;
 if(!snapshot(a)||!transition(a)){pause(L"Контекст или позиция изменились. Автоисправление приостановлено.");return;}
 if(a.number==last_.number&&a.base==last_.base&&a.text==last_.text&&a.end==last_.end)return;
 wipe(last_.text);last_=a;
 if(a.text.empty()||a.text.back()!=L' ')return;
 auto start=a.text.size()-1;
 while(start&&a.text[start-1]!=L' ')--start;
 const auto one=std::wstring_view(a.text).substr(start);
 if(one.size()<2||one.size()>80||!cybtype::plain_word(one.substr(0,one.size()-1)))return;
 if(cybtype::technical_prefix(one.substr(0,one.size()-1)))return;
 auto corrected=exact_sentence(a.text,static_cast<unsigned>(start))?
   cybtype::correct_initial_boundary(one,cybtype::Mode::Smart):cybtype::correct_noninitial_boundary(one,cybtype::Mode::Smart);
 if(start>=2&&a.text[start-1]==L' '&&a.text[start-2]!=L' '){
   auto previous=start-1;while(previous&&a.text[previous-1]!=L' ')--previous;
   const auto left=std::wstring_view(a.text).substr(previous,start-previous-1);
   const auto pair=std::wstring_view(a.text).substr(previous);
   if(pair.size()<=80&&cybtype::plain_word(left)&&!cybtype::technical_prefix(left)){
     auto both=exact_sentence(a.text,static_cast<unsigned>(previous))?
       cybtype::correct_initial_boundary(pair,cybtype::Mode::Smart):
       cybtype::correct_noninitial_boundary(pair,cybtype::Mode::Smart);
     if(both.text!=pair&&verified_output(both.text)){corrected=std::move(both);start=previous;}
   }
 }
 const auto raw=std::wstring_view(a.text).substr(start);
 if(corrected.text==raw||!verified_output(corrected.text))return;
 Line again;
 if(!snapshot(again)||again.number!=a.number||again.base!=a.base||again.start!=a.start||again.end!=a.end||again.text!=a.text)return;
 const auto lo=a.base+static_cast<unsigned>(start),hi=a.end;
 DWORD_PTR ignored=0,sel=0;
 editing_=true;
 const bool selected=send(EM_SETSEL,lo,hi,ignored)&&send(EM_GETSEL,0,0,sel)&&LOWORD(sel)==lo&&HIWORD(sel)==hi;
 Line marked;
 const bool proof=selected&&snapshot(marked)&&marked.number==a.number&&marked.base==a.base&&marked.text==a.text&&
     marked.start==lo&&marked.end==hi&&exact();
 const bool replaced=proof&&send(EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(corrected.text.c_str()),ignored);
 editing_=false;
 if(!replaced){if(proof&&exact())send(EM_SETSEL,hi,hi,ignored);pause(L"Редактор не подтвердил точную правку.");return;}
 const std::wstring expected=a.text.substr(0,start)+corrected.text;
 const auto end=lo+static_cast<unsigned>(corrected.text.size());
 Line checked;
 if(!snapshot(checked)||checked.number!=a.number||checked.base!=a.base||checked.text!=expected||checked.start!=end||checked.end!=end){
   pause(L"Редактор не подтвердил результат. Дальнейшие правки остановлены.");return;}
 wipe(last_.text);last_=std::move(checked);++repairs_;
 if(corrected.layout_changed){
   const auto lang=language(corrected.text);
   if(lang&&!switch_stock(lang)){pause(L"Текст исправлен, но редактор не подтвердил смену штатной раскладки.");return;}
 }
}
void Session::poll(){
 if(!on_)return;
 if(!exact()){pause(L"Фокус изменился. Автоисправление приостановлено.");return;}
 if(handler_&&handler_->events.exchange(0)){tick_=handler_->newest.load();queued_=true;}
 if(queued_)process_event();
}
}
