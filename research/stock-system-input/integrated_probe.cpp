// Joint CI-only proof. The actual system hook accepts ONLY tagged synthetic
// controls in its own PID, not physical keys or other applications. No input
// physical-input buffer or arbitrary document capture. The Rust token can hold
// only bounded letters from this fixture's authenticated synthetic events.
// UIA metadata is requested off the hook thread.
#include "owned_uia.hpp"
#include "bridge.hpp"
#include <richedit.h>
#include <msctf.h>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <array>
namespace {
constexpr ULONG_PTR FixtureTag=0x43594254, ReplacementTag=0x43594252;
constexpr UINT Boundary=WM_APP+27;
constexpr UINT_PTR BeginTimer=1, PollTimer=2;
HWND root=nullptr,edit=nullptr,rich=nullptr,unknown=nullptr,masked=nullptr,readonly_field=nullptr;
HHOOK hook=nullptr;
HKL layout=nullptr;
ITfInputProcessorProfileMgr* stock_profiles=nullptr;
bool auto_stock=false, hold_switch=false;
unsigned stock_switches=0, switch_refused=0, switch_cancelled=0, observed_after_cancel=0, manual_reproofs=0;
LANGID undo_target=0;
void* gate=nullptr;
void* token=nullptr;
std::unique_ptr<cyb_lab_uia::Sampler> sampler;
std::optional<cyb_lab_uia::Sample> held;
std::uint64_t generation=0,pending_serial=0,pending_issued=0;
std::uint64_t pending_version=0,preflight_serial=0,preflight_issued=0,boundary_ms=0,fast_ms=0;
unsigned repairs=0,requests=0,rejected=0,cancelled=0,invalidated_results=0,fast_repairs=0,preflight_requests=0,undos=0;
HWND armed=nullptr;
std::wstring expected,undo_replacement;
struct OwnEdit {HWND field;HKL keyboard,original_keyboard;std::wstring before,after;ULONGLONG deadline;bool undo_action;LANGID target;unsigned pending_releases;};
struct SwitchIntent {OwnEdit edit;std::uint64_t epoch;ULONGLONG deadline;HKL target_hkl=nullptr;bool issued=false;};
bool activation_call=false,activation_context_changed=false;
std::optional<SwitchIntent> switch_intent;
std::optional<OwnEdit> verifying,last_edit;
// A historical synthetic own edit is NOT edit authority. If Windows emits
// an unknown callback DURING a completed layout request, the old gate and
// undo record are revoked. This separate, short-lived candidate can only
// be consumed by an explicit tagged F8 and a wholly NEW proof.
struct ManualCandidate {OwnEdit edit;std::uint64_t epoch;ULONGLONG expiry;};
std::optional<ManualCandidate> manual_candidate;
enum class FixtureContext : std::uint8_t { Word=0, Initial=1, Phrase=2 };
FixtureContext context=FixtureContext::Word;
bool joined=false;
bool enabled=false,waiting=false,settled=false,hold_result=false,undo_mode=false;
DWORD fixture_delay=0;
bool owns(HWND field){
 DWORD p=0;
 return field&&root&&GetForegroundWindow()==root&&GetFocus()==field&&
   GetWindowThreadProcessId(field,&p)==GetCurrentThreadId()&&p==GetCurrentProcessId()&&
   GetAncestor(field,GA_ROOT)==root&&IsWindowEnabled(field)&&IsWindowVisible(field);
}
bool native_ordinary(HWND field){
 if(!owns(field)||(field!=edit&&field!=rich&&field!=unknown))return false;
 const auto style=GetWindowLongPtrW(field,GWL_STYLE);
 return !(style&(ES_PASSWORD|ES_READONLY));
}
bool normal(HWND field){return native_ordinary(field)&&GetKeyboardLayout(0)==layout;}
WireFocus identity(HWND f){
 return {reinterpret_cast<UINT_PTR>(GetThreadDesktop(GetCurrentThreadId())),GetCurrentProcessId(),
   GetCurrentThreadId(),reinterpret_cast<UINT_PTR>(root),reinterpret_cast<UINT_PTR>(f),
   reinterpret_cast<UINT_PTR>(layout)};
}
void disarm(const char* cause="reset"){
 if(activation_call&&std::string_view(cause)!="hook-intervening-event")activation_context_changed=true;
 if(generation==UINT64_MAX)enabled=false;else ++generation;
 if(gate)lab_gate_invalidate(gate);
 if(token)lab_token_clear(token);
 if(switch_intent){++switch_cancelled;std::cerr<<"Stock transition cancelled: "<<cause<<" issued="<<switch_intent->issued<<"\n";if(switch_intent->issued)layout=GetKeyboardLayout(0);switch_intent.reset();}
 context=FixtureContext::Word;joined=false;
 armed=nullptr;expected.clear();undo_replacement.clear();undo_mode=false;undo_target=0;verifying.reset();last_edit.reset();manual_candidate.reset();
 waiting=false;settled=false;pending_serial=0;pending_issued=0;preflight_serial=0;preflight_issued=0;
}
void set_enabled(bool on){
 disarm();enabled=on;lab_gate_enable(gate,on?1:0);
}
bool caret_at_end(HWND field,size_t n);
bool arm(HWND field,FixtureContext mode=FixtureContext::Word){
 disarm();
 if(!enabled||!normal(field))return false;
 // Context modes apply only at a proven empty fixture, never an old prefix.
 // Unknown ordinary metadata still has to pass the normal UIA/Rust proof.
 if(mode!=FixtureContext::Word&&
    (GetWindowTextLengthW(field)!=0||!caret_at_end(field,0)))return false;
 context=mode;armed=field;lab_token_start(token);return true;
}
bool exact(HWND field,std::wstring_view value){
 // Only the three owned ordinary/ambiguous empty fixture controls can reach
 // this helper. The masked and readonly controls are never read.
 if(!normal(field)||value.size()>20||GetWindowTextLengthW(field)!=static_cast<int>(value.size()))return false;
 wchar_t b[21]{};
 return GetWindowTextW(field,b,21)==static_cast<int>(value.size())&&std::wstring_view(b)==value;
}
bool caret_at_end(HWND field,size_t n){
 if(!normal(field))return false;
 DWORD a=0,b=0;SendMessageW(field,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
 return a==n&&b==n;
}
// Optional metadata preflight while ordinary tagged fixture letters are
// still arriving. This is a field proof, not a document/word capture.
bool preflight(){
 if(waiting||!armed||!enabled||!normal(armed)||!sampler->idle())return false;
 preflight_issued=GetTickCount64();
 preflight_serial=lab_gate_refresh(gate,identity(armed),preflight_issued);
 if(!preflight_serial||!sampler->submit({armed,generation,armed==edit||armed==rich},preflight_issued)){
   disarm();return false;
 }
 ++preflight_requests;return true;
}
void apply_ready(bool fast){
 if(!waiting||!settled||!enabled||!normal(armed)){disarm();return;}
 const HWND field=armed;const auto before=expected;
 const auto started=boundary_ms;
 const auto n=static_cast<std::uint32_t>(before.size());
 if(!n||n>20||!lab_gate_plan(gate,identity(field),0,n,GetTickCount64())||
    !normal(field)||!exact(field,before)||!caret_at_end(field,n)){
   ++rejected;disarm();return;
 }
 std::array<std::uint16_t,20> input{},output{};
 const bool undo_action=undo_mode;
 LANGID target_lang=0;
 std::uint32_t m=0;
 if(undo_action){
   target_lang=undo_target;
   if(undo_replacement.empty()||undo_replacement.size()>output.size()){++rejected;disarm();return;}
   m=static_cast<std::uint32_t>(undo_replacement.size());
   for(std::uint32_t i=0;i<m;++i)output[i]=static_cast<std::uint16_t>(undo_replacement[i]);
 }else{
   for(std::uint32_t i=0;i<n;++i)input[i]=static_cast<std::uint16_t>(before[i]);
   m=lab_correct_fixture(input.data(),n,output.data(),static_cast<std::uint32_t>(output.size()),static_cast<std::uint8_t>(context),&target_lang);
   if(!m||m>output.size()){++rejected;disarm();return;}
 }
 const std::wstring after(output.begin(),output.begin()+m);
 // Only this known fixture may select and replace its exact complete token.
 if(!normal(field)||!exact(field,before)||!caret_at_end(field,n)){
   ++rejected;disarm();return;
 }
 SendMessageW(field,EM_SETSEL,0,static_cast<LPARAM>(n));
 DWORD a=0,b=0;SendMessageW(field,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
 const bool range=normal(field)&&exact(field,before)&&a==0&&b==n;
 if(!lab_gate_commit(gate,identity(field),0,n,GetTickCount64(),range?1:0)){
   // If still exactly our unchanged selection, restore the original caret.
   if(range)SendMessageW(field,EM_SETSEL,n,n);
   ++rejected;disarm();return;
 }
 std::vector<INPUT> batch;
 for(std::uint32_t i=0;i<m;++i){
   INPUT v{};v.type=INPUT_KEYBOARD;v.ki.wScan=output[i];v.ki.dwFlags=KEYEVENTF_UNICODE;v.ki.dwExtraInfo=ReplacementTag;
   batch.push_back(v);v.ki.dwFlags|=KEYEVENTF_KEYUP;batch.push_back(v);
 }
 disarm();
 if(!normal(field)||!exact(field,before))return;
 // A candidate is NOT an undo record until the actual tagged replacement
 // has arrived and exact content/caret have been independently confirmed.
 verifying=OwnEdit{field,layout,layout,before,after,GetTickCount64()+250,undo_action,auto_stock?target_lang:static_cast<LANGID>(0),m};
 if(SendInput(static_cast<UINT>(batch.size()),batch.data(),sizeof(INPUT))==batch.size()){
   if(!undo_action){++repairs;if(fast){++fast_repairs;fast_ms=GetTickCount64()-started;}}
 }else verifying.reset();

}
// A posted boundary settles before checking the range. If a valid proof
// already exists, no new UIA round trip is needed. Expiry is still enforced
// by Rust, and a pending refresh never prolongs a previous proof.
void begin(std::uint64_t version){
 if(version!=generation||!waiting||!enabled||!normal(armed)){disarm();return;}
 settled=true;
 if(lab_gate_ready(gate,identity(armed),GetTickCount64())){apply_ready(true);return;}
 if(preflight_serial)return; // existing asynchronous request; no key held
 pending_issued=GetTickCount64();
 pending_serial=lab_gate_begin(gate,identity(armed),pending_issued);
 if(!pending_serial||!sampler->submit({armed,generation,armed==edit||armed==rich},pending_issued,fixture_delay)){
   ++rejected;disarm();return;
 }
 ++requests;
}
void finish(const cyb_lab_uia::Sample& proof){
 if(!armed||proof.ticket.epoch!=generation||proof.ticket.field!=armed||!enabled||!normal(armed)){
   ++invalidated_results;return; // do not touch newer transaction
 }
 const bool positive=proof.result==cyb_lab_uia::Verdict::Allowed&&proof.ticket.fixture_ordinary;
 if(preflight_serial&&proof.started==preflight_issued){
   const auto serial=preflight_serial;preflight_serial=0;preflight_issued=0;
   const bool accepted=lab_gate_publish(gate,serial,positive?proven_facts:0,proof.finished)!=0;
   if(!accepted){++rejected;if(waiting)disarm();return;}
   if(waiting&&settled)apply_ready(false);
   return; // no correction before a tagged boundary
 }
 if(!waiting||!pending_serial||proof.started!=pending_issued){++invalidated_results;return;}
 if(!lab_gate_publish(gate,pending_serial,positive?proven_facts:0,proof.finished)){
   ++rejected;disarm();return;
 }
 apply_ready(false);
}
bool stock_language(ITfInputProcessorProfileMgr* profiles,LANGID lang);
HKL loaded_stock(ITfInputProcessorProfileMgr* profiles,LANGID lang);
bool valid_intent(const SwitchIntent& intent){
 const auto& v=intent.edit;
 return enabled&&auto_stock&&generation==intent.epoch&&
   GetTickCount64()<=intent.deadline&&
   normal(v.field)&&layout==v.keyboard&&exact(v.field,v.after)&&
   caret_at_end(v.field,v.after.size());
}
void refuse_switch(const char* stage){
 ++switch_refused;
 std::cerr<<"Stock transition refused: "<<stage<<"\n";
 if(switch_intent&&switch_intent->issued)layout=GetKeyboardLayout(0);
 switch_intent.reset();last_edit.reset();
}
// An optional fixture-only transition at the next UI timer tick. It never
// runs in the keyboard hook and never loads/registers a layout. Once the
// existing keyboard is activated, only poll verification: no second
// activation or further input is ever sent during this confirmation window.
void advance_switch(){
 if(!switch_intent)return;
 if(hold_switch&&!switch_intent->issued)return;
 auto intent=*switch_intent;
 if(!intent.issued){
   if(!valid_intent(intent)||!stock_profiles){refuse_switch("precondition");return;}
   const auto lang=intent.edit.target;
   const auto current=static_cast<LANGID>(LOWORD(reinterpret_cast<UINT_PTR>(layout)));
   if((lang!=0x0409&&lang!=0x0419)||lang==current||!stock_language(stock_profiles,current)){
     refuse_switch("current-profile");return;
   }
   const HKL target=loaded_stock(stock_profiles,lang);
   if(!target||target==layout||!valid_intent(intent)){refuse_switch("target-profile");return;}
   // No KLF_REORDER or process/session-wide flags. This changes only the
   // current UI thread's existing locale. Mark the call as issued first,
   // so a reentrant focus or input event invalidates the transaction.
   const auto old=layout;
   switch_intent->issued=true;switch_intent->target_hkl=target;
   switch_intent->deadline=GetTickCount64()+300; // verification only
   activation_context_changed=false;activation_call=true;
   const auto activated=ActivateKeyboardLayout(target,0);
   activation_call=false;
   std::cerr<<"Stock activation returned="<<(activated!=nullptr)<<" native-target="<<(GetKeyboardLayout(0)==target)<<" intent-live="<<(switch_intent.has_value())<<"\n";
   if(!switch_intent||generation!=intent.epoch){
     // An intervening callback DURING the OS call has already revoked the
     // intent and all undo/edit state. The completed OS call cannot be
     // unissued. Observe only its actual native and stock-profile result
     // on the still-owned fixture; never restart or restore the intent,
     // read text, or make another change in response to this event.
     layout=GetKeyboardLayout(0);
     if(activated==old&&layout==target&&native_ordinary(intent.edit.field)&&
        stock_language(stock_profiles,lang)){
       ++stock_switches;++observed_after_cancel;
       std::cout<<"OBSERVED: issued stock activation completed after revocation; no edit or undo permission restored.\n";
       // Do not infer the callback was harmless or restore the old gate.
       // Only in this owned fixture can a manual undo candidate be kept
       // from our previously confirmed synthetic edit. Require the exact
       // full output and caret once more after the completed switch.
       if(!intent.edit.undo_action&&!activation_context_changed&&enabled&&auto_stock&&
          generation!=UINT64_MAX&&exact(intent.edit.field,intent.edit.after)&&
          caret_at_end(intent.edit.field,intent.edit.after.size())){
         auto own=intent.edit;own.keyboard=target;
         manual_candidate=ManualCandidate{own,generation,GetTickCount64()+3000};
         std::cout<<"Quarantined own synthetic edit; only explicit tagged F8 may seek new proof.\n";
       }
     }else{
       ++switch_refused;
       std::cerr<<"Stock activation revoked before result could be verified.\n";
     }
     return;
   }
   if(!activated||activated!=old){refuse_switch("activate-result");return;}
   intent=*switch_intent;
 }
 // TSF may publish the active profile later than native ActivateKeyboardLayout
 // returns. This phase only observes the already issued operation; it does
 // not prolong permission to initiate any new switch or edit.
 if(generation!=intent.epoch||!enabled||!auto_stock||
    !native_ordinary(intent.edit.field)){
   refuse_switch("verification-context");return;
 }
 if(GetTickCount64()>intent.deadline){refuse_switch("verification-timeout");return;}
 const auto actual=GetKeyboardLayout(0);
 if(actual!=layout&&actual!=intent.target_hkl){refuse_switch("unexpected-keyboard");return;}
 if(actual!=intent.target_hkl||!stock_language(stock_profiles,intent.edit.target))return;
 const auto old=layout;layout=actual;
 if(!exact(intent.edit.field,intent.edit.after)||
    !caret_at_end(intent.edit.field,intent.edit.after.size())){
   refuse_switch("confirmed-range");return;
 }
 if(!intent.edit.undo_action){
   if(!last_edit||last_edit->field!=intent.edit.field||last_edit->keyboard!=old){
     refuse_switch("own-record");return;
   }
   last_edit->keyboard=actual; // original_keyboard remains the prior locale
 }
 switch_intent.reset();++stock_switches;
}

void verify_own_edit(){
 if(switch_intent)return;
 if(last_edit&&(!normal(last_edit->field)||last_edit->keyboard!=layout))last_edit.reset();
 if(!verifying)return;
 const auto& v=*verifying;
 if(!normal(v.field)||v.keyboard!=layout||GetTickCount64()>v.deadline){
   verifying.reset();return;
 }
 // Do not observe a confirmed edit or switch while any of our own tagged
 // replacement releases are still outstanding. This prevents a layout
 // call from racing the tail of the previous SendInput batch.
 if(v.pending_releases==0&&exact(v.field,v.after)&&caret_at_end(v.field,v.after.size())){
   if(v.undo_action)++undos;else last_edit=v;
   if(auto_stock&&v.target&&v.target!=LOWORD(reinterpret_cast<UINT_PTR>(layout))){
     switch_intent=SwitchIntent{v,generation,GetTickCount64()+150};
   }
   verifying.reset();
 }
}
bool request_undo(){
 const bool manual=manual_candidate.has_value();
 if(manual&&(manual_candidate->epoch!=generation||GetTickCount64()>manual_candidate->expiry)){
   disarm();return false;
 }
 const OwnEdit* record=manual?&manual_candidate->edit:(last_edit?&*last_edit:nullptr);
 if(!record||!enabled||!normal(record->field)||record->keyboard!=layout){disarm();return false;}
 // Consume before requesting proof. Failure, pause or a second F8 cannot
 // revive this record, and no new undo record is created for the undo.
 const auto own=*record;
 disarm();
 if(manual)++manual_reproofs;
 armed=own.field;expected=own.after;undo_replacement=own.before;
 if(auto_stock&&own.original_keyboard!=layout)undo_target=LOWORD(reinterpret_cast<UINT_PTR>(own.original_keyboard));
 undo_mode=true;waiting=true;settled=false;boundary_ms=GetTickCount64();
 if(!PostMessageW(root,Boundary,static_cast<WPARAM>(generation),0)){disarm();return false;}
 return true;
}
void poll(){
 if(!sampler)return;
 if(manual_candidate&&(!enabled||manual_candidate->epoch!=generation||
    GetTickCount64()>manual_candidate->expiry||!normal(manual_candidate->edit.field)))manual_candidate.reset();
 if(held&&!hold_result){const auto proof=*held;held.reset();finish(proof);}
 if(auto proof=sampler->poll()){
   if(hold_result&&waiting&&proof->ticket.epoch==generation&&proof->ticket.field==armed)held=*proof;
   else finish(*proof);
 }
 if(switch_intent)advance_switch();else verify_own_edit();
}
LRESULT CALLBACK low_level(int code,WPARAM event,LPARAM data){
 if(code==HC_ACTION&&activation_call&&!switch_intent){
   // A second event after revocation is not classified or buffered. It
   // invalidates even the historical manual candidate for this invocation.
   activation_context_changed=true;
   return CallNextHookEx(hook,code,event,data);
 }
 if(code==HC_ACTION&&switch_intent){
   // Only the correction's own tagged replacement tail may pass without
   // revoking the pending switch. No physical key code is inspected.
   if(!native_ordinary(switch_intent->edit.field)){disarm("hook-focus");return CallNextHookEx(hook,code,event,data);}
   const auto* key=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
   // All own replacement releases have already been observed; even a new
   // tagged event at this point invalidates a queued switch.
   if(key)disarm("hook-intervening-event");else disarm("hook-unknown-event");
   return CallNextHookEx(hook,code,event,data);
 }
 if(code==HC_ACTION&&armed){
   if(!normal(armed)){disarm();return CallNextHookEx(hook,code,event,data);}
   const auto* key=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
   // Ignore all untagged input. Do not inspect its key code or record it.
   if(!key||key->dwExtraInfo!=FixtureTag||!(key->flags&LLKHF_INJECTED)){
     if(waiting)++cancelled;
     disarm();return CallNextHookEx(hook,code,event,data);
   }
   if(waiting){++cancelled;disarm();return CallNextHookEx(hook,code,event,data);}
   if(event==WM_KEYDOWN){
     if(key->vkCode==VK_BACK){
       if(!lab_token_backspace(token))disarm();
     }else if(key->vkCode>='A'&&key->vkCode<='Z'){
       // Only the authenticated, tagged fixture event is translated.
       // Neutral modifier state is part of these known stock-layout tests;
       // do not inspect actual physical keyboard state. Flag 4 avoids
       // modifying Windows dead-key state.
       BYTE neutral[256]{};wchar_t unit[4]{};
       const auto scan=key->scanCode?key->scanCode:MapVirtualKeyExW(key->vkCode,MAPVK_VK_TO_VSC,layout);
       const int n=ToUnicodeEx(key->vkCode,scan,neutral,unit,4,4,layout);
       if(n!=1||!lab_token_push(token,static_cast<std::uint16_t>(unit[0])))disarm();
     }else if(key->vkCode!=VK_SPACE)disarm();
   }
   if(armed&&event==WM_KEYUP&&key->vkCode==VK_SPACE){
     // The opt-in two-piece lab fixture waits for one more word. This is
     // not a general production phrase detector. Only tagged spaces enter.
     if(context==FixtureContext::Phrase&&!joined){
       if(!lab_token_join(token))disarm();else joined=true;
       return CallNextHookEx(hook,code,event,data);
     }
     std::array<std::uint16_t,80> value{};
     const auto n=lab_token_finish(token,value.data(),static_cast<std::uint32_t>(value.size()));
     // Only short known synthetic fixtures may reach the exact-text check.
     if(!n||n>20){disarm();return CallNextHookEx(hook,code,event,data);}
     expected.assign(value.begin(),value.begin()+n);
     value.fill(0);
     waiting=true;settled=false;boundary_ms=GetTickCount64();
     if(!PostMessageW(root,Boundary,static_cast<WPARAM>(generation),0))disarm();
   }
 }else if(code==HC_ACTION&&(verifying||last_edit||manual_candidate)){
   const HWND owned=verifying?verifying->field:(last_edit?last_edit->field:manual_candidate->edit.field);
   if(!normal(owned)){disarm();return CallNextHookEx(hook,code,event,data);}
   const auto* key=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
   if(!key||!(key->flags&LLKHF_INJECTED)){disarm();return CallNextHookEx(hook,code,event,data);}
   if(verifying&&key->dwExtraInfo==ReplacementTag){
     if(event==WM_KEYUP||event==WM_SYSKEYUP){
       if(!verifying->pending_releases)disarm("unexpected-replacement-release");
       else --verifying->pending_releases;
     }
     return CallNextHookEx(hook,code,event,data);
   }
   // No untagged key code is inspected, and only the fixture's tagged F8
   // may request one already-confirmed undo. Neither event is swallowed.
   if((last_edit||manual_candidate)&&key->dwExtraInfo==FixtureTag&&key->vkCode==VK_F8){
     if(event==WM_KEYUP)request_undo();
   }else disarm();
 }
 // Never block a key, call COM, query text or wait in the hook.
 return CallNextHookEx(hook,code,event,data);
}
LRESULT CALLBACK wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 if(activation_call&&((m==WM_ACTIVATE&&LOWORD(p)==WA_INACTIVE)||
    (m==WM_COMMAND&&(HIWORD(p)==EN_KILLFOCUS||HIWORD(p)==EN_CHANGE))))activation_context_changed=true;
 if(m==Boundary){pending_version=static_cast<std::uint64_t>(p);SetTimer(w,BeginTimer,40,nullptr);return 0;}
 if(m==WM_TIMER&&p==BeginTimer){KillTimer(w,BeginTimer);begin(pending_version);return 0;}
 if(m==WM_TIMER&&p==PollTimer){poll();return 0;}
 if(m==WM_ACTIVATE&&LOWORD(p)==WA_INACTIVE&&(armed||verifying||last_edit||switch_intent||manual_candidate))disarm("window-deactivated");
 if(m==WM_COMMAND&&armed&&reinterpret_cast<HWND>(l)==armed&&
    (HIWORD(p)==EN_KILLFOCUS||(HIWORD(p)==EN_CHANGE&&pending_serial)))disarm();
 if(m==WM_COMMAND&&HIWORD(p)==EN_KILLFOCUS&&((last_edit&&reinterpret_cast<HWND>(l)==last_edit->field)||
    (verifying&&reinterpret_cast<HWND>(l)==verifying->field)||
    (switch_intent&&reinterpret_cast<HWND>(l)==switch_intent->edit.field)||
    (manual_candidate&&reinterpret_cast<HWND>(l)==manual_candidate->edit.field)))disarm("focus-killed");
 if(m==WM_COMMAND&&HIWORD(p)==EN_CHANGE&&((last_edit&&reinterpret_cast<HWND>(l)==last_edit->field)||
    (switch_intent&&reinterpret_cast<HWND>(l)==switch_intent->edit.field)||
    (manual_candidate&&reinterpret_cast<HWND>(l)==manual_candidate->edit.field)))disarm("field-change");
 if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(w,m,p,l);
}
void pump(DWORD ms){cyb_lab_uia::pump(ms);}
bool key(HWND field,WORD vk,ULONG_PTR tag){
 if(!owns(field)||GetKeyboardLayout(0)!=layout)return false;
 INPUT pair[2]{};pair[0].type=INPUT_KEYBOARD;pair[0].ki.wVk=vk;pair[0].ki.dwExtraInfo=tag;
 pair[1]=pair[0];pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
 pump(55);return owns(field)&&GetKeyboardLayout(0)==layout;
}
bool type_fixture(HWND field,std::string_view keys="ghbdtn ",DWORD settle=350,ULONG_PTR tag=FixtureTag){
 for(char ch:keys)if(!key(field,ch==' '?VK_SPACE:static_cast<WORD>(ch-'a'+'A'),tag))return false;
 if(settle)pump(settle);return true;
}
bool drain(){
 const auto end=GetTickCount64()+2000;
 while((waiting||verifying||switch_intent||!sampler->idle())&&GetTickCount64()<end){pump(10);poll();}
 return !waiting&&!verifying&&!switch_intent&&sampler->idle();
}
bool select(HWND field){disarm();if(!drain())return false;SetWindowTextW(field,L"");SetFocus(field);pump(100);return owns(field);}
bool in_flight(){
 const auto deadline=GetTickCount64()+125;
 while(!pending_serial&&waiting&&GetTickCount64()<deadline)pump(5);
 return waiting&&pending_serial&&!sampler->idle();
}
bool stock_language(ITfInputProcessorProfileMgr* profiles,LANGID lang){
 TF_INPUTPROCESSORPROFILE row{};
 const auto hkl=reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0));
 return hkl&&LOWORD(hkl)==lang&&HIWORD(hkl)==lang&&
   SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&row))&&
   row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&row.clsid==CLSID_NULL;
}
// An existing stock profile must be both enumerated and already loaded.
// This function performs no registration, enabling, loading or reordering.
HKL loaded_stock(ITfInputProcessorProfileMgr* profiles,LANGID lang){
 if(!profiles||(lang!=0x0409&&lang!=0x0419))return nullptr;
 std::array<HKL,64> loaded{};
 const int count=GetKeyboardLayoutList(static_cast<int>(loaded.size()),loaded.data());
 if(count<=0||count>=static_cast<int>(loaded.size()))return nullptr;
 ComPtr<IEnumTfInputProcessorProfiles> list;
 if(FAILED(profiles->EnumProfiles(lang,list.GetAddressOf()))||!list)return nullptr;
 TF_INPUTPROCESSORPROFILE row{};ULONG n=0;
 for(int i=0;i<256&&list->Next(1,&row,&n)==S_OK&&n==1;++i){
   const auto raw=reinterpret_cast<ULONG_PTR>(row.hkl);
   if(row.dwProfileType!=TF_PROFILETYPE_KEYBOARDLAYOUT||row.clsid!=CLSID_NULL||
      row.langid!=lang||LOWORD(raw)!=lang||HIWORD(raw)!=lang)continue;
   for(int j=0;j<count;++j)if(loaded[j]==row.hkl)return row.hkl;
 }
 return nullptr;
}
bool select_stock(ITfInputProcessorProfileMgr* profiles,LANGID lang){
 ComPtr<IEnumTfInputProcessorProfiles> list;
 if(FAILED(profiles->EnumProfiles(lang,list.GetAddressOf()))||!list)return false;
 TF_INPUTPROCESSORPROFILE row{};ULONG n=0;HKL hkl=nullptr;
 for(int i=0;i<256&&list->Next(1,&row,&n)==S_OK&&n==1;++i){
   const auto raw=reinterpret_cast<ULONG_PTR>(row.hkl);
   if(row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&LOWORD(raw)==lang&&HIWORD(raw)==lang){hkl=row.hkl;break;}
 }
 ComPtr<ITfInputProcessorProfiles> languages;LANGID current=0;
 if(FAILED(profiles->QueryInterface(IID_PPV_ARGS(languages.GetAddressOf())))||
    FAILED(languages->GetCurrentLanguage(&current))||
    (current!=lang&&FAILED(languages->ChangeCurrentLanguage(lang))))return false;
 if(!hkl||FAILED(profiles->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT,lang,CLSID_NULL,GUID_NULL,hkl,TF_IPPMF_FORSESSION)))return false;
 pump(350);layout=GetKeyboardLayout(0);return stock_language(profiles,lang);
}
}
int wmain(){
 if(!cyb_lab_uia::hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted CI only.\n";return 77;}
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
 HMODULE richedit=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!richedit)return 3;
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()))))return 4;
 stock_profiles=profiles.Get();
 WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=wnd;c.lpszClassName=L"CybTypeOwnedIntegratedLab";
 if(!RegisterClassW(&c))return 5;
 root=CreateWindowW(c.lpszClassName,L"CybType integrated synthetic fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,710,520,nullptr,nullptr,c.hInstance,nullptr);
 if(!root)return 6;
 auto make=[&](LPCWSTR name,DWORD style,int y){return CreateWindowExW(WS_EX_CLIENTEDGE,name,L"",WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,20,y,640,45,root,nullptr,c.hInstance,nullptr);};
 edit=make(L"EDIT",ES_AUTOHSCROLL,20);rich=make(L"RICHEDIT50W",ES_MULTILINE,80);unknown=make(L"EDIT",ES_AUTOHSCROLL,140);
 masked=make(L"EDIT",ES_PASSWORD,200);readonly_field=make(L"EDIT",ES_READONLY,260);
 if(!edit||!rich||!unknown||!masked||!readonly_field)return 7;
 cyb_lab_uia::root=root;cyb_lab_uia::owner_thread=GetCurrentThreadId();cyb_lab_uia::owner_process=GetCurrentProcessId();
 SendMessageW(rich,EM_SETEVENTMASK,0,ENM_CHANGE);
 ShowWindow(root,SW_SHOW);SetForegroundWindow(root);SetFocus(edit);pump(250);
 if(!owns(edit)||!select_stock(profiles.Get(),0x0409))return 8;
 sampler=std::make_unique<cyb_lab_uia::Sampler>();gate=lab_gate_new();token=lab_token_new();
 if(!gate||!token)return 9;
 SetTimer(root,PollTimer,10,nullptr);hook=SetWindowsHookExW(WH_KEYBOARD_LL,low_level,c.hInstance,0);
 if(!hook)return 9;
 int rc=0;set_enabled(true);
 // Positive EN in both native controls. A cold slow lookup must refuse;
 // one fresh explicit retry is allowed, never a lifetime extension.
 for(HWND field:{edit,rich}){
   bool corrected=false;
   for(int attempt=0;attempt<2&&!corrected;++attempt){
     const auto old=repairs;
     if(!select(field)||!arm(field)||!type_fixture(field)||!drain()){rc=10;break;}
     corrected=exact(field,L"привет ")&&caret_at_end(field,7)&&repairs==old+1;
     if(!corrected&&(!exact(field,L"ghbdtn ")||repairs!=old)){rc=11;break;}
   }
   if(rc||!corrected||!stock_language(profiles.Get(),0x0409)){if(!rc)rc=12;break;}
 }
 if(!rc&&repairs!=2)rc=13;
 if(!rc){
   const auto old=requests;
   if(!select(masked)||arm(masked)||requests!=old||!select(readonly_field)||arm(readonly_field)||requests!=old)rc=14;
 }
 if(!rc){
   const auto old=requests;
   if(!select(unknown)||!arm(unknown)||!type_fixture(unknown)||!drain()||
      !exact(unknown,L"ghbdtn ")||repairs!=2||requests!=old+1)rc=15;
 }
 if(!rc){
   fixture_delay=140;const auto old=cancelled;
   // Deterministic delayed worker; continued tagged input is never held.
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0)||!in_flight()||
      !key(edit,'X',FixtureTag)||!drain()||!exact(edit,L"ghbdtn x")||repairs!=2||cancelled!=old+1)rc=16;
   fixture_delay=0;
 }
 if(!rc){
   fixture_delay=140;const auto old=invalidated_results;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0)||!in_flight())rc=17;
   if(!rc){SetFocus(rich);SetFocus(edit);pump(400);
     if(!drain()||!exact(edit,L"ghbdtn ")||repairs!=2||invalidated_results<=old)rc=18;}
   fixture_delay=0;
 }
 if(!rc){
   fixture_delay=140;const auto old=invalidated_results;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0)||!in_flight())rc=19;
   if(!rc){set_enabled(false);set_enabled(true);pump(400);
     if(!drain()||!exact(edit,L"ghbdtn ")||repairs!=2||invalidated_results<=old)rc=20;}
   fixture_delay=0;
 }
 if(!rc){
   // Hold completion without blocking a single key. The 150ms proof age
   // must be enforced by Rust, even after a valid bounded UIA request.
   hold_result=true;const auto old=rejected;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0))rc=21;
   const auto deadline=GetTickCount64()+1000;
   while(!rc&&!held&&GetTickCount64()<deadline)pump(10);
   if(!rc&&(!held||held->result!=cyb_lab_uia::Verdict::Allowed))rc=22;
   if(!rc){pump(170);hold_result=false;poll();if(!drain()||!exact(edit,L"ghbdtn ")||repairs!=2||rejected!=old+1)rc=23;}
   hold_result=false;held.reset();disarm();
 }
 if(!rc){
   const auto old=requests;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",350,0)||!drain()||!exact(edit,L"ghbdtn ")||repairs!=2||requests!=old)rc=24;
 }
 if(!rc){
   if(!select_stock(profiles.Get(),0x0419))rc=25;
   else{
     bool corrected=false;
     for(int attempt=0;attempt<2&&!corrected;++attempt){
       const auto old=repairs;
       if(!select(rich)||!arm(rich)||!type_fixture(rich,"hello ")||!drain()){rc=26;break;}
       corrected=exact(rich,L"hello ")&&caret_at_end(rich,6)&&repairs==old+1;
       if(!corrected&&(!exact(rich,L"руддщ ")||repairs!=old)){rc=27;break;}
     }
     if(!rc&&(!corrected||repairs!=3||!stock_language(profiles.Get(),0x0419)))rc=28;
   }
 }
 if(!rc&&!select_stock(profiles.Get(),0x0409))rc=29;
 if(!rc){
   const auto old=requests, old_fast=fast_repairs, old_repairs=repairs;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdt",0)||!preflight()||
      !key(edit,'N',FixtureTag))rc=30;
   const auto deadline=GetTickCount64()+600;
   while(!rc&&preflight_serial&&GetTickCount64()<deadline)pump(5);
   if(!rc&&(!armed||!lab_gate_ready(gate,identity(edit),GetTickCount64())||!exact(edit,L"ghbdtn")))rc=31;
   if(!rc&&(!key(edit,VK_SPACE,FixtureTag)||!drain()||!exact(edit,L"привет ")||
      !caret_at_end(edit,7)||repairs!=old_repairs+1||fast_repairs!=old_fast+1||
      requests!=old||fast_ms>150))rc=32;
   if(!rc)std::cout<<"PASS: proof preflight while continuing synthetic typing; boundary replacement in "<<fast_ms<<"ms with no new UIA query.\n";
 }
 if(!rc){
   const auto old=requests, old_fast=fast_repairs;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn",0)||!preflight())rc=33;
   const auto deadline=GetTickCount64()+600;
   while(!rc&&preflight_serial&&GetTickCount64()<deadline)pump(5);
   if(!rc&&!lab_gate_ready(gate,identity(edit),GetTickCount64()))rc=34;
   pump(170);
   if(!rc&&(lab_gate_ready(gate,identity(edit),GetTickCount64())||!key(edit,VK_SPACE,FixtureTag)||
      !drain()||requests!=old+1||fast_repairs!=old_fast||
      (!exact(edit,L"привет ")&&!exact(edit,L"ghbdtn "))))rc=35;
   if(!rc)std::cout<<"PASS: expired preflight was refused; a fresh asynchronous boundary query was required.\n";
 }

 if(!rc){
   const auto old=repairs;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||
      !exact(edit,L"receive ")||repairs!=old+1)rc=36;
   if(!rc)std::cout<<"PASS: English typo word derived from delivered synthetic stock keys.\n";
 }
 if(!rc){
   const auto old=repairs;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbx",0)||!key(edit,VK_BACK,FixtureTag)||
      !type_fixture(edit,"dtn ")||!drain()||!exact(edit,L"привет ")||repairs!=old+1)rc=37;
   if(!rc)std::cout<<"PASS: actual delivered backspace changed the bounded Rust token before correction.\n";
 }
 if(!rc){
   const auto old=repairs;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"abcdef ")||!drain()||
      !exact(edit,L"abcdef ")||repairs!=old)rc=38;
 }
 if(!rc){
   const auto old=requests;
   const std::string long_fixture(81,'a');
   if(!select(edit)||!arm(edit)||!type_fixture(edit,long_fixture,0)||!key(edit,VK_SPACE,FixtureTag)||
      !drain()||requests!=old||GetWindowTextLengthW(edit)!=82||!caret_at_end(edit,82))rc=39;
   if(!rc)std::cout<<"PASS: token overflow refused without blocking delivered synthetic keys.\n";
 }
 if(!rc){
   if(!select_stock(profiles.Get(),0x0419))rc=40;
   else{
     const auto old=repairs;
     if(!select(rich)||!arm(rich)||!type_fixture(rich,"ghtdtn ")||!drain()||!exact(rich,L"привет ")||
        !select(rich)||!arm(rich)||!type_fixture(rich,"ptktysq ")||!drain()||!exact(rich,L"зелёный ")||
        repairs!=old+2)rc=41;
     if(!rc)std::cout<<"PASS: Russian typo and yo restoration derived from delivered synthetic stock keys.\n";
   }
 }
 if(!rc&&!select_stock(profiles.Get(),0x0409))rc=42;
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||
      !exact(edit,L"receive ")||!last_edit||!key(edit,VK_F8,FixtureTag)||!drain()||
      !exact(edit,L"recieve ")||!caret_at_end(edit,8)||undos!=old+1||last_edit)rc=43;
   if(!rc&&(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"recieve ")||undos!=old+1))rc=44;
   if(!rc)std::cout<<"PASS: one actual tagged F8 undid a confirmed own edit; repeat F8 was refused.\n";
 }
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||!last_edit)rc=45;
   if(!rc){SendMessageW(edit,EM_SETSEL,0,0);
     if(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"receive ")||undos!=old||last_edit)rc=46;}
 }
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||!last_edit)rc=47;
   if(!rc){SetWindowTextW(edit,L"changed ");SetFocus(edit);pump(80);
     if(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"changed ")||undos!=old)rc=48;}
 }
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||!last_edit)rc=49;
   if(!rc){SetFocus(rich);SetFocus(edit);pump(80);
     if(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"receive ")||undos!=old)rc=50;}
 }
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"recieve ")||!drain()||!last_edit)rc=51;
   if(!rc){set_enabled(false);set_enabled(true);
     if(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"receive ")||undos!=old)rc=52;}
   if(!rc)std::cout<<"PASS: undo refused after moved caret, changed range, focus ABA and pause.\n";
 }


 // Separate opt-in lab mode: use only the two pre-existing stock profiles.
 // No production activation, no additional input profile.
 if(!rc){
   auto_stock=true;const auto old=stock_switches, old_undo=undos;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ")||!drain()||
      !exact(edit,L"привет ")||!stock_language(profiles.Get(),0x0419)||
      stock_switches!=old+1||(!last_edit&&!manual_candidate))rc=53;
   if(!rc&&(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"ghbdtn ")||
      !stock_language(profiles.Get(),0x0409)||stock_switches!=old+2||undos!=old_undo+1))rc=54;
   if(!rc)std::cout<<"PASS: confirmed English-to-Russian correction switched stock keyboard; F8 restored English and original token.\n";
 }
 if(!rc){
   if(!select_stock(profiles.Get(),0x0419))rc=55;
   const auto old=stock_switches, old_undo=undos;
   if(!rc&&(!select(rich)||!arm(rich)||!type_fixture(rich,"hello ")||!drain()||
      !exact(rich,L"hello ")||!stock_language(profiles.Get(),0x0409)||
      stock_switches!=old+1||(!last_edit&&!manual_candidate)))rc=56;
   if(!rc&&(!key(rich,VK_F8,FixtureTag)||!drain()||!exact(rich,L"руддщ ")||
      !stock_language(profiles.Get(),0x0419)||stock_switches!=old+2||undos!=old_undo+1))rc=57;
   if(!rc)std::cout<<"PASS: confirmed Russian-to-English correction switched stock keyboard; F8 restored Russian and original token.\n";
 }
 if(!rc){
   const auto old=stock_switches;
   if(!select(rich)||!arm(rich)||!type_fixture(rich,"ghtdtn ")||!drain()||
      !exact(rich,L"привет ")||!stock_language(profiles.Get(),0x0419)||stock_switches!=old)rc=58;
   if(!rc&&(!select_stock(profiles.Get(),0x0409)||!select(edit)||!arm(edit)||
      !type_fixture(edit,"recieve ")||!drain()||!exact(edit,L"receive ")||
      !stock_language(profiles.Get(),0x0409)||stock_switches!=old))rc=59;
   if(!rc)std::cout<<"PASS: same-alphabet English and Russian typo repairs did not switch stock layouts.\n";
 }
 if(!rc){
   // Deterministic queued transition: continue synthetic input after the
   // confirmed correction but before activation. It must revoke intent.
   const auto old=stock_switches, old_cancel=switch_cancelled;
   hold_switch=true;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0))rc=60;
   const auto stop=GetTickCount64()+1000;
   while(!rc&&!switch_intent&&GetTickCount64()<stop)pump(5);
   if(!rc&&(!switch_intent||!exact(edit,L"привет ")||!stock_language(profiles.Get(),0x0409)))rc=61;
   if(!rc&&!key(edit,'X',FixtureTag))rc=62;
   hold_switch=false;
   if(!rc&&(!drain()||!exact(edit,L"привет x")||!stock_language(profiles.Get(),0x0409)||
       switch_intent||stock_switches!=old||switch_cancelled<=old_cancel))rc=63;
   if(!rc)std::cout<<"PASS: continued tagged input cancelled the queued stock layout transition.\n";
 }
 if(!rc){
   const auto old=stock_switches, old_cancel=switch_cancelled;
   hold_switch=true;
   if(!select(edit)||!arm(edit)||!type_fixture(edit,"ghbdtn ",0))rc=64;
   const auto stop=GetTickCount64()+1000;
   while(!rc&&!switch_intent&&GetTickCount64()<stop)pump(5);
   if(!rc&&!switch_intent)rc=65;
   if(!rc){set_enabled(false);set_enabled(true);}
   hold_switch=false;
   if(!rc&&(!drain()||!exact(edit,L"привет ")||!stock_language(profiles.Get(),0x0409)||
       switch_intent||stock_switches!=old||switch_cancelled<=old_cancel))rc=66;
   if(!rc)std::cout<<"PASS: pause cancelled the queued stock layout transition.\n";
 }
 if(!rc){
   const auto old=stock_switches;
   if(!select(unknown)||!arm(unknown)||!type_fixture(unknown)||!drain()||
      !exact(unknown,L"ghbdtn ")||!stock_language(profiles.Get(),0x0409)||stock_switches!=old)rc=67;
 }
 if(!rc){
   // A subsequent tagged key must discard any confirmed or quarantined
   // own edit, even if an explicit F8 follows later.
   if(!select_stock(profiles.Get(),0x0419))rc=68;
   const auto old=stock_switches, old_undo=undos;
   if(!rc&&(!select(rich)||!arm(rich)||!type_fixture(rich,"hello ")||!drain()||
      !exact(rich,L"hello ")||!stock_language(profiles.Get(),0x0409)||stock_switches!=old+1))rc=69;
   if(!rc&&(!key(rich,'X',FixtureTag)||!key(rich,VK_F8,FixtureTag)||!drain()||
      !exact(rich,L"hello x")||undos!=old_undo||last_edit||manual_candidate))rc=70;
   if(!rc)std::cout<<"PASS: post-switch input discarded the own-edit record; F8 did not revive it.\n";
 }
 if(!rc&&(!stock_language(profiles.Get(),0x0409)||stock_switches!=5||switch_refused!=0))rc=71;
 if(!rc&&observed_after_cancel&&manual_reproofs)std::cout<<"PASS: explicit F8 requested a new proof for a quarantined synthetic edit after stock activation.\n";
 // Context is explicit only in this CI-owned empty fixture. The expected
 // pre-change text is independently derived from the tagged input model.
 auto context_case=[&](HWND field,FixtureContext mode,std::string_view keys,
                       std::wstring_view raw,std::wstring_view corrected)->bool{
   const auto old=repairs,old_undo=undos,old_switches=stock_switches;
   if(!select(field)||!arm(field,mode)||!type_fixture(field,keys)||!drain()||
      !exact(field,corrected)||!caret_at_end(field,corrected.size())||
      repairs!=old+1||stock_switches!=old_switches||!last_edit)return false;
   if(!key(field,VK_F8,FixtureTag)||!drain()||!exact(field,raw)||
      !caret_at_end(field,raw.size())||undos!=old_undo+1||last_edit)return false;
   return key(field,VK_F8,FixtureTag)&&drain()&&exact(field,raw)&&
      caret_at_end(field,raw.size())&&undos==old_undo+1&&stock_switches==old_switches;
 };
 if(!rc){
   if(!context_case(edit,FixtureContext::Initial,"hello ",L"hello ",L"Hello ")||
      !context_case(rich,FixtureContext::Phrase,"keybo ard ",L"keybo ard ",L"keyboard "))rc=72;
   if(!rc)std::cout<<"PASS: confirmed empty English field initial capitalization and split repair; exact F8 length/caret restoration.\n";
 }
 if(!rc&&!select_stock(profiles.Get(),0x0419))rc=73;
 if(!rc){
   if(!context_case(rich,FixtureContext::Initial,"ghbdtn ",L"привет ",L"Привет ")||
      !context_case(edit,FixtureContext::Phrase,"plhf dcndeqnt ",L"здра вствуйте ",L"здравствуйте ")||
      !context_case(rich,FixtureContext::Phrase,"cghjcbk ult ",L"спросил где ",L"спросил, где ")||
      !context_case(edit,FixtureContext::Phrase,"ghbdtn rjkktub ",L"привет коллеги ",L"привет, коллеги "))rc=74;
   if(!rc)std::cout<<"PASS: Russian initial capitalization, split repair and two exact comma expansions; F8 restored all original lengths.\n";
 }
 if(!rc){
   const auto old=repairs,old_undo=undos;
   if(!select(edit)||!arm(edit,FixtureContext::Phrase)||!type_fixture(edit,"gjnjve xnj ")||!drain()||
      !exact(edit,L"потому что ")||repairs!=old||last_edit)rc=75;
   if(!rc&&(!select(unknown)||!arm(unknown,FixtureContext::Phrase)||!type_fixture(unknown,"cghjcbk ult ")||
      !drain()||!exact(unknown,L"спросил где ")||repairs!=old||undos!=old_undo))rc=76;
   if(!rc&&(!select(masked)||arm(masked,FixtureContext::Initial)||
      !select(readonly_field)||arm(readonly_field,FixtureContext::Phrase)))rc=77;
   if(!rc)std::cout<<"PASS: unchanged contextual phrase, unknown UIA metadata, protected and readonly fields remained untouched.\n";
 }
 if(!rc){
   const auto old=repairs;
   if(!select(edit))rc=78;
   if(!rc){
     SetWindowTextW(edit,L"old ");SendMessageW(edit,EM_SETSEL,4,4);
     if(arm(edit,FixtureContext::Initial)||arm(edit,FixtureContext::Phrase)||
        !exact(edit,L"old ")||!caret_at_end(edit,4)||repairs!=old)rc=79;
   }
   if(!rc)std::cout<<"PASS: nonempty base explicitly denied initial and phrase context; no prior document context acquired.\n";
 }
 if(!rc){
   const auto old=repairs;
   fixture_delay=140;
   if(!select(edit)||!arm(edit,FixtureContext::Phrase)||!type_fixture(edit,"cghjcbk ult ",0)||!in_flight())rc=80;
   if(!rc){set_enabled(false);set_enabled(true);pump(400);
     if(!drain()||!exact(edit,L"спросил где ")||repairs!=old||last_edit)rc=81;}
   fixture_delay=0;
   if(!rc)std::cout<<"PASS: pause during contextual proof prevented variable-length edit.\n";
 }
 if(!rc){
   const auto old=undos;
   if(!select(edit)||!arm(edit,FixtureContext::Phrase)||!type_fixture(edit,"cghjcbk ult ")||!drain()||
      !exact(edit,L"спросил, где ")||!last_edit)rc=82;
   if(!rc){SendMessageW(edit,EM_SETSEL,0,0);
     if(!key(edit,VK_F8,FixtureTag)||!drain()||!exact(edit,L"спросил, где ")||undos!=old||last_edit)rc=83;}
   if(!rc)std::cout<<"PASS: variable-length undo refused after caret moved.\n";
 }
 if(!rc&&!select_stock(profiles.Get(),0x0409))rc=84;
 if(!rc){
   const auto old=repairs;
   for(const auto word:{"const ","unknownword "}) {
     if(!select(edit)||!arm(edit,FixtureContext::Initial)||!type_fixture(edit,word)||!drain()||repairs!=old||last_edit||
        !exact(edit,std::wstring(word,word+std::char_traits<char>::length(word)))){rc=85;break;}
   }
   if(!rc)std::cout<<"PASS: code starter and unknown first word left literal.\n";
 }
 auto_stock=false;hold_switch=false;
 set_enabled(false);KillTimer(root,PollTimer);KillTimer(root,BeginTimer);
 UnhookWindowsHookEx(hook);hook=nullptr;
 sampler.reset();lab_token_free(token);token=nullptr;lab_gate_free(gate);gate=nullptr;DestroyWindow(root);stock_profiles=nullptr;profiles.Reset();FreeLibrary(richedit);CoUninitialize();
 if(rc){std::cerr<<"FAIL: integrated fixture stage "<<rc<<" requests="<<requests<<" repairs="<<repairs<<" rejected="<<rejected<<" cancelled="<<cancelled<<" undos="<<undos<<" switches="<<stock_switches<<" switch_refused="<<switch_refused<<" switch_cancelled="<<switch_cancelled<<" observed_after_cancel="<<observed_after_cancel<<" manual_reproofs="<<manual_reproofs<<" invalidated="<<invalidated_results<<"\n";return rc;}
 std::cout<<"PASS: actual integrated tagged stock RU/EN, asynchronous metadata and original Rust gate+correction; ordinary Edit/RichEdit repaired, ambiguous/protected/readonly/untagged/continued/focus-ABA/paused/expired cases refused. Bounded tagged-only words, varied typos, backspace, one-shot undo and opt-in stock keyboard transitions verified; no physical input buffered.\n";
 return 0;
}
