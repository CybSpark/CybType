#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <richedit.h>
#include <initguid.h>
#include <msctf.h>
#include <inputscope.h>
#include <oleauto.h>
#include <wrl/client.h>
#include <atomic>
#include <climits>
#include <cstring>
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <new>
#include <string>
#include <utility>
#include "rules.hpp"
#include "layout_transition.hpp"
#include "shift_taps.hpp"
#include "tsf_ids.hpp"
#include "settings.hpp"
#include "journal.hpp"
#include "diagnostics.hpp"
#include "word_diagnostics.hpp"
#include "chat_target.hpp"
#include "word_scope.hpp"
#include "word_idle_task.hpp"
#include "word_native_edit.hpp"
#include "word_caret_chain.hpp"
#include "word_caret_events.hpp"
#include "personal_config.hpp"
#include "suggestion_popup.hpp"

using Microsoft::WRL::ComPtr;
namespace {
HMODULE module=nullptr;
std::atomic<long> objects{0}, locks{0};
constexpr size_t MaxOwned=80;
bool word_process(){
 wchar_t path[MAX_PATH]{},root[MAX_PATH]{};
 const DWORD len=GetModuleFileNameW(nullptr,path,MAX_PATH);
 if(!len||len>=MAX_PATH)return false;
 const wchar_t* name=wcsrchr(path,L'\\');name=name?name+1:path;
 if(_wcsicmp(name,L"winword.exe")!=0)return false;
 const DWORD base=GetEnvironmentVariableW(L"ProgramFiles",root,MAX_PATH);
 if(!base||base>=MAX_PATH)return false;
 const std::wstring office=std::wstring(root)+L"\\Microsoft Office\\";
 return _wcsicmp(path,(office+L"root\\Office16\\WINWORD.EXE").c_str())==0||
        _wcsicmp(path,(office+L"Office16\\WINWORD.EXE").c_str())==0;
}
std::wstring process_basename(){
 wchar_t path[MAX_PATH]{};
 const DWORD len=GetModuleFileNameW(nullptr,path,MAX_PATH);
 if(!len||len>=MAX_PATH)return {};
 const wchar_t* name=wcsrchr(path,L'\\');name=name?name+1:path;return name;
}
// Stage telemetry is restricted to Word or the exact observed ChatGPT package
// and explicitly opened target-specific diagnostic session. It grants no editing permission.
void word_stage(cybtype::WordStage stage) noexcept {
 try {
   static const bool word_name=_wcsicmp(process_basename().c_str(),L"winword.exe")==0;
   if(word_name)cybtype::record_word_stage(stage);
   else {
     static const bool chat_target=cybtype::current_chat_diagnostic_target();
     if(chat_target)cybtype::record_chat_stage(stage);
   }
 }catch(...){/* Diagnostics must never interfere with text service behavior. */}
}
using cybtype::WordStage;
// A basename alone never confers trusted-editor status.
std::wstring full_module_path(HMODULE handle){
 wchar_t path[MAX_PATH]{};DWORD len=GetModuleFileNameW(handle,path,MAX_PATH);
 return len&&len<MAX_PATH?std::wstring(path,len):std::wstring{};
}
bool known_process(const std::wstring& name){
 auto path=full_module_path(nullptr);if(path.empty())return false;
 if(_wcsicmp(name.c_str(),L"winword.exe")==0)return word_process();
 if(_wcsicmp(name.c_str(),L"notepad.exe")==0){
   wchar_t sys[MAX_PATH]{};DWORD n=GetSystemDirectoryW(sys,MAX_PATH);
   return n&&n<MAX_PATH&&_wcsicmp(path.c_str(),(std::wstring(sys)+L"\\notepad.exe").c_str())==0;
 }
 if(_wcsicmp(name.c_str(),L"CybTypeTsfProbe.exe")==0){
   auto dll=full_module_path(module);auto split=dll.find_last_of(L'\\');
   return split!=std::wstring::npos&&_wcsicmp(path.c_str(),(dll.substr(0,split)+L"\\CybTypeTsfProbe.exe").c_str())==0;
 }
 return false;
}
bool blocked_process(const std::wstring& name){
 // Never process input in standard security, credential or terminal shells.
 // This list is defensive; the explicit scope checks remain mandatory.
 constexpr const wchar_t* names[]={L"logonui.exe",L"winlogon.exe",L"lockapp.exe",L"consent.exe",
 L"credentialuibroker.exe",L"lsass.exe",L"credwiz.exe",L"cmd.exe",L"powershell.exe",L"pwsh.exe",
 L"windowsterminal.exe",L"openconsole.exe",L"conhost.exe",L"mstsc.exe",L"msrdc.exe",
 L"keepass.exe",L"keepassxc.exe",L"1password.exe",L"bitwarden.exe",L"regedit.exe",
 L"taskmgr.exe",L"cybtypecontrol.exe"};
 for(auto* item:names)if(_wcsicmp(name.data(),item)==0)return true;return false;
}
// Attachment belongs to the OS-selected text service, not to the helper's
// live consent or an application list. A dormant sink never claims keys.
bool attachment_eligible(){
 const auto name=process_basename();
 if(name.empty()||blocked_process(name))return false;
 // Never attach a spoofed Office executable under the native-proof path.
 return _wcsicmp(name.c_str(),L"winword.exe")!=0||word_process();
}
bool allowed_process(){
 if(!attachment_eligible())return false;
 const auto name=process_basename();
 if(_wcsicmp(name.c_str(),L"winword.exe")==0)return cybtype::word_preview()&&word_process();
 return known_process(name)||cybtype::universal_mode();
}
bool matching_surface(ITfContext* context){
 if(!context)return false;
 HWND focus=GetFocus(),root=GetForegroundWindow();DWORD pid=0,docpid=0;
 if(!focus||!root||GetAncestor(focus,GA_ROOT)!=root||
    GetWindowThreadProcessId(focus,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId()||
    !IsWindowVisible(focus)||!IsWindowEnabled(focus))return false;
 ComPtr<ITfContextView> view;HWND document=nullptr;
 if(FAILED(context->GetActiveView(view.GetAddressOf()))||!view||FAILED(view->GetWnd(&document))||!document||
    GetWindowThreadProcessId(document,&docpid)!=GetCurrentThreadId()||docpid!=pid)return false;
 if(document==focus||IsChild(focus,document))return true;
 // A standard EDIT/RichEdit text store may expose the enclosing window.
 // Only accept that if the actual focused child is a recognized editor.
 wchar_t cls[64]{};
 const bool standard=GetClassNameW(focus,cls,64)&&(_wcsicmp(cls,L"Edit")==0||_wcsnicmp(cls,L"RichEdit",8)==0);
 return standard&&IsChild(document,focus)&&GetAncestor(document,GA_ROOT)==root;
}
// Precise desktop Word candidate surface only. Missing InputScope alone
// never grants access; only an independently verified, current document
// insertion point may supply alternate positive evidence.
bool verified_word_surface(ITfContext* context){
 if(!context||!cybtype::word_preview()||!word_process())return false;
 HWND focus=GetFocus(),root=GetForegroundWindow();wchar_t fc[64]{},rc[64]{};
 DWORD pid=0,rootPid=0;
 if(!focus||!root||GetAncestor(focus,GA_ROOT)!=root||
    GetWindowThreadProcessId(focus,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId()||
    !GetWindowThreadProcessId(root,&rootPid)||rootPid!=pid||
    !GetClassNameW(focus,fc,64)||_wcsicmp(fc,L"_WwG")!=0||
    !GetClassNameW(root,rc,64)||_wcsicmp(rc,L"OpusApp")!=0||
    !IsWindowUnicode(focus)||!IsWindowVisible(focus)||!IsWindowEnabled(focus))return false;
 ComPtr<ITfContextView> view;HWND document=nullptr;
 return SUCCEEDED(context->GetActiveView(view.GetAddressOf()))&&view&&SUCCEEDED(view->GetWnd(&document))&&document==focus;
}
bool protected_window(){
 // No content access. An explicitly password-styled standard edit is denied.
 // Unknown/nonforeground process and absent focus are denied, too.
 HWND foreground=GetForegroundWindow();DWORD pid=0;
 if(!foreground||!GetWindowThreadProcessId(foreground,&pid)||pid!=GetCurrentProcessId())return true;
 HWND focus=GetFocus();DWORD focusPid=0;
 if(!focus||GetWindowThreadProcessId(focus,&focusPid)!=GetCurrentThreadId()||focusPid!=pid||!IsWindowVisible(focus)||!IsWindowEnabled(focus))return true;
 wchar_t name[128]{};
 if(!GetClassNameW(focus,name,128))return true;
 if(_wcsicmp(name,L"Edit")==0||_wcsnicmp(name,L"RichEdit",8)==0){
   if(GetWindowLongPtrW(focus,GWL_STYLE)&(ES_PASSWORD|ES_READONLY))return true;
   DWORD_PTR mask=0;
   if(!SendMessageTimeoutW(focus,EM_GETPASSWORDCHAR,0,0,SMTO_ABORTIFHUNG,50,&mask)||mask!=0)return true;
 }
 return false;
}
bool compartment_set(ITfContext* context,REFGUID id){
 ComPtr<ITfCompartmentMgr> cm;ComPtr<ITfCompartment> c;
 if(FAILED(context->QueryInterface(IID_PPV_ARGS(cm.GetAddressOf())))||
    FAILED(cm->GetCompartment(id,c.GetAddressOf())))return true;
 VARIANT v;VariantInit(&v);HRESULT hr=c->GetValue(&v);
 bool set=FAILED(hr)||(v.vt!=VT_EMPTY&&!(v.vt==VT_I4&&v.lVal==0));
 VariantClear(&v);return set;
}
// Narrow, positively identified legacy Notepad document. Microsoft's classic
// multiline Edit control does not support password mode. This is not a
// generic fallback for missing InputScope: every identity, focus and control
// check must match the built-in editor and the specific TSF document view.
struct PlainEditorCount { HWND focus; unsigned count; bool found; };
BOOL CALLBACK count_plain_edit(HWND w,LPARAM p){
 auto& state=*reinterpret_cast<PlainEditorCount*>(p);
 wchar_t cls[64]{};
 if(!IsWindowVisible(w)||!IsWindowEnabled(w)||!GetClassNameW(w,cls,64)||_wcsicmp(cls,L"Edit")!=0)return TRUE;
 const LONG_PTR style=GetWindowLongPtrW(w,GWL_STYLE);
 if((style&ES_MULTILINE)&&!(style&(ES_PASSWORD|ES_READONLY))){
   ++state.count;if(w==state.focus)state.found=true;
 }
 return TRUE;
}
bool verified_classic_notepad(ITfContext* context){
 wchar_t module_path[MAX_PATH]{},system[MAX_PATH]{};
 const DWORD a=GetModuleFileNameW(nullptr,module_path,MAX_PATH),b=GetSystemDirectoryW(system,MAX_PATH);
 if(!a||a>=MAX_PATH||!b||b>=MAX_PATH){tick(ClassicPath);return false;}
 const std::wstring expected=std::wstring(system)+L"\\notepad.exe";
 if(_wcsicmp(module_path,expected.c_str())!=0){tick(ClassicPath);return false;}
 HWND focus=GetFocus(),root=GetForegroundWindow();wchar_t rootClass[64]{},focusClass[64]{};
 if(!focus||!root||GetAncestor(focus,GA_ROOT)!=root||
    !GetClassNameW(root,rootClass,64)||_wcsicmp(rootClass,L"Notepad")!=0||
    !GetClassNameW(focus,focusClass,64)||_wcsicmp(focusClass,L"Edit")!=0){tick(ClassicRoot);return false;}
 DWORD pid=0;if(!GetWindowThreadProcessId(focus,&pid)||pid!=GetCurrentProcessId()){tick(ClassicRoot);return false;}
 const LONG_PTR style=GetWindowLongPtrW(focus,GWL_STYLE);
 if(!(style&ES_MULTILINE)||(style&(ES_PASSWORD|ES_READONLY))||!IsWindowEnabled(focus)||!IsWindowVisible(focus)){tick(ClassicStyle);return false;}
 DWORD_PTR mask=0;if(!SendMessageTimeoutW(focus,EM_GETPASSWORDCHAR,0,0,SMTO_ABORTIFHUNG,50,&mask)||mask!=0){tick(ClassicMask);return false;}
 PlainEditorCount count{focus,0,false};EnumChildWindows(root,count_plain_edit,reinterpret_cast<LPARAM>(&count));
 if(count.count!=1||!count.found){tick(ClassicCount);return false;}
 ComPtr<ITfContextView> view;HWND document=nullptr;
 if(FAILED(context->GetActiveView(view.GetAddressOf()))||!view||FAILED(view->GetWnd(&document))){tick(ClassicView);return false;}
 if(document==focus||document==root){tick(ClassicOk);return true;}tick(ClassicView);return false;
}
bool scope_allowed(ITfContext* context,TfEditCookie ec,ITfRange* caret,cybtype::AppExclusionCache& exclusions,
                   const cybtype::WordProof* proof=nullptr,bool* needs_word_proof=nullptr){
 if(needs_word_proof)*needs_word_proof=false;
 if(!context||!caret||cybtype::word_metadata_busy)return false;
 if(!cybtype::enabled()){tick(NoPermission);word_stage(WordStage::PermissionDenied);return false;}
 if(!allowed_process()||!exclusions.permits(process_basename())){tick(NoProcess);word_stage(WordStage::ProcessDenied);return false;}
 const auto basename=process_basename();
 const bool classic=known_process(basename)&&_wcsicmp(basename.c_str(),L"notepad.exe")==0&&verified_classic_notepad(context);
 if(word_process()){if(!verified_word_surface(context)){tick(NoFocus);word_stage(WordStage::SurfaceDenied);return false;}}
 else if(!classic&&!matching_surface(context)){tick(NoFocus);word_stage(WordStage::SurfaceDenied);return false;}
 if(protected_window()){tick(NoFocus);word_stage(WordStage::Protected);return false;}
 if(compartment_set(context,GUID_COMPARTMENT_KEYBOARD_DISABLED)||compartment_set(context,GUID_COMPARTMENT_EMPTYCONTEXT)){tick(Disabled);word_stage(WordStage::Disabled);return false;}
 TF_STATUS stat{};if(FAILED(context->GetStatus(&stat))||(stat.dwDynamicFlags&TF_SD_READONLY)){tick(ReadOnly);word_stage(WordStage::ReadOnly);return false;}
 // Word requires native ordinary-document evidence even with IS_TEXT.
 // Missing InputScope alone never grants access; the native object model
 // may supply positive evidence from this very callback and focus/context.
 // Explicit private, other, malformed, or unrecognized scopes never fall back.
 const auto word_document_scope=[&](bool missing){
   if(word_process()){
     if(proof&&proof->matches(GetFocus(),GetForegroundWindow(),context)){
       tick(ScopeOk);word_stage(WordStage::WordMetadataAllowed);return true;
     }
     if(needs_word_proof)*needs_word_proof=true;
   }
   tick(NoScope);if(missing)word_stage(WordStage::ScopeMissing);return false;
 };
 ComPtr<ITfReadOnlyProperty> property;
 HRESULT propertyHr=context->GetAppProperty(GUID_PROP_INPUTSCOPE,property.GetAddressOf());
 if(propertyHr==S_FALSE||propertyHr==E_NOTIMPL||propertyHr==E_FAIL||(propertyHr==S_OK&&!property)){tick(NoPropertyApi);
   if(classic){tick(ScopeOk);return true;}
   if(word_process()&&property){tick(PropertyOther);word_stage(WordStage::ScopeOther);return false;}
   return word_document_scope(true);
 }
 if(propertyHr!=S_OK||!property){tick(PropertyOther);tick(NoScope);word_stage(WordStage::ScopeMissing);return false;}
 VARIANT value;VariantInit(&value);
 HRESULT hr=property->GetValue(ec,caret,&value);
 if((hr==S_OK||hr==S_FALSE||hr==E_FAIL)&&(value.vt==VT_EMPTY||value.vt==VT_NULL)){tick(PropertyEmpty);
   VariantClear(&value);
   if(classic){tick(ScopeOk);return true;}
   return word_document_scope(true);
 }
 ComPtr<ITfInputScope> scope;
 if(SUCCEEDED(hr)&&value.vt==VT_UNKNOWN&&value.punkVal)value.punkVal->QueryInterface(IID_PPV_ARGS(scope.GetAddressOf()));
 VariantClear(&value);
 if(!scope){tick(PropertyOther);tick(NoScope);word_stage(WordStage::ScopeMissing);return false;}
 InputScope* scopes=nullptr;UINT count=0;
 hr=scope->GetInputScopes(&scopes,&count);
 const bool ok=SUCCEEDED(hr)&&scopes&&count==1&&(scopes[0]==IS_TEXT||(classic&&scopes[0]==IS_DEFAULT));
 if(scopes)CoTaskMemFree(scopes);
 if(ok&&word_process())return word_document_scope(false);
 if(ok){tick(ScopeOk);word_stage(WordStage::ScopeAllowed);}else{tick(BadScope);word_stage(WordStage::ScopeOther);}return ok;
}
HRESULT get_caret(ITfContext* ctx,TfEditCookie ec,ComPtr<ITfRange>& caret){
 TF_SELECTION s{};ULONG n=0;HRESULT hr=ctx->GetSelection(ec,TF_DEFAULT_SELECTION,1,&s,&n);
 if(FAILED(hr)||n!=1||!s.range){if(s.range)s.range->Release();word_stage(WordStage::CaretDenied);return E_FAIL;}
 caret.Attach(s.range);BOOL empty=FALSE;
 if(FAILED(caret->IsEmpty(ec,&empty))||!empty){word_stage(WordStage::CaretDenied);return S_FALSE;}
 return S_OK;
}
// Position-only proof. A transitory TSF store may expose only the current
// fragment, so never infer sentence start there. No GetText on old content.
bool positively_empty_store(ITfContext* ctx,TfEditCookie ec,ITfRange* caret){
 TF_STATUS state{};
 if(!ctx||!caret||FAILED(ctx->GetStatus(&state)))return false;
 // Exact standard RichEdit focus has a reliable text-length API even when
 // the TSF view is transitory. The caller has already checked ordinary scope.
 HWND focus=GetFocus();wchar_t klass[64]{};
 if(focus&&GetClassNameW(focus,klass,64)&&(_wcsicmp(klass,L"RichEdit50W")==0||_wcsicmp(klass,L"RichEdit20W")==0)){
   DWORD_PTR length=1;
   return SendMessageTimeoutW(focus,WM_GETTEXTLENGTH,0,0,SMTO_ABORTIFHUNG,50,&length)&&length==0&&GetFocus()==focus;
 }
 if(state.dwStaticFlags&TF_SS_TRANSITORY)return false;
 ComPtr<ITfRange> begin,end;
 if(ctx->GetStart(ec,begin.GetAddressOf())!=S_OK||!begin||
    ctx->GetEnd(ec,end.GetAddressOf())!=S_OK||!end)return false;
 LONG a=1,b=1;
 return caret->CompareStart(ec,begin.Get(),TF_ANCHOR_START,&a)==S_OK&&a==0&&
        caret->CompareStart(ec,end.Get(),TF_ANCHOR_END,&b)==S_OK&&b==0;
}
HRESULT move_to_end(ITfContext* ctx,TfEditCookie ec,ITfRange* range){
 ComPtr<ITfRange> end;HRESULT hr=range->Clone(end.GetAddressOf());if(FAILED(hr))return hr;
 hr=end->Collapse(ec,TF_ANCHOR_END);if(FAILED(hr))return hr;
 TF_SELECTION s{};s.range=end.Get();s.style.ase=TF_AE_NONE;s.style.fInterimChar=FALSE;
 return ctx->SetSelection(ec,1,&s);
}
bool mod(int key){return(GetKeyState(key)&0x8000)!=0;}
bool shift_key(WPARAM key){return key==VK_SHIFT||key==VK_LSHIFT||key==VK_RSHIFT;}
unsigned shift_scan(LPARAM data){auto scan=static_cast<unsigned>((data>>16)&0xff);return scan==0x2a||scan==0x36?scan:0;}
bool shift_modified(unsigned scan){return mod(VK_CONTROL)||mod(VK_MENU)||mod(VK_LWIN)||mod(VK_RWIN)||
 (scan==0x2a?mod(VK_RSHIFT):mod(VK_LSHIFT));}
bool undo_key(WPARAM key){
 return (key==VK_F8&&!mod(VK_CONTROL)&&!mod(VK_MENU)&&!mod(VK_SHIFT)&&!mod(VK_LWIN)&&!mod(VK_RWIN))||
 (key=='Z'&&mod(VK_CONTROL)&&mod(VK_MENU)&&!mod(VK_SHIFT)&&!mod(VK_LWIN)&&!mod(VK_RWIN));
}
bool eligible_key(WPARAM key){
 if(undo_key(key))return true;
 if(mod(VK_CONTROL)||mod(VK_MENU)||mod(VK_LWIN)||mod(VK_RWIN)||(key==VK_TAB&&mod(VK_SHIFT)))return false;
 return (key>='A'&&key<='Z')||((key>='0'&&key<='9')&&mod(VK_SHIFT))||key==VK_SPACE||key==VK_BACK||key==VK_RETURN||key==VK_TAB||key==VK_OEM_1||key==VK_OEM_2||key==VK_OEM_3||
        key==VK_OEM_4||key==VK_OEM_5||key==VK_OEM_6||key==VK_OEM_7||key==VK_OEM_COMMA||key==VK_OEM_PERIOD||key==VK_OEM_MINUS||key==VK_OEM_PLUS;
}
wchar_t translated_character(WPARAM key,LPARAM data){
 if(key==VK_SPACE)return L' ';
 BYTE ks[256]{};if(!GetKeyboardState(ks))return 0;
 WCHAR chars[8]{};int n=ToUnicodeEx(static_cast<UINT>(key),static_cast<UINT>((data>>16)&0xff),ks,chars,8,4,GetKeyboardLayout(0));
 return n==1?chars[0]:0;
}
wchar_t key_letter(WPARAM key,LPARAM data){
 const wchar_t c=translated_character(key,data);
 return c==L' '||cybtype::plain_word(std::wstring(1,c))?c:0;
}
bool terminal_punctuation(wchar_t c){return c==L'.'||c==L'!'||c==L'?';}
// Exactly one physical ASCII punctuation character, never a layout
// conversion, clipboard operation or lookup of surrounding document text.
bool literal_punctuation(wchar_t c){
 return c!=0&&std::wstring_view(L".!?,;:/@-_'\"\\[]{}()+*=&#$%<>|~`").find(c)!=std::wstring_view::npos;
}
bool prose_separator(wchar_t c){return terminal_punctuation(c)||c==L','||c==L';'||c==L':';}


// Only a known layout repair of the final word may request a language
// transition. An unchanged ordinary prefix (at most one word) is allowed.
// Do not infer a transition from a shortcut, punctuation or a mixed word.
LANGID language_id(cybtype::Alphabet a){
 return a==cybtype::Alphabet::English?LangEn:a==cybtype::Alphabet::Russian?LangRu:0;
}
// A committed undo may survive a synchronous TSF profile change only
// via the precise service-created range in the exact same context.
// No global text buffer, persisted history, or neighboring document access.
struct CommittedUndo {
 ComPtr<ITfContext> ctx;
 ComPtr<ITfRange> range;
 std::wstring before,after;
 HWND focus=nullptr;
 LANGID source=0,target=0;
 ULONGLONG deadline=0;
 LONG native_start=-1,native_end=-1;
 bool ready()const{return ctx&&range&&focus&&source&&target&&!before.empty()&&!after.empty()&&GetTickCount64()<=deadline;}
 void reset(){ctx.Reset();range.Reset();before.clear();after.clear();focus=nullptr;source=target=0;deadline=0;native_start=native_end=-1;}
};
// A sentence boundary is proved only inside a verified service-owned
// composition. No native document read or host delimiter inference.
struct SentenceAnchor {
 enum class Phase {None,Punctuation,Space};
 Phase phase=Phase::None;
 bool capital=false;
 HWND focus=nullptr;
 ULONGLONG until=0;
 bool armed()const{return phase!=Phase::None;}
 bool live()const{return armed()&&focus==GetFocus()&&GetTickCount64()<=until;}
 void reset(){phase=Phase::None;capital=false;focus=nullptr;until=0;}
};
struct ProfileTransfer {
 CommittedUndo value;
 bool adopted=false;
};
// Valid exclusively during this UI thread's synchronous profile change.
thread_local ProfileTransfer* transfer=nullptr;
bool rich_edit_focus(){
 wchar_t klass[64]{};auto focus=GetFocus();
 return focus&&GetClassNameW(focus,klass,64)&&(_wcsicmp(klass,L"RichEdit50W")==0||_wcsicmp(klass,L"RichEdit20W")==0);
}
bool native_editor_focus(ITfContext*){return rich_edit_focus();}
// Call only in conjunction with a successful fresh scope_allowed check.
// Generic stores can use their exact owned TSF range, never Win32 text reads.
// Keep classic Notepad and Word commit-only until separately accepted.
bool instant_surface(ITfContext* context){
 const auto name=process_basename();
 if(name.empty()||_wcsicmp(name.c_str(),L"notepad.exe")==0||_wcsicmp(name.c_str(),L"winword.exe")==0)return false;
 return matching_surface(context)&&(rich_edit_focus()||cybtype::universal_mode());
}
// All native committed-range access is limited to the explicit Unicode RichEdit
// store. Classic Notepad's transitory context uses only pre-commit composition.
bool native_window(const CommittedUndo& u){
 if(!u.ready()||u.focus!=GetFocus()||protected_window()||!native_editor_focus(u.ctx.Get())||
    !cybtype::enabled()||!cybtype::instant_layout()||!IsWindowUnicode(u.focus))return false;
 DWORD pid=0;const DWORD tid=GetWindowThreadProcessId(u.focus,&pid);
 return tid==GetCurrentThreadId()&&pid==GetCurrentProcessId()&&!(GetWindowLongPtrW(u.focus,GWL_STYLE)&(ES_PASSWORD|ES_READONLY));
}
bool native_selection(HWND focus,CHARRANGE& selection){
 selection={-1,-1};if(!rich_edit_focus()||focus!=GetFocus())return false;
 SendMessageW(focus,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&selection));
 return selection.cpMin>=0&&selection.cpMax>=selection.cpMin;
}
void native_set_selection(HWND focus,const CHARRANGE& selection){
 if(rich_edit_focus()&&focus==GetFocus())SendMessageW(focus,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&selection));
}
bool native_matches(HWND focus,LONG start,LONG end,std::wstring_view expected){
 if(!rich_edit_focus()||focus!=GetFocus()||start<0||end<start||end-start!=static_cast<LONG>(expected.size())||expected.empty()||expected.size()>MaxOwned)return false;
 wchar_t buffer[MaxOwned+1]{};TEXTRANGEW text{{start,end},buffer};
 LRESULT got=SendMessageW(focus,EM_GETTEXTRANGE,0,reinterpret_cast<LPARAM>(&text));
 bool equal=got==static_cast<LRESULT>(expected.size())&&std::wstring_view(buffer,static_cast<size_t>(got))==expected;
 SecureZeroMemory(buffer,sizeof(buffer));return equal;
}
bool anchor_native(CommittedUndo& undo){
 tick(NativeAnchorAttempt);
 if(!native_window(undo)||undo.after.size()>MaxOwned)return false;
 CHARRANGE selection{};
 if(!native_selection(undo.focus,selection)||selection.cpMin!=selection.cpMax||
    selection.cpMax<static_cast<LONG>(undo.after.size()))return false;
 const LONG begin=selection.cpMax-static_cast<LONG>(undo.after.size());
 if(!native_matches(undo.focus,begin,selection.cpMax,undo.after))return false;
 undo.native_start=begin;undo.native_end=selection.cpMax;return true;
}
bool restore_native(const CommittedUndo& undo){
 if(!native_window(undo)||undo.native_start<0||undo.native_end<undo.native_start||
    undo.before.empty()||undo.before.size()>MaxOwned||undo.native_start>LONG_MAX-static_cast<LONG>(undo.before.size()))return false;
 CHARRANGE caret{};
 if(!native_selection(undo.focus,caret)||caret.cpMin!=undo.native_end||caret.cpMax!=undo.native_end||
    !native_matches(undo.focus,undo.native_start,undo.native_end,undo.after))return false;
 CHARRANGE range{undo.native_start,undo.native_end};
 native_set_selection(undo.focus,range);
 CHARRANGE selected{};
 if(!native_window(undo)||!native_selection(undo.focus,selected)||selected.cpMin!=range.cpMin||selected.cpMax!=range.cpMax||
    !native_matches(undo.focus,range.cpMin,range.cpMax,undo.after)){
   if(native_window(undo))native_set_selection(undo.focus,caret);
   return false;
 }
 SendMessageW(undo.focus,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(undo.before.c_str()));
 const LONG restored_end=undo.native_start+static_cast<LONG>(undo.before.size());
 if(!native_window(undo)||!native_matches(undo.focus,undo.native_start,restored_end,undo.before))return false;
 CHARRANGE end{restored_end,restored_end};
 native_set_selection(undo.focus,end);return true;
}
bool exact_committed(ITfContext* ctx,TfEditCookie ec,ITfRange* caret,const CommittedUndo& u){
 if(!u.ready()||ctx!=u.ctx.Get()||GetFocus()!=u.focus||!instant_surface(ctx)||
    u.before.size()>MaxOwned||u.after.size()>MaxOwned)return false;
 LONG cmp=1;
 if(FAILED(caret->CompareStart(ec,u.range.Get(),TF_ANCHOR_END,&cmp))||cmp!=0)return false;
 WCHAR buf[MaxOwned+1]{};ULONG n=0;
 if(FAILED(u.range->GetText(ec,0,buf,MaxOwned+1,&n))||n!=u.after.size())return false;
 return std::wstring_view(buf,n)==u.after;
}
bool switch_on_commit(LANGID desired,HWND original_focus){
 if((desired!=LangEn&&desired!=LangRu)||!original_focus||GetFocus()!=original_focus||
    protected_window()||!cybtype::enabled()||!cybtype::auto_layout())return false;
 ComPtr<ITfInputProcessorProfiles> languages;
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf())))||
    FAILED(languages.As(&profiles)))return false;
 LANGID before=0;
 TF_INPUTPROCESSORPROFILE active{};
 if(FAILED(languages->GetCurrentLanguage(&before))||before==desired||(before!=LangEn&&before!=LangRu)||
    FAILED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active))||active.clsid!=CLSID_CybType||
    active.guidProfile!=(before==LangEn?ProfileEn:ProfileRu))return false;
 LANGID* list=nullptr;ULONG count=0;bool installed=false;
 if(SUCCEEDED(languages->GetLanguageList(&list,&count))&&list){
   for(ULONG i=0;i<count;++i)if(list[i]==desired)installed=true;
   CoTaskMemFree(list);
 }
 BOOL enabled=FALSE;const GUID& requested=desired==LangEn?ProfileEn:ProfileRu;
 if(!installed||FAILED(languages->IsEnabledLanguageProfile(CLSID_CybType,desired,requested,&enabled))||!enabled||
    GetFocus()!=original_focus||protected_window()||!cybtype::auto_layout()||!cybtype::enabled())return false;
 // Called outside any edit lock after successful EndComposition.
 // A language transition can synchronously deactivate the old service.
 // Windows remembers the most recently active input profile per language.
 // When it remembers a stock keyboard, ChangeCurrentLanguage alone can
 // select that keyboard rather than our requested, already enabled TIP.
 // Only recover from that exact stock state, in the same consented focus.
 const auto still_allowed=[&](){
   return GetFocus()==original_focus&&!protected_window()&&cybtype::enabled()&&cybtype::auto_layout();
 };
 const auto active_is=[&](LANGID lang,const GUID& profile){
   LANGID current=0;TF_INPUTPROCESSORPROFILE found{};
   return SUCCEEDED(languages->GetCurrentLanguage(&current))&&current==lang&&
       SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&found))&&
       found.dwProfileType==TF_PROFILETYPE_INPUTPROCESSOR&&found.clsid==CLSID_CybType&&found.guidProfile==profile;
 };
 const auto stock_is=[&](LANGID lang){
   LANGID current=0;TF_INPUTPROCESSORPROFILE found{};
   if(FAILED(languages->GetCurrentLanguage(&current))||current!=lang||
      FAILED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&found))||
      found.dwProfileType!=TF_PROFILETYPE_KEYBOARDLAYOUT||found.clsid==CLSID_CybType)return false;
   const auto hkl=reinterpret_cast<ULONG_PTR>(found.hkl);
   return LOWORD(hkl)==lang&&HIWORD(hkl)==lang;
 };
 const auto activate_own_from_stock=[&](LANGID lang,const GUID& profile){
   BOOL allowed=FALSE;
   if(!still_allowed()||!stock_is(lang)||
      FAILED(languages->IsEnabledLanguageProfile(CLSID_CybType,lang,profile,&allowed))||!allowed||!still_allowed())return false;
   // For this session only: never enable a disabled profile, register a
   // substitute layout, modify defaults, or touch a different input method.
   return profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,lang,CLSID_CybType,profile,nullptr,TF_IPPMF_FORSESSION)==S_OK&&
       active_is(lang,profile);
 };
 if(languages->ChangeCurrentLanguage(desired)!=S_OK)return false;
 if(still_allowed()&&(active_is(desired,requested)||activate_own_from_stock(desired,requested)))return true;
 // Do not touch a different focus or a revoked session. Otherwise try to
 // restore the exact original profile, not merely its language.
 const GUID& original=before==LangEn?ProfileEn:ProfileRu;
 if(still_allowed()&&languages->ChangeCurrentLanguage(before)==S_OK&&
    still_allowed()&&!active_is(before,original))activate_own_from_stock(before,original);
 return false;
}
class EditSession final:public ITfEditSession {
 std::atomic<ULONG> refs{1};std::function<HRESULT(TfEditCookie)> action;bool active=true,dispatched=false;
 public:
 explicit EditSession(std::function<HRESULT(TfEditCookie)> a):action(std::move(a)){++objects;}
 ~EditSession(){--objects;}
 STDMETHODIMP QueryInterface(REFIID iid,void**p)override{if(!p)return E_POINTER;*p=nullptr;if(iid==IID_IUnknown||iid==IID_ITfEditSession){*p=static_cast<ITfEditSession*>(this);AddRef();return S_OK;}return E_NOINTERFACE;}
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs;}
 STDMETHODIMP_(ULONG) Release()override{auto n=--refs;if(!n)delete this;return n;}
 bool called()const noexcept{return dispatched;}
 void disarm(){active=false;}
 STDMETHODIMP DoEditSession(TfEditCookie ec)override{if(!active||dispatched)return E_ABORT;dispatched=true;try{return action(ec);}catch(...){return E_FAIL;}}
};
HRESULT sync_session(ITfContext* ctx,TfClientId id,DWORD access,std::function<HRESULT(TfEditCookie)> action){
 if(!ctx||id==TF_CLIENTID_NULL)return E_FAIL;
 auto* session=new(std::nothrow) EditSession(std::move(action));if(!session)return E_OUTOFMEMORY;
 HRESULT result=E_FAIL;HRESULT hr=ctx->RequestEditSession(id,session,TF_ES_SYNC|access,&result);
 const bool called=session->called();
 session->disarm();session->Release();
 // A nominal S_OK is not positive proof if the edit callback never ran.
 if(!called){tick(EditDenied);word_stage(WordStage::EditLockDenied);return FAILED(hr)?hr:FAILED(result)?result:E_FAIL;}
 if(FAILED(hr)||FAILED(result)){tick(EditDenied);word_stage(WordStage::EditDenied);}
 return FAILED(hr)?hr:result;
}
// A read-only asynchronous session owns its closure until TSF releases it.
// It never captures references to a stack frame or consumes a keystroke.
class AsyncWordRead final:public ITfEditSession {
 std::atomic<ULONG> refs{1};std::function<HRESULT(TfEditCookie)> action;
 public:
 explicit AsyncWordRead(std::function<HRESULT(TfEditCookie)> fn):action(std::move(fn)){++objects;}
 ~AsyncWordRead(){--objects;}
 STDMETHODIMP QueryInterface(REFIID id,void**p)override{if(!p)return E_POINTER;*p=nullptr;if(id!=IID_IUnknown&&id!=IID_ITfEditSession)return E_NOINTERFACE;*p=static_cast<ITfEditSession*>(this);AddRef();return S_OK;}
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs;}
 STDMETHODIMP_(ULONG) Release()override{auto n=--refs;if(!n)delete this;return n;}
 STDMETHODIMP DoEditSession(TfEditCookie ec)override{
   if(!action)return E_ABORT;
   auto fn=std::move(action);action={};
   try{return fn(ec);}catch(...){return E_FAIL;}
 }
};
class Service final:public ITfTextInputProcessorEx,public ITfKeyEventSink,public ITfCompositionSink {
 std::atomic<ULONG> refs{1};
 ComPtr<ITfThreadMgr> manager;
 TfClientId cid=TF_CLIENTID_NULL;
 ComPtr<ITfContext> owned_context;ComPtr<ITfComposition> composition;
 // Only context/focus metadata, no command text: an explicitly recognized
 // fresh technical prefix makes the remaining line passive.
 ComPtr<ITfContext> technical_context; HWND technical_focus=nullptr;
 void reset_technical(){technical_context.Reset();technical_focus=nullptr;}
 bool technical_passthrough(ITfContext* ctx,WPARAM key){
   if(!technical_context)return false;
   if(!foreground||!cybtype::enabled()||ctx!=technical_context.Get()||
      technical_focus!=GetFocus()){reset_technical();return false;}
   if(key==VK_RETURN&&!mod(VK_CONTROL)&&!mod(VK_MENU)&&!mod(VK_LWIN)&&!mod(VK_RWIN))reset_technical();
   return true; // never claim or edit technical-line keys
 }

 std::wstring owned,undo_before,candidate;bool sealed=false,foreground=false,initial_sentence=false,runtime_admitted=false;LANGID pending_language=0;
 CommittedUndo committed;
 SentenceAnchor sentence;
 cybtype::ShiftTaps shift_taps;
 ComPtr<ITfContext> shift_context;
 HWND shift_focus=nullptr;
 void reset_shift(){shift_taps.reset();shift_context.Reset();shift_focus=nullptr;}
 bool shift_undo_available(ITfContext* ctx){
   return ctx&&foreground&&manager&&cybtype::enabled()&&
     ((composition&&same_context(ctx)&&!undo_before.empty())||
      (cybtype::instant_layout()&&committed.ready()&&ctx==committed.ctx.Get()&&GetFocus()==committed.focus));
 }
 HRESULT read_scope(ITfContext* ctx,const cybtype::WordProof* proof=nullptr,bool* missing=nullptr){
   return sync_session(ctx,cid,TF_ES_READ,[this,ctx,proof,missing](TfEditCookie ec){
     ComPtr<ITfRange> caret;
     return get_caret(ctx,ec,caret)==S_OK&&scope_allowed(ctx,ec,caret.Get(),exclusions,proof,missing)?S_OK:S_FALSE;
   });
 }
 // Word provides incomplete TSF text-change notifications. Observe
 // only key categories and native collapsed position deltas after the
 // host processes its input. ApplicationEvents4 invalidates the chain on
 // caret movement or other document/window events; it is not a typing sink.
 enum class WordIntent{Letter,Space};
 ComPtr<ITfContext> word_edit_context;
 HWND word_edit_focus=nullptr;
 cybtype::WordCaretChain word_chain;
 cybtype::WordColdProbeGate word_cold_gate;
 cybtype::WordCaretEvents word_events;
 cybtype::WordDispatch word_event_app,word_chain_doc;
 ULONGLONG word_generation=0,word_chain_deadline=0;
 bool word_sample_pending=false;
 // Diagnostic-only marker; it is never used to decide whether to edit.
 bool word_baseline_queued=false;
 enum class WordCancelCause{Other,Key,Event};
 cybtype::WordIdleTask word_commit_idle;
 void word_clear_chain(){word_chain.reset();word_chain_doc.Reset();word_chain_deadline=0;}
 void word_cancel_pending(WordCancelCause cause=WordCancelCause::Other){
   const bool baseline=word_baseline_queued;
   word_baseline_queued=false;
   ++word_generation;word_commit_idle.cancel();word_sample_pending=false;
   if(baseline)word_stage(cause==WordCancelCause::Key?WordStage::WordColdBaselineCancelledByKey:
     cause==WordCancelCause::Event?WordStage::WordColdBaselineCancelledByEvent:WordStage::WordColdBaselineCancelledOther);
 }
 void word_cancel_all(WordCancelCause cause=WordCancelCause::Other){word_cancel_pending(cause);word_clear_chain();}
 void word_detach(){
   word_cancel_all();word_cold_gate.detach();word_events.close();word_event_app.Reset();word_edit_context.Reset();word_edit_focus=nullptr;
 }
 bool word_current(ITfContext* ctx,HWND focus) {
   ComPtr<ITfDocumentMgr> doc;ComPtr<ITfContext> top;
   return ctx&&manager&&foreground&&cybtype::enabled()&&GetFocus()==focus&&
     word_edit_context.Get()==ctx&&word_edit_focus==focus&&verified_word_surface(ctx)&&
     exclusions.permits(process_basename())&&!protected_window()&&
     manager->GetFocus(doc.GetAddressOf())==S_OK&&doc&&doc->GetTop(top.GetAddressOf())==S_OK&&top.Get()==ctx;
 }
 // Both the idle preflight and the one-shot cold pre-key fallback use
 // precisely the same two independent native metadata observations. No
 // permission, text or input is stored; the asynchronous boundary still
 // needs its own fresh ordinary-document/TSF/native replacement proof.
 bool word_seed_empty_baseline(ITfContext* context,HWND focus,HWND root,
                               ULONGLONG seq,ULONGLONG deadline){
   const auto fresh=[&](){return word_generation==seq&&GetTickCount64()<=deadline&&
     foreground&&manager&&cybtype::enabled()&&cybtype::word_preview()&&
     GetFocus()==focus&&GetForegroundWindow()==root&&!word_chain.established();};
   if(!context||!fresh()||!word_current(context,focus)||!fresh())return false;
   TF_STATUS status{};
   if(FAILED(context->GetStatus(&status))||(status.dwDynamicFlags&TF_SD_READONLY)||
      compartment_set(context,GUID_COMPARTMENT_KEYBOARD_DISABLED)||
      compartment_set(context,GUID_COMPARTMENT_EMPTYCONTEXT)||!fresh())return false;
   cybtype::WordCaretSnapshot first,second;
   if(!cybtype::word_caret_snapshot(focus,root,first,true)||!fresh()||
      !word_connect_events(first.app.Get())||!fresh()||
      !cybtype::word_caret_snapshot(focus,root,second,false)||!fresh()||
      !cybtype::word_same_identity(first.doc.Get(),second.doc.Get())||
      !cybtype::word_same_identity(first.app.Get(),second.app.Get())||
      !word_current(context,focus)||!fresh()||!word_events.active()||
      !word_chain.seed_idle_baseline(first.pos,second.pos))return false;
   word_chain_doc=second.doc;word_chain_deadline=GetTickCount64()+1500;
   word_cold_gate.reset(); // ordinary document just positively verified
   return true;
 }
 // One metadata-only preflight after entering an ordinary Word document
 // or moving the caret. No document text, proof or input is stored, and
 // a newer key/event cancels this callback before it can establish a
 // baseline. Actual correction still requires the separate boundary proof.
 void request_word_baseline(){
   if(!manager||!foreground||!cybtype::enabled()||!cybtype::word_preview()||
      !word_process()||cybtype::word_metadata_busy||word_chain.established())return;
   // An Enter-triggered posted callback can run before Word commits the
   // paragraph break. In smart mode wait for the next physical letter's
   // fresh pre-key proof instead of seeding from that transient position.
   if(word_cold_gate.paragraph_refresh_pending()&&!cybtype::lite_mode())return;
   const HWND focus=GetFocus(),root=GetForegroundWindow();
   if(!focus||!root||protected_window())return;
   const ULONGLONG seq=word_generation,deadline=GetTickCount64()+300;
   try{
     const bool queued=word_commit_idle.post(module,[this,seq,focus,root,deadline](){
       word_baseline_queued=false;
       ComPtr<ITfTextInputProcessorEx> alive(static_cast<ITfTextInputProcessorEx*>(this));
       const auto fresh=[&](){return word_generation==seq&&GetTickCount64()<=deadline&&
          foreground&&manager&&cybtype::enabled()&&cybtype::word_preview()&&
          GetFocus()==focus&&GetForegroundWindow()==root&&!word_chain.established();};
       if(!fresh()){word_stage(WordStage::WordColdBaselineRejected);return;}
       ComPtr<ITfDocumentMgr> doc;ComPtr<ITfContext> context;
       if(manager->GetFocus(doc.GetAddressOf())!=S_OK||!doc||
          doc->GetTop(context.GetAddressOf())!=S_OK||!context||!fresh()||
          !verified_word_surface(context.Get())||
          !exclusions.permits(process_basename())||protected_window()){word_stage(WordStage::WordColdBaselineRejected);return;}
       // Do not change the tracked context while an older context is bound.
       // A focus change must clear it through the ordinary detach path.
       if(word_edit_context&&(word_edit_context.Get()!=context.Get()||word_edit_focus!=focus)){
         word_stage(WordStage::WordColdBaselineRejected);return;
       }
       word_edit_context=context;word_edit_focus=focus;
       word_stage(WordStage::WordIdleProbeStarted);
       if(!word_seed_empty_baseline(context.Get(),focus,root,seq,deadline)){
         word_stage(WordStage::WordIdleProbeDenied);word_stage(WordStage::WordColdBaselineRejected);return;
       }
       word_stage(WordStage::WordIdleProbeAllowed);word_stage(WordStage::WordColdSeedReady);
     });
     if(queued){word_baseline_queued=true;word_stage(WordStage::WordColdBaselineQueued);}
     else word_stage(WordStage::WordColdBaselinePostFailed);
   }catch(...){word_stage(WordStage::WordColdBaselinePostFailed);/* Safety fallback: first partial word is skipped. */}
 }
 bool word_connect_events(IDispatch* app){
   if(word_events.active()&&cybtype::word_same_identity(word_event_app.Get(),app))return true;
   word_events.close();word_event_app.Reset();word_clear_chain();
   if(!word_events.open(app,[this](){
     if(word_chain.idle_ready()||word_chain.idle_retrying())word_stage(WordStage::WordColdSeedInvalidated);
     word_stage(WordStage::WordSelectionInvalidated);word_cancel_all(WordCancelCause::Event);
     if(!cybtype::word_metadata_busy)request_word_baseline();
   })){
     word_stage(WordStage::WordEditSinkDenied);return false;
   }
   word_event_app=app;word_stage(WordStage::WordEditSinkReady);return true;
 }
 void word_schedule_boundary(ITfContext* ctx,cybtype::WordDispatch expectedDoc,long expectedPos,
                             unsigned count,cybtype::WordProof proof,ULONGLONG seq,HWND focus,HWND root,ULONGLONG deadline){
   ComPtr<ITfContext> context=ctx;
   if(!word_current(ctx,focus)||word_generation!=seq||!proof.focused||!expectedDoc||count<2||count>40)return;
   ComPtr<ITfTextInputProcessorEx> hold(static_cast<ITfTextInputProcessorEx*>(this));
   auto* session=new(std::nothrow) AsyncWordRead([this,hold,seq,focus,root,deadline,context,expectedDoc,expectedPos,count,proof](TfEditCookie ec){
     word_stage(WordStage::WordAsyncReadEntered);
     if(word_generation!=seq||GetTickCount64()>deadline||!word_current(context.Get(),focus)){
       word_stage(WordStage::WordAsyncStale);return S_FALSE;
     }
     ComPtr<ITfRange> caret,span;
     if(get_caret(context.Get(),ec,caret)!=S_OK||!scope_allowed(context.Get(),ec,caret.Get(),exclusions,&proof)){
       word_stage(WordStage::WordAsyncScopeDenied);return S_FALSE;
     }
     // A reentrant context/scope query can supersede the observation.
     if(word_generation!=seq||GetTickCount64()>deadline||!word_events.active()||!proof.matches(GetFocus(),GetForegroundWindow(),context.Get())){
       word_stage(WordStage::WordAsyncStale);return S_FALSE;
     }
     if(caret->Clone(span.GetAddressOf())!=S_OK||!span){word_stage(WordStage::WordAsyncSpanDenied);return S_FALSE;}
     LONG moved=0; const LONG length=static_cast<LONG>(count+1);
     if(span->ShiftStart(ec,-length,&moved,nullptr)!=S_OK||moved!=-length){word_stage(WordStage::WordAsyncSpanDenied);return S_FALSE;}
     wchar_t buf[42]{};ULONG n=0;
     if(span->GetText(ec,0,buf,42,&n)!=S_OK||n!=count+1||buf[count]!=L' '){word_stage(WordStage::WordAsyncSpanDenied);return S_FALSE;}
     std::wstring before(buf,n);
     if(!cybtype::plain_word(std::wstring_view(before).substr(0,count))){word_stage(WordStage::WordAsyncSpanDenied);return S_FALSE;}
     ComPtr<ITfRange> prior;
     LONG shifted=0;wchar_t prev[2]{};ULONG plen=0;
     if(span->Clone(prior.GetAddressOf())!=S_OK||!prior||prior->Collapse(ec,TF_ANCHOR_START)!=S_OK||
        prior->ShiftStart(ec,-1,&shifted,nullptr)!=S_OK){word_stage(WordStage::WordAsyncPriorApi);return S_FALSE;}
     if(shifted==-1){
       if(prior->GetText(ec,0,prev,2,&plen)!=S_OK||plen!=1){word_stage(WordStage::WordAsyncPriorApi);return S_FALSE;}
       if(prev[0]!=L' '&&prev[0]!=L'\t'&&prev[0]!=L'\r'&&prev[0]!=L'\n'){
         word_stage(WordStage::WordAsyncPriorDenied);return S_FALSE;
       }
     }else if(shifted!=0){word_stage(WordStage::WordAsyncPriorApi);return S_FALSE;}
     if(word_generation!=seq||GetTickCount64()>deadline||!word_events.active()||!proof.matches(GetFocus(),GetForegroundWindow(),context.Get())){
       word_stage(WordStage::WordAsyncStale);return S_FALSE;
     }
     // The complete token and both lexical boundaries were independently
     // observed under this fresh read lock. Preserve only the empty native
     // position as a one-shot retry seed even if the dictionary needs no
     // correction. This cannot admit text, bypass the native write proof,
     // or recover a missed key. Old input generations cannot verify a seed.
     if(word_chain_doc.Get()==expectedDoc.Get())word_chain.verify_observed_space(expectedPos);
     auto* dictionary=personal.refresh();
     if(!dictionary){word_stage(WordStage::WordAsyncRuleDenied);return S_FALSE;}
     const auto corrected=cybtype::correct_word_boundary(before,cybtype::lite_mode()?cybtype::Mode::Lite:cybtype::Mode::Smart,dictionary);
     if(!cybtype::word_native_pair(before,corrected.text,corrected.layout_changed)||
        !cybtype::plain_word(std::wstring_view(corrected.text).substr(0,count))){word_stage(WordStage::WordAsyncRuleDenied);return S_FALSE;}
     word_stage(WordStage::WordAsyncCandidate);
     if(!word_commit_idle.post(module,[this,seq,focus,root,deadline,context,expectedDoc,expectedPos,before,after=corrected.text,layout=corrected.layout_changed](){
       ComPtr<ITfTextInputProcessorEx> alive(static_cast<ITfTextInputProcessorEx*>(this));
       const auto current=[&](){
         if(word_generation!=seq||GetTickCount64()>deadline){word_stage(WordStage::WordNativeGeneration);return false;}
         if(!word_events.active()){word_stage(WordStage::WordNativeEventLost);return false;}
         if(!word_current(context.Get(),focus)){word_stage(WordStage::WordNativeContextLost);return false;}
         // The context query can dispatch reentrant Word/TSF callbacks.
         if(word_generation!=seq||GetTickCount64()>deadline){word_stage(WordStage::WordNativeGeneration);return false;}
         if(!word_events.active()){word_stage(WordStage::WordNativeEventLost);return false;}
         return true;
       };
       using R=cybtype::WordNativeResult;
       auto result=current()?cybtype::word_native_replace(focus,root,expectedDoc.Get(),expectedPos,before,after,current,layout):R::Precondition;
       if(result==R::Success||result==R::SuccessBoundary){
         if(result==R::SuccessBoundary){
           word_stage(WordStage::WordNativeBoundaryResolved);
           // The mutation proof already established exactly +1 for this
           // same observed Space. Offer that confirmed position only as a
           // one-letter alternative; native samples may remain delayed.
           // Never adjust an in-flight token or an invalidated context.
           if(word_generation==seq&&word_edit_context.Get()==context.Get()&&
              word_edit_focus==focus&&word_events.active()&&
              word_chain_doc.Get()==expectedDoc.Get()&&GetFocus()==focus&&
              GetForegroundWindow()==root&&expectedPos>=0&&expectedPos<2147483647L)
             word_chain.reconcile_space(expectedPos,expectedPos+1);
         }
         word_stage(WordStage::Correction);cybtype::journal_record(layout?cybtype::JournalKind::Layout:cybtype::JournalKind::Correction);
       }else{
         word_stage(WordStage::WordNativeEditDenied);
         switch(result){
         case R::Precondition:word_stage(WordStage::WordNativePrecondition);break;
         case R::NativeObject:word_stage(WordStage::WordNativeObject);break;
         case R::Metadata:word_stage(WordStage::WordNativeMetadata);break;
         case R::Identity:word_stage(WordStage::WordNativeIdentity);break;
         case R::Caret:word_stage(WordStage::WordNativeCaret);break;
         case R::Range:word_stage(WordStage::WordNativeRange);break;
         case R::TextMismatch:word_stage(WordStage::WordNativeText);break;
         case R::FinalMetadata:word_stage(WordStage::WordNativeFinalMetadata);break;
         case R::FinalCaret:word_stage(WordStage::WordNativeFinalCaret);break;
         case R::Font:word_stage(WordStage::WordNativeFont);break;
         case R::Timeout:word_stage(WordStage::WordNativeTimeout);break;
         case R::Stale:word_stage(WordStage::WordNativeStale);break;
         case R::Put:word_stage(WordStage::WordNativePut);break;
         default:break;
         }
       }
     }))return S_FALSE;
     return S_OK;
   });
   if(session){
     HRESULT result=E_FAIL;
     const HRESULT hr=context->RequestEditSession(cid,session,TF_ES_ASYNC|TF_ES_READ,&result);
     session->Release();
     if(FAILED(hr)||FAILED(result))word_stage(WordStage::WordAsyncReadDenied);
     else word_stage(WordStage::WordAsyncReadRequested);
   }
 }
 void word_note_key(ITfContext* ctx,WPARAM key,LPARAM data){
   if(word_sample_pending){
     if(word_chain.retrying())word_stage(WordStage::WordColdRetrySuperseded);
     word_stage(WordStage::WordSampleSuperseded);
     word_clear_chain();
   }
   word_cancel_pending(WordCancelCause::Key);
   if(!ctx||!foreground||!cybtype::enabled()||!verified_word_surface(ctx)||
      !exclusions.permits(process_basename())||protected_window()){word_detach();return;}
   const HWND focus=GetFocus(),root=GetForegroundWindow();
   if(word_edit_context.Get()!=ctx||word_edit_focus!=focus){
     word_detach();word_edit_context=ctx;word_edit_focus=focus;
   }
   if(cybtype::word_metadata_busy||mod(VK_CONTROL)||mod(VK_MENU)||mod(VK_LWIN)||mod(VK_RWIN)||
      (static_cast<ULONG_PTR>(data)&(1ull<<30))){word_clear_chain();return;}
   WordIntent intent;
   if(key==VK_SPACE&&!mod(VK_SHIFT))intent=WordIntent::Space;
   else if((key>='A'&&key<='Z')||key==VK_OEM_1||key==VK_OEM_2||key==VK_OEM_3||
           key==VK_OEM_4||key==VK_OEM_5||key==VK_OEM_6||key==VK_OEM_7||
           key==VK_OEM_COMMA||key==VK_OEM_PERIOD)intent=WordIntent::Letter;
   else {
     word_clear_chain();
     if(key==VK_RETURN)word_cold_gate.after_enter();
     if(key==VK_RETURN||key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN||
        key==VK_HOME||key==VK_END||key==VK_NEXT||key==VK_PRIOR)request_word_baseline();
     return;
   }
   // OnTestKeyDown is a query before Word handles the key, never proof
   // that a character was inserted. The idle seed can expire while the
   // user pauses, or be cancelled before the first letter. On that cold
   // path only, try the same read-only, two-snapshot proof before Word
   // handles input. Never consume a key or retry synchronously per letter.
   const ULONGLONG seq=word_generation;
   ComPtr<ITfContext> context=ctx;
   if(intent==WordIntent::Letter){
     if(word_cold_gate.take_paragraph_refresh()&&!cybtype::lite_mode()){
       word_clear_chain();word_stage(WordStage::WordParagraphRefresh);
     }
     if(word_chain_deadline&&GetTickCount64()>word_chain_deadline){
       if(word_chain.idle_ready()||word_chain.idle_retrying())word_stage(WordStage::WordColdSeedExpired);
       word_clear_chain();
     }
     if(!cybtype::lite_mode()&&word_cold_gate.claim(word_chain.established())){
       word_stage(WordStage::WordColdPreKeyStarted);
       // 100 ms cumulative acceptance budget, not a blocking COM timeout.
       // With a slow, reentrant or restricted host, ordinary Word input
       // continues unchanged; no stale position is accepted.
       bool seeded=false;
       try{seeded=word_seed_empty_baseline(context.Get(),focus,root,seq,GetTickCount64()+100);}catch(...){/* fail closed */}
       word_stage(seeded?WordStage::WordColdPreKeyAccepted:WordStage::WordColdPreKeyRejected);
       if(word_generation!=seq)return; // nested key/event already invalidated us
     }
   }
   const ULONGLONG deadline=GetTickCount64()+300;
   word_sample_pending=true;
   try{
     if(!word_commit_idle.post(module,[this,seq,deadline,focus,root,context,intent](){
       ComPtr<ITfTextInputProcessorEx> alive(static_cast<ITfTextInputProcessorEx*>(this));
       if(word_generation!=seq)return;
       word_sample_pending=false;
       if(GetTickCount64()>deadline||!word_current(context.Get(),focus)){word_cancel_all();return;}
       if(word_chain_deadline&&GetTickCount64()>word_chain_deadline){
         if(word_chain.idle_ready()||word_chain.idle_retrying())word_stage(WordStage::WordColdSeedExpired);
         word_clear_chain();
       }
       const bool full=!word_chain.established()||intent==WordIntent::Space||!word_events.active();
       cybtype::WordCaretSnapshot sample;
       if(!cybtype::word_caret_snapshot(focus,root,sample,full)||word_generation!=seq||
          !word_current(context.Get(),focus)){word_stage(WordStage::WordCaretSnapshotDenied);word_cancel_all();return;}
       if(!word_connect_events(sample.app.Get())||word_generation!=seq){word_cancel_all();return;}
       if(word_chain_doc&&!cybtype::word_same_identity(word_chain_doc.Get(),sample.doc.Get()))word_clear_chain();
       word_chain_doc=sample.doc;word_chain_deadline=GetTickCount64()+1500;
       if(full)word_cold_gate.reset(); // successful full independent proof
       word_stage(WordStage::WordEditObserved);
       const bool seeded=word_chain.idle_ready(),missing=!word_chain.established();
       // A first-key retry confirms +1 independently, but the next posted
       // Word sample may again lag at that same position. Retry any known
       // active chain once for that key. Zero is never counted, and a newer
       // key/event cancels rather than guessing old text or missing input.
       if(word_chain.begin_zero_retry(sample.pos,intent==WordIntent::Space)){
         auto expectedDoc=sample.doc;
         word_sample_pending=true;
         word_stage(seeded?WordStage::WordColdRetryQueued:WordStage::WordChainRetryQueued);
         if(!word_commit_idle.post_after_input(module,[this,seq,deadline,focus,root,context,expectedDoc,intent,seeded](){
           ComPtr<ITfTextInputProcessorEx> hold(static_cast<ITfTextInputProcessorEx*>(this));
           if(word_generation!=seq)return;
           word_sample_pending=false;
           if(seeded)word_stage(WordStage::WordColdRetryStarted);
           const auto rejected=[&](){word_stage(seeded?WordStage::WordColdRetryRejected:WordStage::WordChainRetryRejected);word_cancel_all();};
           if(GetTickCount64()>deadline||!word_current(context.Get(),focus)||
              word_generation!=seq||!word_events.active()||word_chain_doc.Get()!=expectedDoc.Get()){
             rejected();return;
           }
           cybtype::WordCaretSnapshot later;
           // A retried Space must independently pass the FULL ordinary
           // document proof again before the usual TSF read/transaction.
           if(!cybtype::word_caret_snapshot(focus,root,later,intent==WordIntent::Space)||word_generation!=seq||
              !cybtype::word_same_identity(expectedDoc.Get(),later.doc.Get())||
              !cybtype::word_same_identity(word_event_app.Get(),later.app.Get())||
              !word_current(context.Get(),focus)||word_generation!=seq||
              GetTickCount64()>deadline||!word_events.active()){
             rejected();return;
           }
           if(intent==WordIntent::Letter){
             if(!word_chain.complete_zero_letter(later.pos)){rejected();return;}
             word_stage(WordStage::WordEditObserved);
             word_stage(seeded?WordStage::WordColdRetryAccepted:WordStage::WordChainRetryAccepted);
             return;
           }
           const unsigned count=word_chain.complete_zero_space(later.pos);
           if(!count){rejected();return;}
           word_stage(WordStage::WordChainRetryAccepted);word_stage(WordStage::WordBoundaryReady);
           cybtype::WordProof proof{focus,root,context.Get(),GetTickCount64()};
           word_schedule_boundary(context.Get(),expectedDoc,later.pos,count,proof,seq,focus,root,GetTickCount64()+600);
         })){word_stage(WordStage::WordColdRetryPostFailed);word_cancel_all();}
         return;
       }
       if(intent==WordIntent::Letter){
         const bool accepted=word_chain.letter(sample.pos);
         if(seeded)word_stage(accepted?WordStage::WordColdSeedFirstAccepted:WordStage::WordColdSeedFirstRejected);
         else if(missing)word_stage(WordStage::WordColdNoBaseline);
         else if(!accepted)word_stage(WordStage::WordChainLetterRejected);
         return;
       }
       const unsigned count=word_chain.space(sample.pos);
       if(!count){word_stage(WordStage::WordRangeRejected);return;}
       // Full Word proof freshly obtained by the Space snapshot, followed
       // by an independent async read lock and explicit scope check.
       word_stage(WordStage::WordBoundaryReady);
       cybtype::WordProof proof{focus,root,context.Get(),GetTickCount64()};
       word_schedule_boundary(context.Get(),sample.doc,sample.pos,count,proof,seq,focus,root,GetTickCount64()+600);
     }))word_cancel_all();
   }catch(...){word_cancel_all();}
 }
 // A one-shot warm-up after a cold/failed native query. Its result is
 // deliberately discarded: no cached policy evidence can permit an edit.
 cybtype::WordIdleTask word_idle;
 ComPtr<ITfContext> word_idle_context;
 HWND word_idle_focus=nullptr;
 void reset_word_idle(){word_idle.cancel();word_idle_context.Reset();word_idle_focus=nullptr;}
 void request_word_idle(ITfContext* ctx){
   if(!ctx||!foreground||!cybtype::enabled()||!verified_word_surface(ctx)||
      !exclusions.permits(process_basename()))return;
   const HWND focus=GetFocus();
   if(word_idle_context.Get()==ctx&&word_idle_focus==focus)return;
   reset_word_idle();
   word_idle_context=ctx;word_idle_focus=focus;
   // All work stays on the owning Word/TSF thread. No key interception, text
   // reads, document mutation, or stored proof in the message handler.
   try {
     if(!word_idle.post(module,[this](){
       AddRef();
       try{
         auto context=word_idle_context;
         const HWND active=word_idle_focus;
         ComPtr<ITfDocumentMgr> doc;ComPtr<ITfContext> top;
         if(context&&manager&&foreground&&cybtype::enabled()&&GetFocus()==active&&
            manager->GetFocus(doc.GetAddressOf())==S_OK&&doc&&doc->GetTop(top.GetAddressOf())==S_OK&&
            top.Get()==context.Get()&&verified_word_surface(context.Get())&&exclusions.permits(process_basename())){
           bool missing=false;
           if(read_scope(context.Get(),nullptr,&missing)==S_FALSE&&missing&&GetFocus()==active&&
              foreground&&cybtype::enabled()&&verified_word_surface(context.Get())){
             word_stage(WordStage::WordIdleProbeStarted);
             auto result=cybtype::word_probe(active,GetForegroundWindow(),context.Get());
             word_stage(result.proof.focused?WordStage::WordIdleProbeAllowed:WordStage::WordIdleProbeDenied);
           }
         }
       }catch(...){ word_stage(WordStage::WordIdleProbeDenied); }
       Release();
     }))reset_word_idle();
   }catch(...){reset_word_idle();}
 }
 cybtype::WordProof fresh_word_proof(ITfContext* ctx){
   // No Word automation unless a prior TSF read confirmed all ordinary
   // permission/surface/caret conditions and a recognized ordinary/missing scope.
   if(!word_process()||!ctx||!foreground||!cybtype::enabled()||
      !verified_word_surface(ctx)||!exclusions.permits(process_basename()))return {};
   auto probe=cybtype::word_probe(GetFocus(),GetForegroundWindow(),ctx);
   if(!probe.proof.focused){
     word_stage(WordStage::WordMetadataDenied);
     if(probe.failure==cybtype::WordProbeFailure::Stale||probe.failure==cybtype::WordProbeFailure::NativeObject)
       request_word_idle(ctx);
     switch(probe.failure){
     case cybtype::WordProbeFailure::NativeObject:word_stage(WordStage::WordNativeObjectUnavailable);break;
     case cybtype::WordProbeFailure::Identity:word_stage(WordStage::WordIdentityDenied);break;
     case cybtype::WordProbeFailure::Policy:word_stage(WordStage::WordPolicyDenied);break;
     case cybtype::WordProbeFailure::Stale:word_stage(WordStage::WordProofStale);break;
     default:break;
     }
   }
   return probe.proof;
 }
 bool read_scope_allowed(ITfContext* ctx){
   bool missing=false;const auto first=read_scope(ctx,nullptr,&missing);
   if(first==S_OK)return true;
   if(first!=S_FALSE||!missing)return false;
   const auto proof=fresh_word_proof(ctx);
   return proof.focused&&read_scope(ctx,&proof)==S_OK;
 }
 cybtype::WordProof proof_before_edit(ITfContext* ctx){
   if(!word_process())return {};
   bool missing=false;
   if(read_scope(ctx,nullptr,&missing)!=S_FALSE||!missing)return {};
   return fresh_word_proof(ctx);
 }
 bool shift_scope(ITfContext* ctx){
   return shift_undo_available(ctx)&&read_scope_allowed(ctx);
 }
 // The corresponding release event is observed only for a Space/F8
 // that CybType already handled. This avoids changing the layout while
 // the host is still translating the key-down event.
 LANGID queued_language=0;
 HWND queued_focus=nullptr;
 ComPtr<ITfContext> queued_context;
 WPARAM queued_key=0;
 bool queued_repair=false;
 void cancel_queued(){
   if(queued_key)tick(TransitionCancelled);
   queued_language=0;queued_focus=nullptr;queued_context.Reset();queued_key=0;queued_repair=false;
 }
 bool queue_transition(ITfContext* ctx,LANGID target,HWND focus,WPARAM key,bool repair){
   if(!ctx||!focus||!target||!key)return false;
   queued_context=ctx;queued_language=target;queued_focus=focus;queued_repair=repair;queued_key=key;
   tick(TransitionQueued);return true;
 }
 bool matching_release(ITfContext* ctx,WPARAM key){
   return queued_key&&key==queued_key&&ctx&&ctx==queued_context.Get()&&queued_focus==GetFocus()&&manager&&foreground&&cybtype::enabled()&&cybtype::instant_layout()&&allowed_process()&&exclusions.permits(process_basename());
 }
 void complete_transition(ITfContext* ctx){
   const LANGID target=queued_language;const HWND focus=queued_focus;const bool repair=queued_repair;
   queued_language=0;queued_focus=nullptr;queued_context.Reset();queued_key=0;queued_repair=false;
   tick(TransitionFired);
   // Revalidate the actual text store at release, not merely its HWND.
   // Scope may change in place after Space/F8 was consumed. No native range
   // access, language transition or retained committed undo on denial.
   if(!ctx||!instant_surface(ctx)||sync_session(ctx,cid,TF_ES_READ,[this,ctx,repair](TfEditCookie ec){
     ComPtr<ITfRange> caret;
     if(get_caret(ctx,ec,caret)!=S_OK||!scope_allowed(ctx,ec,caret.Get(),exclusions))return S_FALSE;
     if(repair&&(!committed.ready()||ctx!=committed.ctx.Get()||GetFocus()!=committed.focus||
                 !(rich_edit_focus()?anchor_native(committed):exact_committed(ctx,ec,caret.Get(),committed))))return S_FALSE;
     return S_OK;
   })!=S_OK){committed.reset();tick(TransitionRejected);return;}
   AddRef();
   if(repair&&committed.ready()){
     ProfileTransfer bridge{std::move(committed),false};
     transfer=&bridge;
     const bool switched=switch_on_commit(target,focus);if(switched)tick(InstantSwitched);
     transfer=nullptr;
     if(manager&&!bridge.adopted){committed=std::move(bridge.value);if(!switched)committed.target=committed.source;}
   }else switch_on_commit(target,focus);
   Release();
 }
 cybtype::PersonalCache personal;
 cybtype::AppExclusionCache exclusions;
 cybtype::SuggestionPopup popup;
 void hide_suggestion(){popup.hide();candidate.clear();}
 bool show_suggestion(ITfContext* ctx,TfEditCookie ec,const cybtype::Dictionary* dictionary){
   hide_suggestion();
   if(!composition||sealed||cybtype::lite_mode()||!dictionary)return false;
   const auto split=owned.find_last_of(L' ');const size_t index=split==std::wstring::npos?0:split+1;
   const std::wstring prefix=owned.substr(index);
   if(prefix.size()<3||!cybtype::plain_word(prefix))return false;
   auto suggestion=cybtype::suggest(prefix,dictionary);
   // Exact replacement only of the service's own current word. Known prefix
   // suggestions are opt-in: the completion is only applied after visible Tab.
   if(suggestion.size()<=prefix.size()||index+suggestion.size()>MaxOwned||
      _wcsnicmp(suggestion.c_str(),prefix.c_str(),prefix.size())!=0)return false;
   ComPtr<ITfRange> caret;ComPtr<ITfContextView> view;RECT rect{};BOOL clipped=FALSE;
   bool located=get_caret(ctx,ec,caret)==S_OK&&SUCCEEDED(ctx->GetActiveView(view.GetAddressOf()))&&view&&
                SUCCEEDED(view->GetTextExt(ec,caret.Get(),&rect,&clipped))&&!clipped&&
                (rect.left||rect.right||rect.top||rect.bottom);
   if(!located){
     // Only cursor metadata for the exact focused Win32 control; no text read.
     GUITHREADINFO info{};info.cbSize=sizeof(info);
     HWND focus=GetFocus();
     if(!focus||!GetGUIThreadInfo(GetCurrentThreadId(),&info)||info.hwndCaret!=focus)return false;
     POINT top{info.rcCaret.left,info.rcCaret.top},bottom{info.rcCaret.right,info.rcCaret.bottom};
     if(!ClientToScreen(focus,&top)||!ClientToScreen(focus,&bottom))return false;
     rect={top.x,top.y,bottom.x,bottom.y};
   }
   if(!popup.show(module,GetFocus(),rect,suggestion))return false;
   candidate=owned.substr(0,index)+suggestion;
   return true;
 }
 // Store only our own current composition and its one undo transaction.
 void clear(){reset_shift();hide_suggestion();composition.Reset();owned_context.Reset();owned.clear();undo_before.clear();sealed=false;initial_sentence=false;pending_language=0;sentence.reset();reset_technical();}
 HRESULT finish(TfEditCookie ec){
   ComPtr<ITfComposition> c=composition;
   clear();
   return c?c->EndComposition(ec):S_FALSE;
 }
 void finish_old(){
   cancel_queued();committed.reset();
   ComPtr<ITfContext> ctx=owned_context;
   if(ctx&&composition)sync_session(ctx.Get(),cid,TF_ES_READWRITE,[this](TfEditCookie ec){finish(ec);return S_OK;});
   clear();
 }
 // The selected TSF profile can remain alive for hours while the user
 // changes permission or mode. Sample live permission BEFORE handling a
 // key; the individual edit session still verifies its exact text scope.
 // Closing the gate tears down only CybType's own bounded transaction.
 void close_runtime_gate(){
   if(!runtime_admitted)return;
   runtime_admitted=false;
   word_detach();reset_word_idle();finish_old();
 }
 bool admit_runtime(){
   if(!manager||!foreground||!cybtype::enabled()||!allowed_process()||
      !exclusions.permits(process_basename())||protected_window()){
     close_runtime_gate();return false;
   }
   if(!runtime_admitted){
     runtime_admitted=true;
     if(word_process())request_word_baseline();
   }
   return true;
 }
 bool same_context(ITfContext* c){return c==owned_context.Get();}
 bool check_owned(ITfContext* ctx,TfEditCookie ec,ITfRange* caret,ComPtr<ITfRange>& range){
   if(!composition||!same_context(ctx)||owned.size()>MaxOwned)return false;
   if(FAILED(composition->GetRange(range.GetAddressOf()))||!range)return false;
   LONG cmp=1;if(FAILED(caret->CompareStart(ec,range.Get(),TF_ANCHOR_END,&cmp))||cmp!=0)return false;
   // Validate only the bounded range created by this service, not surrounding text.
   WCHAR b[MaxOwned+1]{};ULONG n=0;
   if(FAILED(range->GetText(ec,0,b,static_cast<ULONG>(MaxOwned+1),&n))||n!=owned.size())return false;
   return std::wstring_view(b,n)==owned;
 }
 HRESULT start(ITfContext* ctx,TfEditCookie ec,ITfRange* caret,wchar_t ch,bool& eaten,bool observed_sentence=false){
   initial_sentence=observed_sentence||positively_empty_store(ctx,ec,caret);
   ComPtr<ITfContextComposition> cc;
   if(FAILED(ctx->QueryInterface(IID_PPV_ARGS(cc.GetAddressOf())))){word_stage(WordStage::CompositionDenied);return S_FALSE;}
   ComPtr<ITfComposition> c;
   if(FAILED(cc->StartComposition(ec,caret,static_cast<ITfCompositionSink*>(this),c.GetAddressOf()))||!c){tick(BeginRejected);word_stage(WordStage::CompositionDenied);return S_FALSE;}
   composition=c;owned_context=ctx;
   ComPtr<ITfRange> range;
   if(FAILED(c->GetRange(range.GetAddressOf()))||!range){finish(ec);return S_FALSE;}
   HRESULT hr=range->SetText(ec,0,&ch,1);
   if(FAILED(hr)){tick(ChangeRejected);word_stage(WordStage::ChangeDenied);finish(ec);return S_FALSE;}
   tick(Started);word_stage(WordStage::CompositionStarted);eaten=true;owned.assign(1,ch);undo_before.clear();sealed=false;
   ComPtr<ITfRange> updated;
   if(FAILED(c->GetRange(updated.GetAddressOf()))||!updated||FAILED(move_to_end(ctx,ec,updated.Get())))finish(ec);
   return S_OK;
 }
 HRESULT change(ITfContext* ctx,TfEditCookie ec,ITfRange* range,std::wstring next,bool& eaten){
   HRESULT hr=range->SetText(ec,0,next.c_str(),static_cast<LONG>(next.size()));
   if(FAILED(hr)){tick(ChangeRejected);word_stage(WordStage::ChangeDenied);return S_FALSE;}
   tick(Changed);eaten=true;owned=std::move(next);
   ComPtr<ITfRange> updated;
   if(!composition||FAILED(composition->GetRange(updated.GetAddressOf()))||!updated||
      FAILED(move_to_end(ctx,ec,updated.Get())))finish(ec);
   return S_OK;
 }
 HRESULT key(ITfContext* ctx,TfEditCookie ec,WPARAM keyCode,LPARAM data,bool& eaten,LANGID& switch_after,CommittedUndo& handoff,CommittedUndo& native_undo,const cybtype::WordProof* proof){
   ComPtr<ITfRange> caret;
   if(get_caret(ctx,ec,caret)!=S_OK||!scope_allowed(ctx,ec,caret.Get(),exclusions,proof)){
     committed.reset();sentence.reset();
     if(same_context(ctx)&&composition)finish(ec);
     return S_FALSE;
   }
   ComPtr<ITfRange> range;
   if(composition&&!check_owned(ctx,ec,caret.Get(),range)){
     word_stage(WordStage::OwnedRangeDenied);
     if(same_context(ctx)){
       finish(ec);return S_FALSE; // Within one store: unexpected edit/move is not a new token.
     }
     // The old TSF composition may survive a child-control/context switch
     // without a foreground-process focus callback. Drop its local state,
     // never read or write the old range from the new context's edit lock.
     clear();committed.reset();
     // A fresh ordinary new store can start owning THIS first letter. All
     // scope and caret evidence is reobtained after releasing old references.
     // Nonletter input and private/ambiguous scopes remain pass-through.
     if(!foreground||!cybtype::plain_word(std::wstring(1,key_letter(keyCode,data))))return S_FALSE;
     caret.Reset();
     if(get_caret(ctx,ec,caret)!=S_OK||!scope_allowed(ctx,ec,caret.Get(),exclusions,proof))return S_FALSE;
   }
   if(undo_key(keyCode)&&!composition&&committed.ready()){
     if(!cybtype::instant_layout()){committed.reset();return S_FALSE;}
     if(!exact_committed(ctx,ec,caret.Get(),committed)){
       tick(CommittedRejected);
       if(committed.native_start>=0&&ctx==committed.ctx.Get()&&GetFocus()==committed.focus){
         native_undo=std::move(committed);committed.reset();return S_OK;
       }
       committed.reset();return S_FALSE;
     }
     auto undo=std::move(committed);committed.reset();
     HRESULT hr=undo.range->SetText(ec,0,undo.before.c_str(),static_cast<LONG>(undo.before.size()));
     if(FAILED(hr))return S_FALSE;
     eaten=true;cybtype::journal_record(cybtype::JournalKind::Undo);
     if(SUCCEEDED(move_to_end(ctx,ec,undo.range.Get())))switch_after=undo.source;
     return S_OK;
   }
   if(!undo_key(keyCode))committed.reset();
   const auto* dictionary=personal.refresh();
   if(!dictionary){word_stage(WordStage::ConfigDenied);if(composition)finish(ec);return S_FALSE;}
   if(keyCode!=VK_RETURN)pending_language=0;
   if(keyCode==VK_TAB){
     if(!composition||!popup.visible()||candidate.empty())return S_FALSE;
     const auto old=owned;
     const auto index=old.find_last_of(L' ');const auto offset=index==std::wstring::npos?0:index+1;
     auto current=cybtype::suggest(old.substr(offset),dictionary);
     auto expected=old.substr(0,offset)+current;
     if(current.empty()||expected!=candidate||cybtype::lite_mode()){hide_suggestion();return S_FALSE;}
     auto next=candidate;hide_suggestion();undo_before=old;
     auto hr=change(ctx,ec,range.Get(),std::move(next),eaten);
     if(eaten)cybtype::journal_record(cybtype::JournalKind::Completion);
     return hr;
   }
   hide_suggestion();
   if(undo_key(keyCode)){
     sentence.reset();
     if(!composition||undo_before.empty())return S_FALSE;
     auto original=undo_before;
     auto hr=change(ctx,ec,range.Get(),original,eaten);
     if(eaten){cybtype::journal_record(cybtype::JournalKind::Undo);finish(ec);}return hr;
   }
   if(keyCode==VK_RETURN){
     if(composition){
       const LANGID target=pending_language;
       if(finish(ec)==S_OK&&target&&cybtype::auto_layout())switch_after=target;
     }
     return S_FALSE;
   }
   if(keyCode==VK_BACK){
     sentence.reset();
     if(!composition||owned.empty())return S_FALSE;
     auto next=owned;next.pop_back();undo_before.clear();sealed=false;
     auto hr=change(ctx,ec,range.Get(),next,eaten);if(eaten&&next.empty())finish(ec);else if(eaten)show_suggestion(ctx,ec,dictionary);return hr;
   }
   wchar_t ch=key_letter(keyCode,data);
   // TSF may swallow a physical delimiter after a positive test callback.
   // Preserve the actual observed character within the exact owned range;
   // never synthesize or search neighboring document text.
   const wchar_t punct=ch==0?translated_character(keyCode,data):0;
   if(composition&&range&&rich_edit_focus()&&literal_punctuation(punct)&&owned.size()<MaxOwned){
     const auto split=owned.find_last_of(L' ');
     const auto last=split==std::wstring::npos?std::wstring_view(owned):std::wstring_view(owned).substr(split+1);
     const bool prose=last.size()>=3&&cybtype::sentence_prose_word(last,dictionary);
     sentence.reset();undo_before.clear();sealed=false;
     const auto hr=change(ctx,ec,range.Get(),owned+punct,eaten);
     if(eaten&&composition){sentence.phase=SentenceAnchor::Phase::Punctuation;sentence.capital=terminal_punctuation(punct)&&prose;sentence.focus=GetFocus();sentence.until=GetTickCount64()+10000;tick(SentenceArm);}
     return hr;
   }
   if(sentence.armed()&&!sentence.live())sentence.reset();
   if(composition&&sentence.phase==SentenceAnchor::Phase::Punctuation&&ch==L' '&&owned.size()<MaxOwned){
     const auto raw=owned+ch;auto next=raw;undo_before.clear();
     // A complete first one-word sentence can now be distinguished from
     // a domain/abbreviation continuation. The typed Space is already proved;
     // never capitalize on punctuation alone.
     if(initial_sentence&&owned.size()>1&&owned.find(L' ')==std::wstring::npos&&
        prose_separator(owned.back())&&!cybtype::lite_mode()){
       const auto word=owned.substr(0,owned.size()-1);
       const auto corrected=cybtype::correct_initial_boundary(word+L' ',cybtype::Mode::Smart,dictionary);
       if(!corrected.layout_changed&&corrected.text.size()>1&&corrected.text.back()==L' '&&
          cybtype::plain_word(corrected.text.substr(0,corrected.text.size()-1))){
         next=corrected.text.substr(0,corrected.text.size()-1)+owned.back()+ch;
       }
     }
     if(next!=raw)undo_before=raw;
     const auto hr=change(ctx,ec,range.Get(),std::move(next),eaten);
     if(eaten&&composition){sentence.phase=SentenceAnchor::Phase::Space;tick(SentencePunctVerified);
       if(!undo_before.empty()){word_stage(WordStage::Correction);cybtype::journal_record(cybtype::JournalKind::Correction);}}
     else sentence.reset();
     return hr;
   }
   if(composition&&sentence.phase==SentenceAnchor::Phase::Space&&cybtype::plain_word(std::wstring(1,ch))){
     // check_owned and ordinary scope were proved at the top of this
     // callback. Commit only those observed delimiters and start a fresh run.
     const bool capital=sentence.capital;
     if(finish(ec)!=S_OK)return S_FALSE;
     if(get_caret(ctx,ec,caret)!=S_OK||!scope_allowed(ctx,ec,caret.Get(),exclusions,proof))return S_FALSE;
     if(capital)tick(SentenceStartVerified);return start(ctx,ec,caret.Get(),ch,eaten,capital);
   }
   sentence.reset();
   if(ch==0){if(composition)finish(ec);return S_FALSE;}
   if(ch==L' '&&!composition)return S_FALSE;
   if(composition&&(sealed||owned.size()>=MaxOwned)){
     finish(ec);
     if(ch==L' ')return S_FALSE;
     // New edit starts at the same collapsed selection, after committed text.
     if(get_caret(ctx,ec,caret)!=S_OK)return S_FALSE;
     return start(ctx,ec,caret.Get(),ch,eaten);
   }
   if(!composition)return start(ctx,ec,caret.Get(),ch,eaten);
   // A known technical first token is a conservative opt-out for the rest
   // of the current RichEdit line. The proof is the service-owned word,
   // actual Space and fresh ordinary scope from this same callback.
   if(ch==L' '&&initial_sentence&&rich_edit_focus()&&cybtype::technical_prefix(owned)&&owned.size()<MaxOwned){
     const HWND focus=GetFocus();undo_before.clear();
     const auto hr=change(ctx,ec,range.Get(),owned+ch,eaten);
     if(eaten&&composition&&finish(ec)==S_OK&&GetFocus()==focus){
       technical_context=ctx;technical_focus=focus;
     }
     return hr;
   }
   auto next=owned+ch;undo_before.clear();bool repaired=false,layout=false;
   if(ch==L' '){
     tick(Boundary);word_stage(WordStage::Boundary);const auto mode=cybtype::lite_mode()?cybtype::Mode::Lite:cybtype::Mode::Smart;
     auto corrected=initial_sentence?cybtype::correct_initial_boundary(next,mode,dictionary):cybtype::correct_noninitial_boundary(next,mode,dictionary);
     if(corrected.text!=next){repaired=true;layout=corrected.layout_changed;undo_before=next;next=std::move(corrected.text);}
     // At most two words stay in our own composition. No prior-document reads.
     auto first=next.find(L' ');sealed=first!=std::wstring::npos&&first!=next.size()-1;
   }
   const auto hr=change(ctx,ec,range.Get(),std::move(next),eaten);
   if(eaten&&repaired){
     word_stage(WordStage::Correction);
     cybtype::journal_record(layout?cybtype::JournalKind::Layout:cybtype::JournalKind::Correction);
     if(layout&&composition&&cybtype::auto_layout()){
       const auto transition=cybtype::layout_transition(undo_before,owned);
       pending_language=language_id(transition.target);
       if(pending_language&&cybtype::instant_layout()&&instant_surface(ctx)&&!undo_before.empty()){
         ComPtr<ITfRange> ownRange;ComPtr<ITfRange> currentCaret;
         const LANGID source=language_id(transition.source);
         if(source&&source!=pending_language&&get_caret(ctx,ec,currentCaret)==S_OK&&check_owned(ctx,ec,currentCaret.Get(),ownRange)){
           handoff.ctx=ctx;handoff.range=ownRange;handoff.before=undo_before;handoff.after=owned;
           handoff.source=source;handoff.target=pending_language;handoff.focus=GetFocus();
           handoff.deadline=GetTickCount64()+10000;
           const LANGID target=pending_language;
           if(finish(ec)==S_OK&&get_caret(ctx,ec,currentCaret)==S_OK&&exact_committed(ctx,ec,currentCaret.Get(),handoff)){switch_after=target;tick(CommittedReady);}
           else {tick(CommittedRejected);handoff.reset();}
         }
       }
     }
   }
   if(eaten&&ch!=L' ')show_suggestion(ctx,ec,dictionary);
   return hr;
 }
 public:
 Service(){++objects;}
 ~Service(){word_detach();word_commit_idle.destroy();word_idle.destroy();clear();--objects;}
 STDMETHODIMP QueryInterface(REFIID iid,void**p)override{
   if(!p)return E_POINTER;*p=nullptr;
   if(iid==IID_IUnknown||iid==IID_ITfTextInputProcessor)*p=static_cast<ITfTextInputProcessor*>(this);
   else if(iid==IID_ITfTextInputProcessorEx)*p=static_cast<ITfTextInputProcessorEx*>(this);
   else if(iid==IID_ITfKeyEventSink)*p=static_cast<ITfKeyEventSink*>(this);
   else if(iid==IID_ITfCompositionSink)*p=static_cast<ITfCompositionSink*>(this);
   else return E_NOINTERFACE;
   AddRef();return S_OK;
 }
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs;}
 STDMETHODIMP_(ULONG) Release()override{auto n=--refs;if(!n)delete this;return n;}
 STDMETHODIMP Activate(ITfThreadMgr* tm,TfClientId id)override{return ActivateEx(tm,id,0);}
 STDMETHODIMP ActivateEx(ITfThreadMgr* tm,TfClientId id,DWORD flags)override{
   tick(Activated);word_stage(WordStage::Activation);if(!tm||manager)return E_INVALIDARG;
   // Secure/unidentified/defensively blocked contexts never get a sink.
   // Mode and consent are live policy, not reasons to miss activation.
   if((flags&TF_TMAE_SECUREMODE)||!attachment_eligible()){word_stage(WordStage::ActivationDenied);return S_OK;}
   ComPtr<ITfKeystrokeMgr> keys;
   HRESULT hr=tm->QueryInterface(IID_PPV_ARGS(keys.GetAddressOf()));if(FAILED(hr)){word_stage(WordStage::SinkDenied);return hr;}
   manager=tm;cid=id;foreground=true;
   hr=keys->AdviseKeyEventSink(cid,static_cast<ITfKeyEventSink*>(this),TRUE);
   if(FAILED(hr)){word_stage(WordStage::SinkDenied);manager.Reset();cid=TF_CLIENTID_NULL;foreground=false;}else{
     tick(SinkAdvised);word_stage(WordStage::SinkReady);
     if(admit_runtime()&&transfer&&transfer->value.ready()&&GetFocus()==transfer->value.focus&&cybtype::instant_layout()){
       committed=std::move(transfer->value);transfer->adopted=true;tick(TransferAdopted);
     }
   }
   return hr;
 }
 STDMETHODIMP Deactivate()override{
   word_detach();word_commit_idle.destroy();
   reset_word_idle();word_idle.destroy();
   finish_old();
   if(manager){ComPtr<ITfKeystrokeMgr> keys;if(SUCCEEDED(manager.As(&keys)))keys->UnadviseKeyEventSink(cid);}
   manager.Reset();cid=TF_CLIENTID_NULL;foreground=false;runtime_admitted=false;return S_OK;
 }
 STDMETHODIMP OnSetFocus(BOOL f)override{
   if(!f){runtime_admitted=false;word_detach();reset_word_idle();finish_old();}
   foreground=f!=FALSE;
   if(f){
     // A focus change invalidates previous native metadata even if the
     // application is still active. The next callback can reopen the gate.
     if(runtime_admitted&&word_process()){word_detach();runtime_admitted=false;}
     admit_runtime();
   }
   return S_OK;
 }
 STDMETHODIMP OnTestKeyDown(ITfContext* ctx,WPARAM w,LPARAM l,BOOL* eaten)override{
   tick(TestKey);word_stage(WordStage::TestCallback);if(!eaten)return E_POINTER;*eaten=FALSE;
   if(!admit_runtime())return S_OK;
   if(word_process()){
     if(cybtype::word_metadata_busy){word_cancel_all();return S_OK;}
     word_note_key(ctx,w,l);return S_OK; // never eat Word's ordinary input
   }
   if(cybtype::word_metadata_busy)return S_OK;
   if(technical_passthrough(ctx,w))return S_OK;
   // Only the actual owned-range edit advances a sentence proof.
   if(sentence.armed()&&(!foreground||!cybtype::enabled()||!eligible_key(w)||
      !sentence.live()||!same_context(ctx)||
      (sentence.phase==SentenceAnchor::Phase::Punctuation?w!=VK_SPACE:
        !cybtype::plain_word(std::wstring(1,key_letter(w,l))))))sentence.reset();
   if(word_idle_context&&(word_idle_context.Get()!=ctx||word_idle_focus!=GetFocus()||
      !foreground||!cybtype::enabled()))reset_word_idle();
   if(queued_key&&w!=queued_key){cancel_queued();if(shift_key(w))committed.reset();}
   if(shift_key(w)){
     const auto scan=shift_scan(l);
     if(!scan||shift_modified(scan)||!shift_scope(ctx)){reset_shift();committed.reset();undo_before.clear();pending_language=0;hide_suggestion();return S_OK;}
     // Request the actual key callback, which always returns not-eaten for
     // these modifier events. Test callbacks do not perform edits.
     *eaten=TRUE;return S_OK;
   }
   reset_shift();
   if(!cybtype::instant_layout()||!committed.ready()||!ctx||ctx!=committed.ctx.Get()||GetFocus()!=committed.focus||
      (!undo_key(w)&&!(queued_key&&queued_repair&&w==VK_SPACE)&&w!=VK_CONTROL&&w!=VK_LCONTROL&&w!=VK_RCONTROL&&w!=VK_MENU&&w!=VK_LMENU&&w!=VK_RMENU))committed.reset();
   if(!foreground||!cybtype::enabled()||!eligible_key(w)||!ctx){if(!foreground||!ctx)word_stage(WordStage::SurfaceDenied);else if(!cybtype::enabled())word_stage(WordStage::PermissionDenied);pending_language=0;hide_suggestion();return S_OK;}
   if(w==VK_TAB&&(!popup.visible()||candidate.empty()||!same_context(ctx)||cybtype::lite_mode())){hide_suggestion();return S_OK;}
   const bool canUndoCommitted=undo_key(w)&&committed.ready()&&ctx==committed.ctx.Get();
   if((w==VK_BACK||w==VK_SPACE||w==VK_RETURN||undo_key(w))&&(!composition||!same_context(ctx))&&!canUndoCommitted)return S_OK;
   if(undo_key(w)&&undo_before.empty()&&!canUndoCommitted)return S_OK;
   // Decline a punctuation callback unless this exact ordinary RichEdit
   // composition can preserve it. Host handles unsupported characters
   // and all other surfaces; a later changed caret invalidates our range.
   if(w!=VK_SPACE&&w!=VK_BACK&&w!=VK_RETURN&&w!=VK_TAB&&!undo_key(w)){
     const wchar_t c=translated_character(w,l);
     if(!cybtype::plain_word(std::wstring(1,c))&&
        (!literal_punctuation(c)||!composition||!same_context(ctx)||!rich_edit_focus()||owned.size()>=MaxOwned))return S_OK;
   }
   // Read only focus metadata and a collapsed range; no text retrieval.
   *eaten=read_scope_allowed(ctx)?TRUE:FALSE;if(!*eaten){pending_language=0;committed.reset();sentence.reset();hide_suggestion();}return S_OK;
 }
 STDMETHODIMP OnKeyDown(ITfContext* ctx,WPARAM w,LPARAM l,BOOL* eaten)override{
   tick(KeyDown);word_stage(WordStage::EditCallback);if(!eaten)return E_POINTER;*eaten=FALSE;
   if(!admit_runtime())return S_OK;
   if(word_process())return S_OK;
   if(cybtype::word_metadata_busy)return S_OK;
   if(technical_passthrough(ctx,w))return S_OK;
   if(shift_key(w)){
     const auto scan=shift_scan(l);
     if(!scan||shift_modified(scan)||!shift_scope(ctx)){reset_shift();committed.reset();undo_before.clear();pending_language=0;return S_OK;}
     if(shift_context.Get()!=ctx||shift_focus!=GetFocus()){reset_shift();shift_context=ctx;shift_focus=GetFocus();}
     shift_taps.press(scan,GetTickCount64(),(static_cast<ULONG_PTR>(l)&(1ull<<30))!=0,false);
     return S_OK; // never consume a physical Shift press
   }
   reset_shift();
   if(!foreground||!ctx||!eligible_key(w))return S_OK;
   cancel_queued();
   bool handled=false;LANGID switch_after=0;HWND original_focus=GetFocus();CommittedUndo handoff,native_undo;
   // Any Word native-model query occurs before (not during) the TSF edit lock.
   const auto proof=proof_before_edit(ctx);
   // A synchronous edit session is required: refuse locks we cannot obtain now.
   const HRESULT editResult=sync_session(ctx,cid,TF_ES_READWRITE,[this,ctx,w,l,&handled,&switch_after,&handoff,&native_undo,&proof](TfEditCookie ec){return key(ctx,ec,w,l,handled,switch_after,handoff,native_undo,&proof);});
   if(FAILED(editResult))sentence.reset();
   // The fallback is outside the TSF lock, after the current normal scope
   // was positively verified in the edit callback. It only uses the
   // same control, recorded absolute caret and exact original word.
   if(native_undo.ready()&&undo_key(w)&&!handled&&restore_native(native_undo)){
     handled=true;switch_after=native_undo.source;cybtype::journal_record(cybtype::JournalKind::Undo);tick(NativeUndo);
   }
   *eaten=handled;
   if(handoff.ready()){
     committed=std::move(handoff);
     if(switch_after&&w==VK_SPACE&&foreground&&original_focus==GetFocus()&&manager)
       queue_transition(ctx,switch_after,original_focus,w,true);
   }else if(switch_after&&undo_key(w)&&foreground&&original_focus==GetFocus()&&manager){
     queue_transition(ctx,switch_after,original_focus,w,false);
   }else if(switch_after&&w==VK_RETURN&&foreground&&original_focus==GetFocus()&&manager&&
     read_scope_allowed(ctx)){
       AddRef();switch_on_commit(switch_after,original_focus);Release();
   }
   return S_OK;
 }
 STDMETHODIMP OnTestKeyUp(ITfContext* ctx,WPARAM w,LPARAM,BOOL* e)override{
   if(!e)return E_POINTER;*e=FALSE;
   if(!admit_runtime())return S_OK;
   if(cybtype::word_metadata_busy)return S_OK;
   if(shift_key(w)){
     if(shift_context.Get()==ctx&&shift_focus==GetFocus()&&shift_taps.pressed()&&shift_undo_available(ctx))*e=TRUE;
     else reset_shift();
     return S_OK;
   }
   *e=matching_release(ctx,w)?TRUE:FALSE;return S_OK;
 }
 STDMETHODIMP OnKeyUp(ITfContext* ctx,WPARAM w,LPARAM l,BOOL* e)override{
   if(!e)return E_POINTER;*e=FALSE;
   if(!admit_runtime())return S_OK;
   if(cybtype::word_metadata_busy)return S_OK;
   if(shift_key(w)){
     if(shift_context.Get()!=ctx||shift_focus!=GetFocus()||!shift_scope(ctx)){reset_shift();committed.reset();undo_before.clear();pending_language=0;return S_OK;}
     const auto scan=shift_scan(l);
     if(!shift_taps.release(scan,GetTickCount64(),!scan||shift_modified(scan)))return S_OK;
     reset_shift();
     // Same guarded undo path as F8, without injecting a key or consuming
     // either Shift event. A fresh scope/owned range is required there.
     if(!mod(VK_SHIFT)&&shift_scope(ctx)){
       AddRef();
       BOOL ignored=FALSE;OnKeyDown(ctx,VK_F8,0,&ignored);
       if(ignored&&matching_release(ctx,VK_F8))complete_transition(ctx);
       Release();
     }
     return S_OK;
   }
   if(matching_release(ctx,w)){*e=TRUE;complete_transition(ctx);}
   return S_OK;
 }
 STDMETHODIMP OnPreservedKey(ITfContext*,REFGUID,BOOL* e)override{if(!e)return E_POINTER;*e=FALSE;return S_OK;}
 STDMETHODIMP OnCompositionTerminated(TfEditCookie,ITfComposition* c)override{if(c==composition.Get())clear();return S_OK;}
};
class Factory final:public IClassFactory {
 std::atomic<ULONG> refs{1};
 public:
 Factory(){++objects;}~Factory(){--objects;}
 STDMETHODIMP QueryInterface(REFIID iid,void** p)override{if(!p)return E_POINTER;*p=nullptr;if(iid==IID_IUnknown||iid==IID_IClassFactory){*p=static_cast<IClassFactory*>(this);AddRef();return S_OK;}return E_NOINTERFACE;}
 STDMETHODIMP_(ULONG) AddRef()override{return ++refs;}
 STDMETHODIMP_(ULONG) Release()override{auto n=--refs;if(!n)delete this;return n;}
 STDMETHODIMP CreateInstance(IUnknown* outer,REFIID iid,void** p)override{if(!p)return E_POINTER;*p=nullptr;if(outer)return CLASS_E_NOAGGREGATION;auto* s=new(std::nothrow) Service();if(!s)return E_OUTOFMEMORY;HRESULT hr=s->QueryInterface(iid,p);s->Release();return hr;}
 STDMETHODIMP LockServer(BOOL lock)override{if(lock)++locks;else --locks;return S_OK;}
};
std::wstring clsid_path(){
 wchar_t id[64]{};StringFromGUID2(CLSID_CybType,id,64);return std::wstring(L"Software\\Classes\\CLSID\\")+id;
}
HRESULT remove_com(){auto p=clsid_path();LONG rc=RegDeleteTreeW(HKEY_LOCAL_MACHINE,p.c_str());return rc==ERROR_SUCCESS||rc==ERROR_FILE_NOT_FOUND?S_OK:HRESULT_FROM_WIN32(rc);}
HRESULT set_value(HKEY key,const wchar_t* name,const wchar_t* value){
 LONG rc=RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value),static_cast<DWORD>((wcslen(value)+1)*sizeof(wchar_t)));return HRESULT_FROM_WIN32(rc);
}
bool registration_owned(){
 auto p=clsid_path()+L"\\InprocServer32";
 wchar_t path[MAX_PATH]{};DWORD bytes=sizeof(path),type=0;
 if(RegGetValueW(HKEY_LOCAL_MACHINE,p.c_str(),nullptr,RRF_RT_REG_SZ|RRF_ZEROONFAILURE,&type,path,&bytes)!=ERROR_SUCCESS||bytes<sizeof(wchar_t)||bytes>sizeof(path))return false;
 auto self=full_module_path(module);return !self.empty()&&_wcsicmp(path,self.c_str())==0;
}
HRESULT register_com(bool& created){
 created=false;
 const auto p=clsid_path();HKEY key=nullptr;
 // The unified installer creates the other architecture's CLSID itself.
 // Claim only the current registry view; never touch an unrelated other view.
 // Shared TSF profile conflict is checked independently in register_profiles.
 HKEY existing=nullptr;
 for(HKEY root:{HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER}){
   LONG e=RegOpenKeyExW(root,p.c_str(),0,KEY_READ,&existing);
   if(e==ERROR_SUCCESS){RegCloseKey(existing);return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);}
   if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return HRESULT_FROM_WIN32(e);
 }
 DWORD disposition=0;
 LONG rc=RegCreateKeyExW(HKEY_LOCAL_MACHINE,p.c_str(),0,nullptr,0,KEY_WRITE,nullptr,&key,&disposition);
 if(rc!=ERROR_SUCCESS)return HRESULT_FROM_WIN32(rc);
 if(disposition!=REG_CREATED_NEW_KEY){RegCloseKey(key);return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);}
 created=true;
 auto self=full_module_path(module);
 HRESULT hr=self.empty()?E_FAIL:set_value(key,nullptr,L"CybType Text Service (Preview)");RegCloseKey(key);if(FAILED(hr))return hr;
 rc=RegCreateKeyExW(HKEY_LOCAL_MACHINE,(p+L"\\InprocServer32").c_str(),0,nullptr,0,KEY_WRITE,nullptr,&key,&disposition);
 if(rc!=ERROR_SUCCESS)return HRESULT_FROM_WIN32(rc);
 if(disposition!=REG_CREATED_NEW_KEY){RegCloseKey(key);created=false;return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);}
 hr=set_value(key,nullptr,self.c_str());
 if(SUCCEEDED(hr))hr=set_value(key,L"ThreadingModel",L"Apartment");
 RegCloseKey(key);return hr;
}
HRESULT register_profiles(){
 ComPtr<ITfInputProcessorProfiles> p;
 HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(p.GetAddressOf()));
 if(FAILED(hr))return hr;
 // Existing profile state may belong to a different manual preview.
 ComPtr<IEnumGUID> existing;hr=p->EnumInputProcessorInfo(existing.GetAddressOf());
 if(FAILED(hr)||!existing)return FAILED(hr)?hr:E_FAIL;
 GUID guid{};ULONG actual=0;
 while((hr=existing->Next(1,&guid,&actual))==S_OK&&actual==1)if(guid==CLSID_CybType)return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
 if(hr!=S_FALSE)return FAILED(hr)?hr:E_FAIL;
 hr=p->Register(CLSID_CybType);if(FAILED(hr))return hr;
 const wchar_t en[]=L"CybType English (Preview)",ru[]=L"CybType Russian (Preview)";
 hr=p->AddLanguageProfile(CLSID_CybType,LangEn,ProfileEn,en,static_cast<ULONG>(wcslen(en)),L"",0,0);
 if(SUCCEEDED(hr))hr=p->AddLanguageProfile(CLSID_CybType,LangRu,ProfileRu,ru,static_cast<ULONG>(wcslen(ru)),L"",0,0);
 ComPtr<ITfCategoryMgr> cm;
 if(SUCCEEDED(hr))hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(cm.GetAddressOf()));
 if(SUCCEEDED(hr))hr=cm->RegisterCategory(CLSID_CybType,GUID_TFCAT_TIP_KEYBOARD,CLSID_CybType);
 if(SUCCEEDED(hr))hr=p->EnableLanguageProfile(CLSID_CybType,LangEn,ProfileEn,TRUE);
 if(SUCCEEDED(hr))hr=p->EnableLanguageProfile(CLSID_CybType,LangRu,ProfileRu,TRUE);
 if(FAILED(hr)){if(cm)cm->UnregisterCategory(CLSID_CybType,GUID_TFCAT_TIP_KEYBOARD,CLSID_CybType);p->Unregister(CLSID_CybType);}
 // Do not change the default input source or automatically activate the TIP.
 return hr;
}
HRESULT unregister_profiles(){
 HRESULT result=S_OK;
 ComPtr<ITfCategoryMgr> cm;if(SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(cm.GetAddressOf()))))cm->UnregisterCategory(CLSID_CybType,GUID_TFCAT_TIP_KEYBOARD,CLSID_CybType);
 ComPtr<ITfInputProcessorProfiles> p;
 HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(p.GetAddressOf()));
 if(SUCCEEDED(hr))result=p->Unregister(CLSID_CybType);else result=hr;
 return result;
}
}
extern "C" BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){module=dll;DisableThreadLibraryCalls(dll);}return TRUE;}
STDAPI DllGetClassObject(REFCLSID cls,REFIID iid,void** out){
 if(!out)return E_POINTER;*out=nullptr;if(cls!=CLSID_CybType)return CLASS_E_CLASSNOTAVAILABLE;
 auto* f=new(std::nothrow) Factory();if(!f)return E_OUTOFMEMORY;auto hr=f->QueryInterface(iid,out);f->Release();return hr;
}
STDAPI DllCanUnloadNow(){return objects==0&&locks==0?S_OK:S_FALSE;}
STDAPI DllRegisterServer(){
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return init;
 bool created=false;HRESULT hr=register_com(created);
 if(SUCCEEDED(hr))hr=register_profiles();
 if(FAILED(hr)&&created&&registration_owned())remove_com();
 CoUninitialize();return hr;
}
STDAPI DllUnregisterServer(){
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return init;
 if(!registration_owned()){CoUninitialize();return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);}
 HRESULT hr=unregister_profiles();HRESULT reg=registration_owned()?remove_com():HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);CoUninitialize();return FAILED(hr)?hr:reg;
}

#ifdef CYBTYPE_TEST_DIAGNOSTICS
extern "C" __declspec(dllexport) unsigned WINAPI CybTypeSyntheticCounters(unsigned* out,unsigned capacity){
 if(!out||capacity<Count)return 0;
 for(unsigned i=0;i<Count;++i)out[i]=counters[i].load();
 return Count;
}
#endif
