// CI-only transport experiment. Never accepts untagged input or a window
// outside this fixture. Does not read the user's keyboard stream.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <richedit.h>
#include <msctf.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>
#include "../../windows/rules.hpp"
using Microsoft::WRL::ComPtr;
namespace {
constexpr ULONG_PTR FixtureTag=0x43594254, ReplacementTag=0x43594252;
constexpr UINT Boundary=WM_APP+27;
constexpr UINT_PTR ApplyTimer=1;
unsigned pending_version=0;
HWND root=nullptr, edit=nullptr, rich=nullptr, masked=nullptr;
HHOOK hook=nullptr;
unsigned generation=0, boundaries=0, repairs=0;
HWND armed=nullptr;
HKL layout=nullptr;
std::wstring expected;
bool enabled=false;
bool hosted(){
 wchar_t a[32]{},b[64]{};
 return GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)&&_wcsicmp(a,L"true")==0&&
   GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)&&_wcsicmp(b,L"github-hosted")==0;
}
bool owns(HWND field){
 DWORD p=0;
 return field&&root&&GetForegroundWindow()==root&&GetFocus()==field&&
   GetWindowThreadProcessId(field,&p)==GetCurrentThreadId()&&p==GetCurrentProcessId()&&
   GetAncestor(field,GA_ROOT)==root&&IsWindowEnabled(field)&&IsWindowVisible(field);
}
bool normal(HWND field){
 if(!owns(field)||(field!=edit&&field!=rich))return false;
 const auto style=GetWindowLongPtrW(field,GWL_STYLE);
 if(style&(ES_PASSWORD|ES_READONLY))return false;
 return GetKeyboardLayout(0)==layout;
}
void disarm(){++generation;armed=nullptr;expected.clear();}
bool arm(HWND field,std::wstring_view literal){
 disarm();if(!enabled||!normal(field)||literal.empty()||literal.size()>20)return false;
 armed=field;expected=literal;return true;
}
bool exact(HWND field,std::wstring_view value){
 if(!owns(field)||value.size()>20||GetWindowTextLengthW(field)!=static_cast<int>(value.size()))return false;
 wchar_t b[21]{};
 return GetWindowTextW(field,b,21)==static_cast<int>(value.size())&&std::wstring_view(b)==value;
}
bool caret_at_end(HWND field,size_t n){
 DWORD a=0,b=0;
 SendMessageW(field,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
 return a==n&&b==n;
}
// Test fixture replacement only: exact known whole short synthetic field,
// exact collapsed caret and focus, and owned editable non-password control.
bool apply(unsigned version){
 const HWND field=armed;const auto before=expected;
 if(version!=generation||!enabled||!normal(field)||!exact(field,before)||!caret_at_end(field,before.size())){
   disarm();return false;
 }
 auto correction=cybtype::correct_word_boundary(before,cybtype::Mode::Lite);
 if(correction.text==before||correction.text.size()!=before.size()||correction.text.size()>20||
    correction.text.empty()||correction.text.back()!=L' '){disarm();return false;}
 // No processing inside the hook; recheck ownership once more here.
 if(!normal(field)||!exact(field,before)||!caret_at_end(field,before.size())){disarm();return false;}
 const auto n=before.size();
 SendMessageW(field,EM_SETSEL,0,static_cast<LPARAM>(n));
 DWORD a=0,b=0;SendMessageW(field,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
 if(!normal(field)||a!=0||b!=n){disarm();return false;}
 std::vector<INPUT> batch;
 for(size_t i=0;i<n;++i){
   INPUT v{};v.type=INPUT_KEYBOARD;v.ki.wScan=correction.text[i];v.ki.dwFlags=KEYEVENTF_UNICODE;v.ki.dwExtraInfo=ReplacementTag;
   batch.push_back(v);v.ki.dwFlags|=KEYEVENTF_KEYUP;batch.push_back(v);
 }
 disarm();
 if(!normal(field))return false;
 if(SendInput(static_cast<UINT>(batch.size()),batch.data(),sizeof(INPUT))!=batch.size())return false;
 ++repairs;return true;
}
LRESULT CALLBACK low_level(int code,WPARAM event,LPARAM data){
 // Before examining key data, require the owned foreground fixture. Never
 // read or act on other processes' events. Only tagged synthetic events
 // from this test may signal its predeclared boundary; actual keys ignored.
 if(code==HC_ACTION&&armed){
   if(!normal(armed)){disarm();return CallNextHookEx(hook,code,event,data);}
   const auto* key=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
   if(!key||key->dwExtraInfo!=FixtureTag||!(key->flags&LLKHF_INJECTED)){
     disarm();return CallNextHookEx(hook,code,event,data);
   }
   if(event==WM_KEYUP&&key->vkCode==VK_SPACE){
     ++boundaries;PostMessageW(root,Boundary,generation,0);
   }
 }
 return CallNextHookEx(hook,code,event,data);
}
LRESULT CALLBACK wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 if(m==Boundary){pending_version=static_cast<unsigned>(p);SetTimer(w,ApplyTimer,40,nullptr);return 0;}
 if(m==WM_TIMER&&p==ApplyTimer){KillTimer(w,ApplyTimer);apply(pending_version);return 0;}
 if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(w,m,p,l);
}
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG m{};
 while(GetTickCount64()<end){
   while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
   Sleep(5);
 }
}
bool key(HWND field,WORD vk,ULONG_PTR tag){
 if(!owns(field)||GetKeyboardLayout(0)!=layout)return false;
 INPUT pair[2]{};pair[0].type=INPUT_KEYBOARD;pair[0].ki.wVk=vk;pair[0].ki.dwExtraInfo=tag;
 pair[1]=pair[0];pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
 if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
 pump(55);return owns(field)&&GetKeyboardLayout(0)==layout;
}
bool type_fixture(HWND field,ULONG_PTR tag,std::string_view keys="ghbdtn "){
 for(char ch:keys)if(!key(field,ch==' '?VK_SPACE:static_cast<WORD>(ch-'a'+'A'),tag))return false;
 pump(350);return true;
}
bool select(HWND field){disarm();SetWindowTextW(field,L"");SetFocus(field);pump(100);return owns(field);}
bool stock_language(ITfInputProcessorProfileMgr* profiles,LANGID lang){
 TF_INPUTPROCESSORPROFILE row{};
 const auto hkl=reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0));
 return hkl&&LOWORD(hkl)==lang&&HIWORD(hkl)==lang&&
   SUCCEEDED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&row))&&
   row.dwProfileType==TF_PROFILETYPE_KEYBOARDLAYOUT&&row.clsid==CLSID_NULL;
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
 if(!hosted()){std::cerr<<"REFUSED: disposable GitHub-hosted fixture only.\n";return 77;}
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
 HMODULE richedit=LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!richedit)return 3;
 ComPtr<ITfInputProcessorProfileMgr> profiles;
 if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()))))return 4;
 WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=wnd;c.lpszClassName=L"CybTypeOwnedStockTransportLab";
 if(!RegisterClassW(&c))return 5;
 root=CreateWindowW(c.lpszClassName,L"CybType synthetic transport lab",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,700,400,nullptr,nullptr,c.hInstance,nullptr);
 if(!root)return 6;
 auto make=[&](LPCWSTR name,DWORD style,int y){return CreateWindowExW(WS_EX_CLIENTEDGE,name,L"",WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,20,y,640,70,root,nullptr,c.hInstance,nullptr);};
 edit=make(L"EDIT",ES_MULTILINE,20);rich=make(L"RICHEDIT50W",ES_MULTILINE,110);masked=make(L"EDIT",ES_PASSWORD,200);
 if(!edit||!rich||!masked)return 7;
 ShowWindow(root,SW_SHOW);SetForegroundWindow(root);SetFocus(edit);pump(250);
 if(!owns(edit)||!select_stock(profiles.Get(),0x0409))return 8;
 hook=SetWindowsHookExW(WH_KEYBOARD_LL,low_level,c.hInstance,0);
 if(!hook)return 9;
 int rc=0;enabled=true;
 for(HWND field:{edit,rich}){
   if(!select(field)||!arm(field,L"ghbdtn ")||!type_fixture(field,FixtureTag)||
      !exact(field,L"привет ")||!caret_at_end(field,7)||!stock_language(profiles.Get(),0x0409)){rc=10;break;}
 }
 if(!rc&&(repairs!=2||boundaries!=2))rc=11;
 if(!rc&&(!select(masked)||arm(masked,L"ghbdtn ")||!type_fixture(masked,FixtureTag)||
          !exact(masked,L"ghbdtn ")||repairs!=2))rc=12;
 if(!rc&&(!select(edit)||!arm(edit,L"ghbdtn ")||!type_fixture(edit,0)||!exact(edit,L"ghbdtn ")||repairs!=2))rc=13;
 if(!rc){enabled=false;if(!select(rich)||arm(rich,L"ghbdtn ")||!type_fixture(rich,FixtureTag)||!exact(rich,L"ghbdtn ")||repairs!=2)rc=14;enabled=true;}
 if(!rc&&(!select(edit)||!arm(edit,L"ghbdtn ")||!key(edit,'G',FixtureTag)) )rc=15;
 if(!rc){
   // Move focus before the tagged boundary. No old correction may run.
   SetFocus(rich);SetWindowTextW(rich,L"");pump(100);
   if(!type_fixture(rich,FixtureTag)||!exact(rich,L"ghbdtn ")||repairs!=2||GetWindowTextLengthW(edit)!=1)rc=16;
 }
 disarm();
 if(!rc&&(!select(edit)||!arm(edit,L"ghbdtn ")||!type_fixture(edit,FixtureTag,"abcdef ")||
          !exact(edit,L"abcdef ")||repairs!=2))rc=17;
 if(!rc&&!stock_language(profiles.Get(),0x0409))rc=18;
 if(!rc){
   if(!select_stock(profiles.Get(),0x0419))rc=19;
   else if(!select(rich)||!arm(rich,L"руддщ ")||!type_fixture(rich,FixtureTag,"hello ")||
           !exact(rich,L"hello ")||!caret_at_end(rich,6)||!stock_language(profiles.Get(),0x0419)||repairs!=3)rc=20;
 }
 if(!rc&&!select_stock(profiles.Get(),0x0409))rc=21;
 UnhookWindowsHookEx(hook);hook=nullptr;
 DestroyWindow(root);profiles.Reset();FreeLibrary(richedit);CoUninitialize();
 if(rc){std::cerr<<"FAIL: owned stock transport test stage "<<rc<<"\n";return rc;}
 std::cout<<"PASS: actual Windows hook signaled tagged synthetic boundaries with the stock US and Russian keyboards; native Edit and RichEdit repaired, exact caret and protected/untagged/paused/focus/document-change cases verified; no CybType profile registered.\n";
 return 0;
}
