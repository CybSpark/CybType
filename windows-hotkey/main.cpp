#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstring>
#include <cwchar>
#include <utility>
#include <iostream>
#include "fragment.hpp"
namespace {
constexpr int HotkeyId=101,TrayId=1,TrayMsg=WM_APP+5;
constexpr int ReadId=201,CopyId=202,UndoId=203,PauseId=204,InitialId=205,AltId=206,ClearId=207,SourceId=208,CorrectId=209;
constexpr int MenuShow=211,MenuPause=212,MenuQuit=213;
struct ClipboardContent {std::wstring text;DWORD sequence=0;};
void erase(std::wstring& text){if(!text.empty())SecureZeroMemory(text.data(),text.size()*sizeof(wchar_t));text.clear();}
bool read_plain(HWND window,ClipboardContent& out){
 erase(out.text);out.sequence=0;
 if(!OpenClipboard(window))return false;
 bool ok=false;
 if(IsClipboardFormatAvailable(CF_UNICODETEXT)){
   const auto h=GetClipboardData(CF_UNICODETEXT);
   if(h){
     const auto size=GlobalSize(h)/sizeof(wchar_t);
     const auto* p=static_cast<const wchar_t*>(GlobalLock(h));
     if(p){
       std::size_t n=0;
       while(n<size&&n<=hotkey::MaxText&&p[n])++n;
       if(n>0&&n<=hotkey::MaxText&&n<size&&p[n]==0){
         std::wstring candidate(p,n);
         if(hotkey::valid_utf16(candidate)){out.text=std::move(candidate);out.sequence=GetClipboardSequenceNumber();ok=out.sequence!=0;}
         else erase(candidate);
       }
       GlobalUnlock(h);
     }
   }
 }
 CloseClipboard();
 if(!ok||GetClipboardSequenceNumber()!=out.sequence){erase(out.text);out.sequence=0;return false;}
 return true;
}
enum class WriteResult{Ok,Changed,Busy,Failed};
WriteResult write_plain(HWND window,std::wstring_view text,DWORD expected,DWORD& updated){
 updated=0;
 if(text.empty()||text.size()>hotkey::MaxText*2||!hotkey::valid_utf16(text))return WriteResult::Failed;
 const auto bytes=(text.size()+1)*sizeof(wchar_t);
 const HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);
 if(!mem)return WriteResult::Failed;
 auto* p=static_cast<wchar_t*>(GlobalLock(mem));
 if(!p){GlobalFree(mem);return WriteResult::Failed;}
 std::memcpy(p,text.data(),text.size()*sizeof(wchar_t));p[text.size()]=0;GlobalUnlock(mem);
 if(!OpenClipboard(window)){GlobalFree(mem);return WriteResult::Busy;}
 // Explicit user copy is the only production write. A subsequent clipboard
 // change invalidates both preview and undo; never overwrite newer data.
 if(!expected||GetClipboardSequenceNumber()!=expected){
   CloseClipboard();GlobalFree(mem);return WriteResult::Changed;
 }
 if(!EmptyClipboard()){CloseClipboard();GlobalFree(mem);return WriteResult::Failed;}
 if(!SetClipboardData(CF_UNICODETEXT,mem)){CloseClipboard();GlobalFree(mem);return WriteResult::Failed;}
 // On success ownership passed to the OS.
 CloseClipboard();
 // Windows can advance the sequence when the writer closes the clipboard;
 // obtain a stable post-close number and verify our own HWND still owns it.
 // An intervening writer must not create permission to restore its data.
 const DWORD observed=GetClipboardSequenceNumber();
 if(!observed||GetClipboardOwner()!=window||GetClipboardSequenceNumber()!=observed)return WriteResult::Changed;
 updated=observed;return WriteResult::Ok;
}
struct App {
 HWND window=nullptr,original=nullptr,corrected=nullptr,status=nullptr,read=nullptr,copy=nullptr,undo=nullptr,
      pause=nullptr,initial=nullptr,alt=nullptr,clear=nullptr,correct=nullptr,source_label=nullptr,result_label=nullptr,
      heading=nullptr,guide=nullptr;
 HFONT font=nullptr,title_font=nullptr;
 bool enabled=false,alternate=false,tray=false,copied=false,changing_source=false,manual_source=false;
 ClipboardContent input;
 std::wstring output;
 DWORD output_seq=0;
 unsigned chord_events=0;
 HWND make(const wchar_t* cls,const wchar_t* label,DWORD style,int id=0,DWORD ex=0){
   auto w=CreateWindowExW(ex,cls,label,WS_CHILD|WS_VISIBLE|style,0,0,0,0,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
     GetModuleHandleW(nullptr),nullptr);
   if(w)SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return w;
 }
 void note(const wchar_t* text){SetWindowTextW(status,text);}
 void sync(){
   SetWindowTextW(pause,enabled?L"Пауза":L"Включить горячую клавишу");
   SetWindowTextW(alt,alternate?L"Выбрать Ctrl+Alt+F8":L"Выбрать Ctrl+Shift+F8");
   EnableWindow(copy,!copied&&input.sequence&&!output.empty()&&output!=input.text);
   EnableWindow(undo,copied&&output_seq);
 }
 void clear_text(){
   erase(input.text);erase(output);input.sequence=output_seq=0;copied=false;manual_source=false;
   changing_source=true;SetWindowTextW(original,L"");changing_source=false;
   SetWindowTextW(corrected,L"");sync();
 }
 void source_changed(){
   if(changing_source||!corrected)return;
   // Invalidate prior preview/undo but do not read user text on each edit.
   erase(input.text);erase(output);input.sequence=output_seq=0;copied=false;manual_source=true;
   SetWindowTextW(corrected,L"");sync();
   note(L"Текст изменён. Нажми «Исправить текст» или горячую клавишу в панели.");
 }
 bool correct_typed(){
   const int n=GetWindowTextLengthW(original);
   erase(input.text);erase(output);input.sequence=output_seq=0;copied=false;manual_source=true;
   SetWindowTextW(corrected,L"");sync();
   if(n<=0||static_cast<std::size_t>(n)>hotkey::MaxText){note(L"Введи текст до 4096 символов.");return false;}
   std::wstring chars(static_cast<std::size_t>(n)+1,L'\0');
   const auto got=GetWindowTextW(original,chars.data(),n+1);
   if(got!=n){erase(chars);note(L"Не удалось прочитать поле.");return false;}
   chars.resize(n);
   if(!hotkey::valid_utf16(chars)){erase(chars);note(L"Неподдерживаемые символы.");return false;}
   input.text=std::move(chars);
   // No clipboard content is read in manual editor mode. A later copy
   // remains conditional on this snapshot of the clipboard sequence.
   input.sequence=GetClipboardSequenceNumber();
   compute();return true;
 }
 bool key_on(bool use_alternate){
   if(enabled)UnregisterHotKey(window,HotkeyId);
   alternate=use_alternate;
   enabled=RegisterHotKey(window,HotkeyId,MOD_CONTROL|(alternate?MOD_SHIFT:MOD_ALT)|MOD_NOREPEAT,VK_F8)!=FALSE;
   sync();
   note(enabled?(alternate?L"Горячая клавиша Ctrl+Shift+F8 активна.":L"Горячая клавиша Ctrl+Alt+F8 активна."):
        L"Эта комбинация занята. Выбери другую или используй кнопку.");
   return enabled;
 }
 void key_off(){
   if(enabled)UnregisterHotKey(window,HotkeyId);
   enabled=false;clear_text();note(L"Горячая клавиша на паузе. Ничего не считывается в фоне.");
 }
 bool wants_initial(){return SendMessageW(initial,BM_GETCHECK,0,0)==BST_CHECKED;}
 void compute(){
   erase(output);
   output=hotkey::correct_fragment(input.text,cybtype::Mode::Smart,wants_initial());
   SetWindowTextW(corrected,output.c_str());sync();
   note(output==input.text?L"Уверенных исправлений не найдено. Буфер не изменён.":
     L"Проверь результат. Кнопка копирует обычный текст, без форматирования.");
 }
 bool load_explicit(){
   clear_text();
   if(!read_plain(window,input)){note(L"Нет доступного обычного текста (до 4096 символов). Скопируй фрагмент заново.");return false;}
   changing_source=true;SetWindowTextW(original,input.text.c_str());changing_source=false;
   compute();return true;
 }
 bool source_matches(){
   const int n=GetWindowTextLengthW(original);
   if(n<0||static_cast<std::size_t>(n)!=input.text.size()||static_cast<std::size_t>(n)>hotkey::MaxText)return false;
   std::wstring actual(static_cast<std::size_t>(n)+1,L'\0');
   const int got=GetWindowTextW(original,actual.data(),n+1);actual.resize(got<0?0:static_cast<std::size_t>(got));
   const bool same=got==n&&actual==input.text;erase(actual);return same;
 }
 bool copy_explicit(){
   if(copied||!input.sequence||output.empty()||output==input.text)return false;
   if(!source_matches()){source_changed();return false;}
   const auto r=write_plain(window,output,input.sequence,output_seq);
   if(r==WriteResult::Changed){clear_text();note(L"Буфер изменился. Новые данные не затронуты. Скопируй фрагмент заново.");return false;}
   if(r!=WriteResult::Ok){note(r==WriteResult::Busy?L"Буфер занят; попробуй ещё раз.":L"Не удалось скопировать результат; проверь буфер.");return false;}
   copied=true;sync();note(L"Исправленный текст скопирован. Вернись в приложение и нажми Ctrl+V.");return true;
 }
 bool restore_explicit(){
   if(!copied||!output_seq)return false;
   if(!source_matches()){source_changed();return false;}
   DWORD seq=0;const auto r=write_plain(window,input.text,output_seq,seq);
   if(r==WriteResult::Changed){clear_text();note(L"Буфер уже изменён. Отмена не перезаписывает новые данные.");return false;}
   if(r!=WriteResult::Ok){note(L"Не удалось вернуть исходный текст; попробуй ещё раз.");return false;}
   clear_text();note(L"Исходный обычный текст возвращён в буфер. В редакторе используй Ctrl+Z после вставки.");return true;
 }
 void show(){
   ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);
 }
 void create(){
   const int dpi=96;
   font=CreateFontW(-MulDiv(11,dpi,72),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
   title_font=CreateFontW(-MulDiv(19,dpi,72),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
   heading=make(L"STATIC",L"CybType  ·  Исправление текста",SS_LEFT);SendMessageW(heading,WM_SETFONT,reinterpret_cast<WPARAM>(title_font),TRUE);
   guide=make(L"STATIC",L"Печатай или вставляй текст слева. Нажми «Исправить текст».\nИз другого приложения: Ctrl+C → Ctrl+Alt+F8. Штатные RU/EN не меняются.",SS_LEFT);
   source_label=make(L"STATIC",L"Исходный текст",SS_LEFT);
   original=make(L"EDIT",L"",WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|WS_TABSTOP,SourceId,WS_EX_CLIENTEDGE);
   SendMessageW(original,EM_SETLIMITTEXT,hotkey::MaxText+1,0);
   result_label=make(L"STATIC",L"Исправленный текст",SS_LEFT);
   corrected=make(L"EDIT",L"",WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_TABSTOP,0,WS_EX_CLIENTEDGE);
   initial=make(L"BUTTON",L"Фрагмент начинается с предложения",BS_AUTOCHECKBOX|WS_TABSTOP,InitialId);
   read=make(L"BUTTON",L"Из буфера",BS_PUSHBUTTON|WS_TABSTOP,ReadId);
   correct=make(L"BUTTON",L"Исправить текст",BS_PUSHBUTTON|WS_TABSTOP,CorrectId);
   copy=make(L"BUTTON",L"Скопировать",BS_PUSHBUTTON|WS_TABSTOP,CopyId);
   undo=make(L"BUTTON",L"Вернуть исходный",BS_PUSHBUTTON|WS_TABSTOP,UndoId);
   pause=make(L"BUTTON",L"Пауза",BS_PUSHBUTTON|WS_TABSTOP,PauseId);
   alt=make(L"BUTTON",L"Выбрать Ctrl+Shift+F8",BS_PUSHBUTTON|WS_TABSTOP,AltId);
   clear=make(L"BUTTON",L"Очистить",BS_PUSHBUTTON|WS_TABSTOP,ClearId);
   status=make(L"STATIC",L"Готов к работе.",SS_LEFT);
   NOTIFYICONDATAW nid{};nid.cbSize=sizeof(nid);nid.hWnd=window;nid.uID=TrayId;nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
   nid.uCallbackMessage=TrayMsg;nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
   wcscpy_s(nid.szTip,L"CybType — явное исправление текста");
   tray=Shell_NotifyIconW(NIM_ADD,&nid)!=FALSE;
   if(!key_on(false))key_on(true);sync();SetFocus(original);
 }
 void layout(int w,int h){
   const int margin=18,gap=12,area=w-2*margin,half=(area-gap)/2;
   const int bottom=h-150,y=104,box_h=bottom-y-26;
   MoveWindow(heading,margin,10,area,35,TRUE);
   MoveWindow(guide,margin,52,area,43,TRUE);
   MoveWindow(source_label,margin,y,half,23,TRUE);
   MoveWindow(result_label,margin+half+gap,y,half,23,TRUE);
   MoveWindow(original,margin,y+25,half,box_h,TRUE);
   MoveWindow(corrected,margin+half+gap,y+25,half,box_h,TRUE);
   MoveWindow(initial,margin,bottom+4,area,25,TRUE);
   const int col=(area-2*gap)/3;
   const int q=(area-3*gap)/4;
   MoveWindow(read,margin,bottom+34,q,32,TRUE);
   MoveWindow(correct,margin+q+gap,bottom+34,q,32,TRUE);
   MoveWindow(copy,margin+2*(q+gap),bottom+34,q,32,TRUE);
   MoveWindow(undo,margin+3*(q+gap),bottom+34,q,32,TRUE);
   MoveWindow(pause,margin,bottom+75,col,31,TRUE);
   MoveWindow(alt,margin+col+gap,bottom+75,col,31,TRUE);
   MoveWindow(clear,margin+2*(col+gap),bottom+75,col,31,TRUE);
   MoveWindow(status,margin,bottom+113,area,35,TRUE);
 }
 void close(){
   clear_text();
   if(tray){ShowWindow(window,SW_HIDE);return;}
   DestroyWindow(window);
 }
 void destroy(){
   if(enabled)UnregisterHotKey(window,HotkeyId);
   enabled=false;
   if(tray){NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=window;n.uID=TrayId;Shell_NotifyIconW(NIM_DELETE,&n);}
   erase(input.text);erase(output);if(font)DeleteObject(font);if(title_font)DeleteObject(title_font);
 }
 void tray_menu(){
   auto menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,MenuShow,L"Открыть CybType");
   AppendMenuW(menu,MF_STRING,MenuPause,enabled?L"Пауза":L"Включить");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
   AppendMenuW(menu,MF_STRING,MenuQuit,L"Выход");POINT p{};GetCursorPos(&p);SetForegroundWindow(window);
   TrackPopupMenu(menu,TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);DestroyMenu(menu);
 }
};
App app;
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 switch(m){
 case WM_CREATE:app.window=w;app.create();return 0;
 case WM_GETMINMAXINFO:{auto* mm=reinterpret_cast<MINMAXINFO*>(l);mm->ptMinTrackSize={760,520};return 0;}
 case WM_SIZE:if(app.heading&&p!=SIZE_MINIMIZED)app.layout(LOWORD(l),HIWORD(l));return 0;
 case WM_HOTKEY:
   // No low-level hooks or key stream, only this explicitly registered chord.
   if(p==HotkeyId&&app.enabled){
     ++app.chord_events;
     const bool editor=GetForegroundWindow()==w&&app.manual_source&&GetWindowTextLengthW(app.original)>0;
     app.show();if(editor)app.correct_typed();else app.load_explicit();
   }
   return 0;
 case WM_COMMAND:
   switch(LOWORD(p)){
   case SourceId:if(HIWORD(p)==EN_CHANGE)app.source_changed();break;
   case ReadId:app.load_explicit();break;
   case CorrectId:app.correct_typed();break;
   case InitialId:if(!app.input.text.empty()&&!app.copied)app.compute();break;
   case CopyId:app.copy_explicit();break;
   case UndoId:app.restore_explicit();break;
   case PauseId:case MenuPause:if(app.enabled)app.key_off();else app.key_on(app.alternate);break;
   case AltId:app.clear_text();app.key_on(!app.alternate);break;
   case ClearId:app.clear_text();app.note(L"Текст очищен из панели. Буфер не изменён.");break;
   case MenuShow:app.show();break;
   case MenuQuit:DestroyWindow(w);break;
   }return 0;
 case TrayMsg:
   if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK)app.show();
   else if(l==WM_RBUTTONUP)app.tray_menu();return 0;
 case WM_CLOSE:app.close();return 0;
 case WM_DESTROY:app.destroy();PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,p,l);
}
HWND start(){
 WNDCLASSW c{};c.lpfnWndProc=Wnd;c.hInstance=GetModuleHandleW(nullptr);c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
 c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);c.lpszClassName=L"CybTypeStockHotkey";
 c.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
 if(!RegisterClassW(&c))return nullptr;
 return CreateWindowW(c.lpszClassName,L"CybType — штатные RU/EN",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
   CW_USEDEFAULT,CW_USEDEFAULT,900,570,nullptr,nullptr,c.hInstance,nullptr);
}
void pump(DWORD ms){
 const auto end=GetTickCount64()+ms;MSG m{};
 do{while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(3);}
 while(GetTickCount64()<end);
}
}
#ifndef CYBTYPE_HOTKEY_TEST
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 if(!start())return 2;
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){
   if(app.window&&IsDialogMessageW(app.window,&msg))continue;
   TranslateMessage(&msg);DispatchMessageW(&msg);
 }
 return 0;
}
#else
// The test executable is not included in the user package. All fixtures
// and clipboard writes below are synthetic and hosted-runner only.
int wmain(){
 wchar_t a[32]{},b[64]{};
 if(!GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)||_wcsicmp(a,L"true")||
    !GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)||_wcsicmp(b,L"github-hosted"))return 77;
 using cybtype::Mode;using hotkey::correct_fragment;
 struct Case {const wchar_t* raw;const wchar_t* expected;bool initial;};
 unsigned case_index=0;
 for(const auto& c:std::vector<Case>{
   {L"ghbdtn",L"привет",false},{L"здра вствуйте",L"здравствуйте",false},
   {L"спросил где",L"спросил, где",false},{L"hello",L"Hello",true},
   {L"привет коллеги",L"Привет, коллеги",true},{L"recieve  зеленый",L"receive  зелёный",false},
   {L"hello world. next word",L"hello world. Next word",false},
   {L"git ghbdtn",L"git ghbdtn",false},{L"abc@example.invalid https://example.invalid/a ghbdtn42",L"abc@example.invalid https://example.invalid/a ghbdtn42",false},
   {L"recieve\r\nзеленый\t",L"receive\r\nзелёный\t",false}}){
   ++case_index;
   if(correct_fragment(c.raw,Mode::Smart,c.initial)!=c.expected){std::cerr<<"FAIL: synthetic correction vector "<<case_index<<"\n";return 10;}
 }
 if(correct_fragment(L"ghbdtn",Mode::Off,true)!=L"ghbdtn"||
    correct_fragment(std::wstring(4097,L'a'),Mode::Smart,false)!=std::wstring(4097,L'a'))return 11;
 std::cout<<"PASS: original Rust corrections preserve spaces, explicit sentence context, code and unsupported structured tokens.\n";
 const HWND w=start();if(!w||!app.enabled)return 12;
 auto put=[&](std::wstring_view text){
   // Test fixture only; no previous real clipboard is used by this runner.
   if(!OpenClipboard(w))return false;
   const auto n=(text.size()+1)*sizeof(wchar_t);
   const auto mem=GlobalAlloc(GMEM_MOVEABLE,n);
   if(!mem){CloseClipboard();return false;}
   auto* p=static_cast<wchar_t*>(GlobalLock(mem));if(!p){GlobalFree(mem);CloseClipboard();return false;}
   std::memcpy(p,text.data(),text.size()*sizeof(wchar_t));p[text.size()]=0;GlobalUnlock(mem);
   if(!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,mem)){GlobalFree(mem);CloseClipboard();return false;}
   CloseClipboard();return true;
 };
 auto actual=[&](std::wstring_view text){ClipboardContent x;const bool ok=read_plain(w,x)&&x.text==text;erase(x.text);return ok;};
 if(!put(L"ghbdtn")||!app.load_explicit()||app.output!=L"привет"||!actual(L"ghbdtn"))return 13;
 if(!app.copy_explicit()){std::cerr<<"FAIL: explicit copy state, seq="<<app.input.sequence<<" current="<<GetClipboardSequenceNumber()<<"\n";return 14;}
 if(!actual(L"привет")){std::cerr<<"FAIL: copied content verification\n";return 24;}
 if(!app.restore_explicit()){std::cerr<<"FAIL: restore state output seq="<<app.output_seq<<" current="<<GetClipboardSequenceNumber()<<"\n";return 25;}
 if(!actual(L"ghbdtn")){std::cerr<<"FAIL: restored content verification\n";return 26;}
 if(!app.load_explicit()||!put(L"new clipboard")||app.copy_explicit()||!actual(L"new clipboard"))return 15;
 if(!put(L"ghbdtn")||!app.load_explicit()||!app.copy_explicit()||!put(L"new clipboard")||
    app.restore_explicit()||!actual(L"new clipboard"))return 16;
 std::cout<<"PASS: explicit preview did not write; explicit copy and one restore succeeded; new clipboard was never overwritten.\n";
 // Real Windows hotkey delivery, only a controlled synthetic chord after
 // confirming our own window is foreground. No input event monitoring.
 if(!put(L"ghbdtn"))return 17;
 ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(app.read);pump(150);
 if(GetForegroundWindow()!=w)return 18;
 const auto prior=app.chord_events;
 const WORD modifier=app.alternate?VK_SHIFT:VK_MENU;
 INPUT keys[6]{};const WORD vk[]={VK_CONTROL,modifier,VK_F8,VK_F8,modifier,VK_CONTROL};
 for(int i=0;i<6;++i){keys[i].type=INPUT_KEYBOARD;keys[i].ki.wVk=vk[i];if(i>=3)keys[i].ki.dwFlags=KEYEVENTF_KEYUP;}
 if(SendInput(6,keys,sizeof(INPUT))!=6)return 19;
 pump(200);
 if(app.chord_events!=prior+1||app.input.text!=L"ghbdtn"||app.output!=L"привет"||!actual(L"ghbdtn"))return 20;
 app.key_off();const auto paused=app.chord_events;
 if(!put(L"recieve")||SendInput(6,keys,sizeof(INPUT))!=6)return 21;
 pump(200);if(app.chord_events!=paused||!app.input.text.empty()||!actual(L"recieve"))return 22;
 if(!app.key_on(app.alternate))return 23;
 std::cout<<"PASS: actual registered Windows hotkey invoked preview; pause unregistered it without consuming typing.\n";
 // Ordinary typing in this own editable field, without reading clipboard.
 app.clear_text();
 if((GetWindowLongPtrW(app.original,GWL_STYLE)&ES_READONLY)||!put(L"unchanged sentinel"))return 27;
 SetForegroundWindow(w);SetFocus(app.original);pump(80);
 if(GetForegroundWindow()!=w||GetFocus()!=app.original)return 28;
 const wchar_t* typed=L"ghbdtn";
 for(auto p=typed;*p;++p){
   INPUT pair[2]{};pair[0].type=pair[1].type=INPUT_KEYBOARD;
   pair[0].ki.wScan=pair[1].ki.wScan=*p;
   pair[0].ki.dwFlags=KEYEVENTF_UNICODE;pair[1].ki.dwFlags=KEYEVENTF_UNICODE|KEYEVENTF_KEYUP;
   if(SendInput(2,pair,sizeof(INPUT))!=2)return 29;
 }
 pump(100);
 if(GetWindowTextLengthW(app.original)!=6||!app.manual_source||!app.input.text.empty())return 30;
 const auto before=app.chord_events;
 if(SendInput(6,keys,sizeof(INPUT))!=6)return 31;
 pump(200);
 if(app.chord_events!=before+1||app.input.text!=L"ghbdtn"||app.output!=L"привет"||!actual(L"unchanged sentinel"))return 32;
 if(!app.copy_explicit()||!actual(L"привет"))return 33;
 // An actual user-like edit in the owned fixture, not SetWindowText
 // (multiline EDIT can suppress EN_CHANGE on a programmatic write).
 SetFocus(app.original);SendMessageW(app.original,EM_SETSEL,0,-1);
 if(GetForegroundWindow()!=w||GetFocus()!=app.original)return 34;
 for(const wchar_t* t=L"recieve";*t;++t){
   INPUT pair[2]{};pair[0].type=pair[1].type=INPUT_KEYBOARD;
   pair[0].ki.wScan=pair[1].ki.wScan=*t;
   pair[0].ki.dwFlags=KEYEVENTF_UNICODE;pair[1].ki.dwFlags=KEYEVENTF_UNICODE|KEYEVENTF_KEYUP;
   if(SendInput(2,pair,sizeof(INPUT))!=2)return 35;
 }
 pump(100);
 if(app.copied||!app.output.empty()||app.restore_explicit()||!actual(L"привет")||
    !app.correct_typed()||app.output!=L"receive")return 36;
 // Even a programmatic source change lacking EN_CHANGE must not let an old
 // preview overwrite the clipboard.
 SetWindowTextW(app.original,L"other");pump(50);
 if(app.copy_explicit()||!actual(L"привет"))return 37;
 std::cout<<"PASS: real input in editable panel, hotkey corrected typed text; further edit revoked old undo.\n";
 DestroyWindow(w);return 0;
}
#endif
