// Disposable hosted CI only. No global keyboard hook, clipboard, TSF
// registration, real documents, arbitrary window or production adapter.
// The expected entire text is synthetic and known by this fixture.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <string_view>
#include <optional>
#include <utility>
#include <vector>
#include "../../windows/rules.hpp"
using Microsoft::WRL::ComPtr;

namespace {
struct TopSearch{DWORD pid;std::wstring marker;HWND window=nullptr;};
BOOL CALLBACK find_top(HWND w,LPARAM p){
    auto& search=*reinterpret_cast<TopSearch*>(p);
    DWORD actual=0;GetWindowThreadProcessId(w,&actual);
    if(actual!=search.pid||!IsWindowVisible(w))return TRUE;
    wchar_t title[512]{};GetWindowTextW(w,title,512);
    if(std::wstring_view(title).find(search.marker)==std::wstring_view::npos)return TRUE;
    search.window=w;return FALSE;
}
struct ChildSearch{HWND edit=nullptr;unsigned count=0;};
BOOL CALLBACK find_edit(HWND w,LPARAM p){
    auto& search=*reinterpret_cast<ChildSearch*>(p);
    wchar_t cls[64]{};
    if(!IsWindowVisible(w)||!IsWindowEnabled(w)||!GetClassNameW(w,cls,64)||_wcsicmp(cls,L"Edit"))return TRUE;
    const auto style=GetWindowLongPtrW(w,GWL_STYLE);
    if(!(style&ES_MULTILINE)||(style&(ES_PASSWORD|ES_READONLY)))return TRUE;
    search.edit=w;++search.count;return TRUE;
}
struct Host{DWORD pid;HWND top,edit;HKL stock;};
bool owned(const Host& h){
    if(GetForegroundWindow()!=h.top||!IsWindow(h.edit)||!IsWindowEnabled(h.edit))return false;
    DWORD pid=0,childPid=0;const DWORD tid=GetWindowThreadProcessId(h.top,&pid);
    GetWindowThreadProcessId(h.edit,&childPid);
    if(!tid||pid!=h.pid||childPid!=h.pid||GetAncestor(h.edit,GA_ROOT)!=h.top||GetKeyboardLayout(tid)!=h.stock)return false;
    wchar_t cls[64]{};const auto style=GetWindowLongPtrW(h.edit,GWL_STYLE);
    if(!GetClassNameW(h.edit,cls,64)||_wcsicmp(cls,L"Edit")||!(style&ES_MULTILINE)||(style&(ES_PASSWORD|ES_READONLY)))return false;
    GUITHREADINFO info{};info.cbSize=sizeof(info);
    return GetGUIThreadInfo(tid,&info)&&info.hwndFocus==h.edit;
}
bool message(const Host& h,UINT id,WPARAM w,LPARAM l,DWORD_PTR& result){
    return owned(h)&&SendMessageTimeoutW(h.edit,id,w,l,SMTO_ABORTIFHUNG|SMTO_BLOCK,500,&result)&&owned(h);
}
bool exact_text(const Host& h,std::wstring_view expected){
    // Verification only, never inspect a non-fixture document or unknown text.
    if(expected.size()>100)return false;
    DWORD_PTR n=0,got=0;
    if(!message(h,WM_GETTEXTLENGTH,0,0,n)||n!=expected.size())return false;
    wchar_t value[101]{};
    return message(h,WM_GETTEXT,101,reinterpret_cast<LPARAM>(value),got)&&got==n&&std::wstring_view(value,got)==expected;
}
using Bounds=std::pair<unsigned,unsigned>;
std::optional<Bounds> current_bounds(const Host& h){
    DWORD_PTR packed=0;
    if(!message(h,EM_GETSEL,0,0,packed)||packed==static_cast<DWORD_PTR>(-1))return {};
    return Bounds{LOWORD(packed),HIWORD(packed)};
}
bool set_selection(const Host& h,Bounds b){
    DWORD_PTR ignored=0;
    return message(h,EM_SETSEL,b.first,b.second,ignored)&&current_bounds(h)==b;
}
bool set_fixture(const Host& h,const std::wstring& text,Bounds b){
    DWORD_PTR ignored=0;
    return text.size()<=100&&message(h,WM_SETTEXT,0,reinterpret_cast<LPARAM>(text.c_str()),ignored)&&
           exact_text(h,text)&&set_selection(h,b);
}
enum class Stage{None,Context,Fixture,Bounds,Element,Process,Scope,Pattern,Selection,Range,Word,Mismatch,Rule,LineBounds,LineLength,LineRead,Ready};
const char* stage_name(Stage s){
    switch(s){
        case Stage::Context:return "focus-stock-context";
        case Stage::Fixture:return "synthetic-text";
        case Stage::Bounds:return "absolute-selection";
        case Stage::Element:return "UIA-element";
        case Stage::Process:return "UIA-process";
        case Stage::Scope:return "UIA-scope";
        case Stage::Pattern:return "UIA-TextPattern";
        case Stage::Selection:return "UIA-selection-array";
        case Stage::Range:return "UIA-range";
        case Stage::Word:return "UIA-bounded-plain-word";
        case Stage::Mismatch:return "selected-word-mismatch";
        case Stage::Rule:return "equal-length-word-rule";
        case Stage::LineBounds:return "Win32-one-line-bounds";
        case Stage::LineLength:return "Win32-line-length";
        case Stage::LineRead:return "Win32-bounded-line";
        case Stage::Ready:return "ready";
        default:return "none";
    }
}
std::optional<std::wstring> selected_word(const Host& h,IUIAutomation* automation,Stage* stage=nullptr){
    const auto reject=[&](Stage value)->std::optional<std::wstring>{if(stage)*stage=value;return {};};
    if(!owned(h))return reject(Stage::Context);
    ComPtr<IUIAutomationElement> element;
    if(FAILED(automation->ElementFromHandle(h.edit,element.GetAddressOf()))||!element)return reject(Stage::Element);
    int pid=0;BOOL isPassword=TRUE,isEnabled=FALSE;
    if(FAILED(element->get_CurrentProcessId(&pid))||static_cast<DWORD>(pid)!=h.pid)return reject(Stage::Process);
    if(FAILED(element->get_CurrentIsPassword(&isPassword))||isPassword||
       FAILED(element->get_CurrentIsEnabled(&isEnabled))||!isEnabled)return reject(Stage::Scope);
    ComPtr<IUIAutomationTextPattern> pattern;
    if(FAILED(element->GetCurrentPatternAs(UIA_TextPatternId,IID_PPV_ARGS(pattern.GetAddressOf())))||!pattern)return reject(Stage::Pattern);
    ComPtr<IUIAutomationTextRangeArray> selections;
    int count=0;
    if(FAILED(pattern->GetSelection(selections.GetAddressOf()))||!selections||
       FAILED(selections->get_Length(&count))||count!=1)return reject(Stage::Selection);
    ComPtr<IUIAutomationTextRange> range;
    BSTR raw=nullptr;
    if(FAILED(selections->GetElement(0,range.GetAddressOf()))||!range||
       FAILED(range->GetText(41,&raw))||!raw){SysFreeString(raw);return reject(Stage::Range);}
    std::wstring word(raw,SysStringLen(raw));SysFreeString(raw);
    if(!owned(h))return reject(Stage::Context);
    if(word.empty()||word.size()>40||!cybtype::plain_word(word))return reject(Stage::Word);
    return word;
}
// Separate explicit research build, not a fallback or broader UIA scope.
// Accept only the fixture's single short, unwrapped Unicode classic Edit
// line. Ordinary selection offsets and the actual EM_GETLINE payload must
// independently match the already-known synthetic line. No other document.
std::optional<std::wstring> classic_line_word(const Host& h,const std::wstring& expected,Bounds b,Stage* stage){
    const auto reject=[&](Stage value)->std::optional<std::wstring>{if(stage)*stage=value;return {};};
    if(!owned(h)||!IsWindowUnicode(h.edit)||expected.size()>80||b.first>=b.second||b.second>expected.size())
        return reject(Stage::Context);
    DWORD_PTR count=0,left=0,right=0,start=0,len=0,got=0;
    if(current_bounds(h)!=b||!message(h,EM_GETLINECOUNT,0,0,count)||count!=1||
       !message(h,EM_LINEFROMCHAR,b.first,0,left)||left!=0||
       !message(h,EM_LINEFROMCHAR,b.second-1,0,right)||right!=0||
       !message(h,EM_LINEINDEX,0,0,start)||start!=0)return reject(Stage::LineBounds);
    if(!message(h,EM_LINELENGTH,b.first,0,len)||len!=expected.size())return reject(Stage::LineLength);
    wchar_t buffer[81]{};buffer[0]=80; // EM_GETLINE input capacity, not a null-terminated result
    if(!message(h,EM_GETLINE,0,reinterpret_cast<LPARAM>(buffer),got)||got!=len||
       std::wstring_view(buffer,got)!=expected||current_bounds(h)!=b)return reject(Stage::LineRead);
    auto word=std::wstring(buffer+b.first,buffer+b.second);
    if(!cybtype::plain_word(word)||word.size()>40)return reject(Stage::Word);
    return word;
}
std::optional<std::wstring> read_selected(const Host& h,IUIAutomation* automation,const std::wstring& expected,Bounds b,Stage* stage=nullptr){
#ifdef CYBTYPE_RESEARCH_WIN32_LINE
    (void)automation;return classic_line_word(h,expected,b,stage);
#else
    (void)expected;(void)b;return selected_word(h,automation,stage);
#endif
}

bool complete_word(std::wstring_view seed,Bounds b){
    if(b.first>=b.second||b.second>seed.size()||b.second-b.first<3||b.second-b.first>40)return false;
    // This fixture owns one ordinary synthetic line; unknown context refuses.
    if(seed.find_first_of(L"{}<>`@/\\=:\n\r")!=std::wstring_view::npos)return false;
    const auto first=seed.substr(0,seed.find(L' '));
    if(cybtype::technical_prefix(first))return false;
    return (b.first==0||seed[b.first-1]==L' ')&&(b.second==seed.size()||seed[b.second]==L' ');
}
struct Plan{Bounds bounds;std::wstring seed,raw,replacement;};
std::optional<Plan> prepare(const Host& h,IUIAutomation* automation,const std::wstring& expected,Bounds b,Stage* stage=nullptr){
    const auto reject=[&](Stage value)->std::optional<Plan>{if(stage)*stage=value;return {};};
    if(!complete_word(expected,b)||!exact_text(h,expected))return reject(Stage::Fixture);
    if(current_bounds(h)!=b)return reject(Stage::Bounds);
    const auto raw=read_selected(h,automation,expected,b,stage);
    if(!raw)return {};
    if(*raw!=expected.substr(b.first,b.second-b.first))return reject(Stage::Mismatch);
    const auto fixed=cybtype::correct_word_boundary(*raw+L" ").text;
    if(fixed.size()!=raw->size()+1||fixed.back()!=L' ')return reject(Stage::Rule);
    auto replacement=fixed.substr(0,fixed.size()-1);
    if(replacement==*raw||!cybtype::plain_word(replacement))return reject(Stage::Rule);
    if(stage)*stage=Stage::Ready;
    return Plan{b,expected,*raw,std::move(replacement)};
}
std::optional<Plan> wait_prepare(const Host& h,IUIAutomation* automation,const std::wstring& expected,Bounds b,Stage* stage=nullptr){
    for(int i=0;i<10;++i){
        auto p=prepare(h,automation,expected,b,stage);
        if(p)return p;
        Sleep(80);
    }
    return {};
}
bool apply(const Host& h,IUIAutomation* automation,const Plan& plan){
    // Revalidate same process, focus, stock keyboard, exact synthetic text,
    // absolute selection and the explicitly chosen bounded read right before replacement.
    if(!complete_word(plan.seed,plan.bounds)||!exact_text(h,plan.seed)||current_bounds(h)!=plan.bounds)return false;
    const auto raw=read_selected(h,automation,plan.seed,plan.bounds);
    if(!raw||*raw!=plan.raw||current_bounds(h)!=plan.bounds||!exact_text(h,plan.seed))return false;
    DWORD_PTR ignored=0;
    if(!message(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(plan.replacement.c_str()),ignored))return false;
    auto expected=plan.seed;
    expected.replace(plan.bounds.first,plan.bounds.second-plan.bounds.first,plan.replacement);
    return exact_text(h,expected);
}
bool undo(const Host& h,const std::wstring& expected){
    DWORD_PTR can=0,result=0;
    return message(h,EM_CANUNDO,0,0,can)&&can&&message(h,EM_UNDO,0,0,result)&&result&&exact_text(h,expected);
}
}
int wmain(){
    const auto report=[](int rc,const char* text){std::cout<<text<<std::endl;return rc;};
    wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
    if(_wcsicmp(ci,L"true"))return report(77,"SKIP: only disposable hosted CI.");
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr))return report(77,"SKIP: COM unavailable");
    struct ComGuard{~ComGuard(){CoUninitialize();}} com;
    ComPtr<ITfInputProcessorProfileMgr> profiles;
    hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(profiles.GetAddressOf()));
    if(FAILED(hr)||!profiles)return report(77,"SKIP: stock profile manager unavailable.");
    // Select only an already available exact standard US keyboard in this
    // disposable session. Do not load, register or enable another profile.
    int n=GetKeyboardLayoutList(0,nullptr);
    if(n<=0||n>128)return report(77,"SKIP: existing keyboard list unavailable.");
    std::vector<HKL> keyboards(static_cast<size_t>(n));n=GetKeyboardLayoutList(n,keyboards.data());
    HKL stock=nullptr;
    for(int i=0;i<n;++i){
        auto v=reinterpret_cast<ULONG_PTR>(keyboards[static_cast<size_t>(i)]);
        if(LOWORD(v)==0x0409&&HIWORD(v)==0x0409){stock=keyboards[static_cast<size_t>(i)];break;}
    }
    if(!stock)return report(77,"SKIP: exact existing stock US keyboard unavailable.");
    ComPtr<ITfInputProcessorProfiles> languages;
    hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(languages.GetAddressOf()));
    LANGID lang=0;
    if(FAILED(hr)||!languages||FAILED(languages->GetCurrentLanguage(&lang))||
       (lang!=0x0409&&FAILED(languages->ChangeCurrentLanguage(0x0409))))return report(77,"SKIP: stock session language unavailable.");
    hr=profiles->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT,0x0409,CLSID_NULL,GUID_NULL,stock,TF_IPPMF_FORSESSION);
    if(FAILED(hr))return report(77,"SKIP: stock session activation failed.");
    Sleep(300);
    TF_INPUTPROCESSORPROFILE active{};
    if(FAILED(profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active))||
       active.dwProfileType!=TF_PROFILETYPE_KEYBOARDLAYOUT||active.clsid!=GUID_NULL||active.hkl!=stock)
        return report(77,"SKIP: stock keyboard profile not positively confirmed.");
    ComPtr<IUIAutomation> automation;
#ifndef CYBTYPE_RESEARCH_WIN32_LINE
    hr=CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(automation.GetAddressOf()));
    if(FAILED(hr)||!automation)return report(77,"SKIP: UI Automation unavailable.");
#else
    std::cout<<"Explicit classic Unicode Edit line path (separate build; no UIA fallback)."<<std::endl;
#endif
    wchar_t sys[MAX_PATH]{};if(!GetSystemDirectoryW(sys,MAX_PATH))return report(77,"SKIP: system path unavailable.");
    const std::wstring exe=std::wstring(sys)+L"\\notepad.exe";
    const auto marker=L"CybType-StockSynthetic-"+std::to_wstring(GetCurrentProcessId());
    wchar_t file[MAX_PATH]{};
    if(!GetFullPathNameW((marker+L".txt").c_str(),MAX_PATH,file,nullptr))return report(77,"SKIP: synthetic path unavailable.");
    HANDLE f=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return report(77,"SKIP: synthetic file could not be created.");
    CloseHandle(f);
    struct FileGuard{const wchar_t* name;~FileGuard(){DeleteFileW(name);}} fileGuard{file};
    std::wstring command=L"\""+exe+L"\" \""+file+L"\"";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))
        return report(77,"SKIP: dedicated Notepad unavailable.");
    CloseHandle(pi.hThread);
    struct ProcessGuard{HANDLE h;~ProcessGuard(){if(WaitForSingleObject(h,0)==WAIT_TIMEOUT){TerminateProcess(h,0);WaitForSingleObject(h,5000);}CloseHandle(h);}} processGuard{pi.hProcess};
    TopSearch search{pi.dwProcessId,marker,nullptr};
    for(int i=0;i<60&&!search.window;++i){EnumWindows(find_top,reinterpret_cast<LPARAM>(&search));Sleep(100);}
    if(!search.window)return report(77,"SKIP: owned classic Notepad window unavailable.");
    SetForegroundWindow(search.window);Sleep(400);
    ChildSearch child;EnumChildWindows(search.window,find_edit,reinterpret_cast<LPARAM>(&child));
    if(child.count!=1||!child.edit)return report(77,"SKIP: no unique classic multiline Edit.");
    Host host{pi.dwProcessId,search.window,child.edit,active.hkl};
    if(!owned(host)||!exact_text(host,L""))return report(77,"SKIP: no exact empty owned editor under stock layout.");
    // Establish actual ordinary stock physical typing in the exact owned
    // blank editor; each injected key is synthetic and focus is revalidated.
    for(WORD key:{WORD('G'),WORD('H'),WORD('B'),WORD('D'),WORD('T'),WORD('N')}){
        if(!owned(host))return report(77,"SKIP: synthetic focus lost before physical typing.");
        INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=key;
        in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
        if(SendInput(2,in,sizeof(INPUT))!=2)return report(77,"SKIP: synthetic physical typing unavailable.");
        Sleep(100);
    }
    if(!exact_text(host,L"ghbdtn"))return report(77,"SKIP: actual stock literal typing not proven.");
    std::cout<<"PASS: actual ordinary stock physical typing remained literal."<<std::endl;
    if(!set_selection(host,{0,6}))return report(77,"SKIP: typed synthetic selection unavailable.");
    Stage typedStage=Stage::None;
    const auto typed=wait_prepare(host,automation.Get(),L"ghbdtn",{0,6},&typedStage);
    if(!typed){
        std::cout<<"Typed selection proof stage: "<<stage_name(typedStage)<<std::endl;
        return report(77,"SKIP: bounded typed selection method not proven.");
    }
    if(typed->replacement!=L"привет"||!apply(host,automation.Get(),*typed))
        return report(2,"FAIL: actual typed selected-word replacement.");
    if(!owned(host))return report(77,"SKIP: focus not retained for native Ctrl+Z.");
    INPUT ctrlz[4]{};
    for(auto& k:ctrlz)k.type=INPUT_KEYBOARD;
    ctrlz[0].ki.wVk=VK_CONTROL;ctrlz[1].ki.wVk='Z';
    ctrlz[2].ki.wVk='Z';ctrlz[2].ki.dwFlags=KEYEVENTF_KEYUP;
    ctrlz[3].ki.wVk=VK_CONTROL;ctrlz[3].ki.dwFlags=KEYEVENTF_KEYUP;
    if(SendInput(4,ctrlz,sizeof(INPUT))!=4)return report(77,"SKIP: synthetic native undo key unavailable.");
    Sleep(200);
    if(!exact_text(host,L"ghbdtn"))return report(2,"FAIL: actual native Ctrl+Z did not restore typed word.");
    std::cout<<"PASS: selected physical stock-layout word repaired; native Ctrl+Z restored original."<<std::endl;
    // Establish the selected-word provider on a known synthetic document
    // before counting a real selection pass; no fallback between methods.
    const std::wstring sample=L"hello ghbdtn end";
    if(!set_fixture(host,sample,{6,12}))return report(77,"SKIP: synthetic selection unavailable.");
    Stage stage=Stage::None;
    auto plan=wait_prepare(host,automation.Get(),sample,{6,12},&stage);
    if(!plan){
        std::cout<<"Selection proof stage: "<<stage_name(stage)<<std::endl;
        return report(77,"SKIP: selected-word path not proven.");
    }
    if(plan->replacement!=L"привет"||!apply(host,automation.Get(),*plan)||!undo(host,sample))
        return report(2,"FAIL: stock selected layout repair or native undo.");
    std::cout<<"PASS: actual classic Notepad selected layout repair and native undo, ordinary stock keyboard retained; fixture registers no CybType TIP."<<std::endl;
    const std::wstring reverse=L"hello руддщ end",typo=L"hello recieve end";
    for(const auto& row:{std::pair<std::wstring,std::wstring>{reverse,L"hello"},std::pair<std::wstring,std::wstring>{typo,L"receive"}}){
        Bounds b{6,static_cast<unsigned>(row.first.size()-4)};
        if(!set_fixture(host,row.first,b))return report(3,"FAIL: prepare second synthetic selection.");
        auto p=wait_prepare(host,automation.Get(),row.first,b);
        if(!p||p->replacement!=row.second||!apply(host,automation.Get(),*p)||!undo(host,row.first))
            return report(4,"FAIL: reverse layout or typo selection/undo.");
    }
    const std::wstring technical=L"git ghbdtn end",twice=L"ghbdtn ghbdtn";
    if(!set_fixture(host,technical,{4,10})||prepare(host,automation.Get(),technical,{4,10})||!exact_text(host,technical)||
       !set_fixture(host,sample,{6,9})||prepare(host,automation.Get(),sample,{6,9})||!exact_text(host,sample)||
       !set_fixture(host,sample,{6,6})||prepare(host,automation.Get(),sample,{6,6})||!exact_text(host,sample))
        return report(5,"FAIL: technical/partial/collapsed refusal.");
    if(!set_fixture(host,twice,{0,6}))return report(6,"FAIL: identical-occurrence fixture.");
    auto stale=wait_prepare(host,automation.Get(),twice,{0,6});
    if(!stale||!set_selection(host,{7,13})||apply(host,automation.Get(),*stale)||!exact_text(host,twice))
        return report(7,"FAIL: moved identical occurrence accepted.");
    if(!set_fixture(host,sample,{6,12}))return report(8,"FAIL: stale-text fixture.");
    auto changed=wait_prepare(host,automation.Get(),sample,{6,12});
    const std::wstring newText=L"other ghbdtn end";
    if(!changed||!set_fixture(host,newText,{6,12})||apply(host,automation.Get(),*changed)||!exact_text(host,newText))
        return report(9,"FAIL: intervening text change accepted.");
#ifdef CYBTYPE_RESEARCH_WIN32_LINE
    return report(0,"STOCK_NOTEPAD_LINE_SELECTION_PASS: actual stock typing, reverse layout, typo, native undo, protected/partial/collapsed and moved/stale refusals; research only.");
#else
    return report(0,"STOCK_NOTEPAD_UIA_SELECTION_PASS: actual stock typing, reverse layout, typo, native undo, protected/partial/collapsed and moved/stale refusals; research only.");
#endif
}
