#include "owned_uia.hpp"
using namespace cyb_lab_uia;
namespace {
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
