#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <string>
#include <utility>
#include "settings.hpp"
#include "journal.hpp"
#include "personal_config.hpp"
#include "dictionary_draft.hpp"
#include "word_diagnostics.hpp"
#include "build_identity.hpp"
namespace {
constexpr UINT TrayMsg=WM_APP+10;constexpr UINT IdToggle=101,IdOpen=102,IdSettings=103,IdProbe=104,IdExit=105,IdDashboard=106,IdMode=107,IdDictionary=108,IdJournal=109,IdLayout=110,IdWord=111,IdUniversal=112,IdExclusions=113,IdWordDiag=114,IdWordDiagReset=401,IdWordDiagClose=402,IdSaveExclusions=203,IdCancelExclusions=204,IdJournalToggle=301,IdJournalClear=302,IdSaveDictionary=201,IdCancelDictionary=202,IdThemeLight=501,IdThemeDark=502,IdThemeSystem=503;
HWND status=nullptr,toggle=nullptr,mode=nullptr,dictWindow=nullptr,dictEdit=nullptr;NOTIFYICONDATAW nid{};bool tray=false;
constexpr UINT IdDraftWord=205,IdDraftException=206,IdDraftShortcut=207,IdDraftKey=208,IdDraftValue=209,IdDraftAdd=210,IdDraftEditor=211,IdDraftFeedback=212;
HWND dictKey=nullptr,dictValue=nullptr,dictFeedback=nullptr;HWND dictKindButtons[3]{};
cybtype::DraftKind dictKind=cybtype::DraftKind::Word;
cybtype::ConfigStatus dictOpenedState=cybtype::ConfigStatus::Invalid,exclusionsOpenedState=cybtype::ConfigStatus::Invalid;
std::string dictOpenedBytes,exclusionsOpenedBytes;
HWND journalWindow=nullptr,journalStatus=nullptr,journalToggle=nullptr,journalList=nullptr;
cybtype::JournalSession journal;
cybtype::WordDiagSession wordDiag;
cybtype::DiagnosticTarget diagTarget=cybtype::DiagnosticTarget::Word;
HWND diagnosticButton=nullptr;
HWND wordDiagWindow=nullptr,wordDiagText=nullptr;
std::wstring renderedWordDiag;
HANDLE permit=nullptr,lite=nullptr,layout_event=nullptr,instant_event=nullptr,word_event=nullptr,universal_event=nullptr;HWND layout_button=nullptr,word_button=nullptr,universal_button=nullptr,exclusions_window=nullptr,exclusions_edit=nullptr;HFONT font=nullptr,headingFont=nullptr;HBRUSH background=nullptr,editBackground=nullptr;
HWND themeButtons[3]{};
// Appearance is session-only. System mode reads only the OS app-theme flag;
// high contrast always takes precedence. No helper settings, IPC or text change.
enum class Theme { Light, Dark, System };
Theme theme=Theme::System;
struct Palette { COLORREF bg,card,accent,ink,muted,line,subtle,onAccent,pressed; bool high; };
constexpr Palette Light{RGB(247,246,244),RGB(255,255,255),RGB(128,91,38),RGB(39,37,33),
  RGB(98,94,86),RGB(220,217,210),RGB(244,235,218),RGB(255,255,255),RGB(102,69,27),false};
constexpr Palette Dark{RGB(36,35,33),RGB(48,46,42),RGB(231,189,121),RGB(243,239,232),
  RGB(192,185,172),RGB(71,66,58),RGB(61,50,34),RGB(38,29,16),RGB(245,210,154),false};
Palette colors=Light;
Palette system_palette() {
 HIGHCONTRASTW hc{};hc.cbSize=sizeof(hc);
 if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON)){
   return {GetSysColor(COLOR_WINDOW),GetSysColor(COLOR_BTNFACE),GetSysColor(COLOR_HIGHLIGHT),
     GetSysColor(COLOR_WINDOWTEXT),GetSysColor(COLOR_GRAYTEXT),GetSysColor(COLOR_WINDOWTEXT),
     GetSysColor(COLOR_BTNFACE),GetSysColor(COLOR_HIGHLIGHTTEXT),GetSysColor(COLOR_HIGHLIGHT),true};
 }
 if(theme==Theme::Light)return Light;
 if(theme==Theme::Dark)return Dark;
 DWORD value=1,size=sizeof(value);
 if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value==0)return Dark;
 return Light;
}
bool reload_palette() {
 const Palette next=system_palette();
 HBRUSH bg=CreateSolidBrush(next.bg),edit=CreateSolidBrush(next.high?GetSysColor(COLOR_WINDOW):next.card);
 if(!bg||!edit){if(bg)DeleteObject(bg);if(edit)DeleteObject(edit);return false;}
 if(background)DeleteObject(background);
 if(editBackground)DeleteObject(editBackground);
 background=bg;editBackground=edit;colors=next;return true;
}
void refresh_appearance(HWND owner){
 if(!reload_palette())return;
 const wchar_t* labels[]={L"Светлая",L"Тёмная",L"Система"};
 for(unsigned i=0;i<3;++i)if(themeButtons[i]){
   auto label=std::wstring(static_cast<unsigned>(theme)==i?L"✓ ":L"")+labels[i];
   SetWindowTextW(themeButtons[i],label.c_str());
 }
 const HWND windows[]={owner,dictWindow,exclusions_window,journalWindow,wordDiagWindow};
 for(HWND window:windows)if(window&&IsWindow(window))RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
LRESULT paint_background(HWND hwnd,WPARAM wp){
 RECT area{};GetClientRect(hwnd,&area);FillRect(reinterpret_cast<HDC>(wp),&area,background);return TRUE;
}
LRESULT color_control(WPARAM wp,LPARAM lp){
 HDC dc=reinterpret_cast<HDC>(wp);wchar_t cls[16]{};
 GetClassNameW(reinterpret_cast<HWND>(lp),cls,16);
 const bool edit=_wcsicmp(cls,L"Edit")==0;
 SetTextColor(dc,colors.ink);SetBkMode(dc,edit?OPAQUE:TRANSPARENT);
 SetBkColor(dc,edit?(colors.high?GetSysColor(COLOR_WINDOW):colors.card):colors.bg);
 return reinterpret_cast<LRESULT>(edit?editBackground:background);
}
LRESULT draw_button(LPARAM lp){
 auto* d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
 if(!d||d->CtlType!=ODT_BUTTON)return FALSE;
 const bool selection=d->CtlID>=IdThemeLight&&d->CtlID<=IdThemeSystem&&d->CtlID==IdThemeLight+static_cast<unsigned>(theme);
 const bool draftSelection=d->CtlID>=IdDraftWord&&d->CtlID<=IdDraftShortcut&&d->CtlID==IdDraftWord+static_cast<unsigned>(dictKind);
 const bool active=d->CtlID==IdToggle||d->CtlID==IdSaveDictionary||d->CtlID==IdSaveExclusions||selection||draftSelection;
 const bool pressed=(d->itemState&ODS_SELECTED)!=0,disabled=(d->itemState&ODS_DISABLED)!=0;
 const COLORREF fillColor=disabled?colors.subtle:active?(pressed?colors.pressed:colors.accent):(pressed?colors.subtle:colors.card);
 const COLORREF strokeColor=active&&!disabled?colors.accent:colors.line;
 HBRUSH fill=CreateSolidBrush(fillColor);
 HPEN border=CreatePen(PS_SOLID,1,strokeColor);
 FillRect(d->hDC,&d->rcItem,background);
 if(fill&&border){
   HGDIOBJ oldBrush=SelectObject(d->hDC,fill),oldPen=SelectObject(d->hDC,border);
   if(colors.high)Rectangle(d->hDC,d->rcItem.left,d->rcItem.top,d->rcItem.right,d->rcItem.bottom);
   else RoundRect(d->hDC,d->rcItem.left,d->rcItem.top,d->rcItem.right,d->rcItem.bottom,18,18);
   SelectObject(d->hDC,oldBrush);SelectObject(d->hDC,oldPen);
 }
 if(border)DeleteObject(border);if(fill)DeleteObject(fill);
 SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,disabled?colors.muted:active?colors.onAccent:colors.ink);
 HGDIOBJ oldFont=font?SelectObject(d->hDC,font):nullptr;
 RECT r=d->rcItem;InflateRect(&r,-7,-2);wchar_t label[160]{};GetWindowTextW(d->hwndItem,label,160);
 DrawTextW(d->hDC,label,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(d->hDC,&r);}
 if(oldFont)SelectObject(d->hDC,oldFont);return TRUE;
}
std::wstring beside(const wchar_t* name){
 wchar_t buf[MAX_PATH]{};auto n=GetModuleFileNameW(nullptr,buf,MAX_PATH);if(!n||n>=MAX_PATH)return L"";
 std::wstring p(buf,n);auto pos=p.find_last_of(L"\\/");return pos==std::wstring::npos?L"":p.substr(0,pos+1)+name;
}
void launch(HWND owner,const std::wstring& path){if(path.empty()||reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)MessageBoxW(owner,L"Соседний файл не найден или не удалось открыть.",L"CybType",MB_OK|MB_ICONWARNING);}
void refresh(){
 bool on=cybtype::enabled();
 SetWindowTextW(status,on?L"Помощник разрешён · только допустимые текстовые поля":L"Помощник на паузе · ввод не исправляется");
 SetWindowTextW(toggle,on?L"Поставить на паузу":L"Разрешить помощник");
 SetWindowTextW(universal_button,cybtype::universal_mode()?L"Системный режим: вкл.":L"Системный режим: выкл.");
 SetWindowTextW(word_button,cybtype::word_preview()?L"Word: пробный режим вкл.":L"Word: пробный режим выкл.");
 if(diagnosticButton)SetWindowTextW(diagnosticButton,!cybtype::word_preview()&&cybtype::universal_mode()?L"Диагностика ChatGPT":L"Диагностика Word");
 SetWindowTextW(layout_button,cybtype::instant_layout()?L"Смена языка: пробел":cybtype::auto_layout()?L"Смена языка: Enter":L"Автосмена языка: выкл.");
 SetWindowTextW(mode,cybtype::lite_mode()?L"Экономичный режим: вкл.":L"Умный режим: вкл.");
 if(tray){nid.uFlags=NIF_TIP;wcscpy_s(nid.szTip,on?L"CybType — разрешён":L"CybType — пауза");Shell_NotifyIconW(NIM_MODIFY,&nid);}
}
void flip(HWND hwnd){if(!cybtype::set_enabled(permit,!cybtype::enabled()))MessageBoxW(hwnd,L"Не удалось сохранить настройку.",L"CybType",MB_OK|MB_ICONERROR);if(!cybtype::enabled()&&wordDiagWindow)DestroyWindow(wordDiagWindow);refresh();}
HWND add(HWND parent,const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,UINT id=0){
 if(_wcsicmp(cls,L"BUTTON")==0)style|=WS_TABSTOP;
 HWND c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
 SendMessageW(c,WM_SETFONT,(font?reinterpret_cast<WPARAM>(font):reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT))),TRUE);return c;
}
bool read_control(HWND control,std::size_t limit,std::wstring& value){
 if(!control||!IsWindow(control))return false;
 const int n=GetWindowTextLengthW(control);if(n<0||static_cast<std::size_t>(n)>limit)return false;
 std::wstring result(static_cast<std::size_t>(n)+1,L'\0');
 const int got=GetWindowTextW(control,result.data(),n+1);if(got!=n)return false;
 result.resize(static_cast<std::size_t>(got));value=std::move(result);return true;
}
void select_draft_kind(cybtype::DraftKind kind){
 dictKind=kind;
 if(dictValue){
   const bool active=kind==cybtype::DraftKind::Shortcut;
   if(!active)SetWindowTextW(dictValue,L"");
   EnableWindow(dictValue,active?TRUE:FALSE);
 }
 const wchar_t* labels[]={L"Своё слово",L"Не исправлять",L"Сокращение"};
 for(unsigned i=0;i<3;++i)if(dictKindButtons[i]){
   auto label=std::wstring(static_cast<unsigned>(kind)==i?L"✓ ":L"")+labels[i];
   SetWindowTextW(dictKindButtons[i],label.c_str());InvalidateRect(dictKindButtons[i],nullptr,TRUE);
 }
 if(dictFeedback)SetWindowTextW(dictFeedback,L"Добавление меняет только черновик.");
}
void append_guided_draft(){
 std::wstring key,value,draft,line,next;
 if(!read_control(dictKey,40,key)||!read_control(dictValue,79,value)||!read_control(dictEdit,65536,draft)||
    !cybtype::make_draft_line(dictKind,key,value,line)||!cybtype::append_draft_line(draft,line,next)){
   SetWindowTextW(dictFeedback,L"Проверьте слово и замену. Черновик не изменён.");return;
 }
 std::string bytes;std::uint32_t errorLine=0;cybtype::Dictionary check;
 if(!cybtype::wide_to_utf8(next,bytes)||!check.assign(bytes,errorLine)){
   const auto error=errorLine?L"Строка "+std::to_wstring(errorLine)+L" не прошла проверку.":std::wstring(L"Слишком большой или неверный словарь.");
   SetWindowTextW(dictFeedback,error.c_str());return;
 }
 if(!SetWindowTextW(dictEdit,next.c_str())){SetWindowTextW(dictFeedback,L"Не удалось обновить черновик.");return;}
 SetWindowTextW(dictKey,L"");SetWindowTextW(dictValue,L"");
 SendMessageW(dictEdit,EM_SETSEL,next.size(),next.size());SendMessageW(dictEdit,EM_SCROLLCARET,0,0);
 SetWindowTextW(dictFeedback,L"В черновике. Для записи нажмите «Сохранить».");
 SetFocus(dictKey);
}
LRESULT CALLBACK DictionaryWnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:{
   add(hwnd,L"STATIC",L"Личный словарь · только добавленные вами правила",0,16,12,615,23);
   add(hwnd,L"STATIC",L"Добавьте своё слово, запрет или сокращение. Не храните пароли.",0,16,39,615,23);
   dictKindButtons[0]=add(hwnd,L"BUTTON",L"Своё слово",BS_OWNERDRAW,16,66,201,32,IdDraftWord);
   dictKindButtons[1]=add(hwnd,L"BUTTON",L"Не исправлять",BS_OWNERDRAW,224,66,201,32,IdDraftException);
   dictKindButtons[2]=add(hwnd,L"BUTTON",L"Сокращение",BS_OWNERDRAW,432,66,199,32,IdDraftShortcut);
   add(hwnd,L"STATIC",L"Слово / ключ",0,16,109,270,20);
   add(hwnd,L"STATIC",L"Фраза для сокращения",0,310,109,321,20);
   dictKey=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,16,132,280,29,hwnd,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(IdDraftKey)),GetModuleHandleW(nullptr),nullptr);
   dictValue=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,310,132,321,29,hwnd,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(IdDraftValue)),GetModuleHandleW(nullptr),nullptr);
   if(!dictKey||!dictValue)return -1;
   SendMessageW(dictKey,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);SendMessageW(dictValue,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
   SendMessageW(dictKey,EM_SETLIMITTEXT,128,0);SendMessageW(dictValue,EM_SETLIMITTEXT,256,0);
   add(hwnd,L"BUTTON",L"Добавить в черновик",BS_OWNERDRAW,16,173,201,34,IdDraftAdd);
   dictFeedback=add(hwnd,L"STATIC",L"",0,230,174,401,36,IdDraftFeedback);
   add(hwnd,L"STATIC",L"Черновик правил (можно редактировать вручную; # — комментарий)",0,16,219,615,22);
   dictEdit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,16,243,615,222,hwnd,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(IdDraftEditor)),GetModuleHandleW(nullptr),nullptr);
   if(!dictEdit)return -1;
   SendMessageW(dictEdit,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
   SendMessageW(dictEdit,EM_SETLIMITTEXT,65536,0);
   std::string bytes;std::wstring text;auto state=cybtype::read_personal_file(bytes);
   if(state==cybtype::ConfigStatus::Invalid||(state==cybtype::ConfigStatus::Ready&&!cybtype::utf8_to_wide(bytes,text))){
     MessageBoxW(hwnd,L"Файл словаря нельзя безопасно прочитать. Оригинал не изменён.",L"CybType",MB_OK|MB_ICONWARNING);
     return -1;
   }
   dictOpenedState=state;dictOpenedBytes=bytes;
   if(state==cybtype::ConfigStatus::Missing)text=L"# Примеры ниже — комментарии. Уберите #, чтобы добавить правило.\r\n# слово | киберзащита\r\n# запрет | ghbdtn\r\n# сокращение | дбр | Добрый день\r\n";
   // Native EDIT uses CRLF. Normalize LF without doubling existing CRLF.
   std::wstring display;display.reserve(text.size()+32);
   for(size_t i=0;i<text.size();++i){if(text[i]==L'\n'&&(i==0||text[i-1]!=L'\r'))display+=L'\r';display+=text[i];}
   SetWindowTextW(dictEdit,display.c_str());
   add(hwnd,L"STATIC",L"У одинаковых сокращений действует последнее правило.",0,16,473,615,20);
   add(hwnd,L"BUTTON",L"Сохранить",BS_OWNERDRAW,16,498,293,34,IdSaveDictionary);
   add(hwnd,L"BUTTON",L"Отмена",BS_OWNERDRAW,337,498,294,34,IdCancelDictionary);
   select_draft_kind(cybtype::DraftKind::Word);SetFocus(dictKey);return 0;
 }
 case WM_ERASEBKGND:return paint_background(hwnd,wp);
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return color_control(wp,lp);
 case WM_DRAWITEM:return draw_button(lp);
 case WM_COMMAND:
   if(LOWORD(wp)>=IdDraftWord&&LOWORD(wp)<=IdDraftShortcut){
     select_draft_kind(static_cast<cybtype::DraftKind>(LOWORD(wp)-IdDraftWord));return 0;
   }
   if(LOWORD(wp)==IdDraftAdd){append_guided_draft();return 0;}
   if(LOWORD(wp)==IdCancelDictionary){DestroyWindow(hwnd);return 0;}
   if(LOWORD(wp)==IdSaveDictionary){
     std::string current;const auto state=cybtype::read_personal_file(current);
     if(state!=dictOpenedState||current!=dictOpenedBytes){
       SetWindowTextW(dictFeedback,L"Файл изменился извне. Черновик не записан.");
       MessageBoxW(hwnd,L"Словарь изменён после открытия. Скопируйте нужные строки черновика, закройте окно и откройте словарь снова. Чужие изменения не перезаписаны.",L"CybType",MB_OK|MB_ICONWARNING);return 0;
     }
     int n=GetWindowTextLengthW(dictEdit);
     if(n<0||n>65536){MessageBoxW(hwnd,L"Словарь слишком большой.",L"CybType",MB_OK|MB_ICONWARNING);return 0;}
     std::wstring buffer(static_cast<size_t>(n)+1,L'\0');int got=GetWindowTextW(dictEdit,buffer.data(),n+1);buffer.resize(got);
     std::string bytes;std::uint32_t line=0;
     if(!cybtype::wide_to_utf8(buffer,bytes)||!cybtype::save_personal_file(bytes,line)){
       auto message=line?L"Неверное правило в строке "+std::to_wstring(line)+L". Исходный словарь сохранён без изменений.":std::wstring(L"Не удалось сохранить словарь. Проверьте формат и лимит 64 КБ.");
       MessageBoxW(hwnd,message.c_str(),L"CybType",MB_OK|MB_ICONWARNING);return 0;
     }
     MessageBoxW(hwnd,L"Словарь сохранён локально. Новые правила вступят в силу при следующем вводе.",L"CybType",MB_OK|MB_ICONINFORMATION);
     DestroyWindow(hwnd);return 0;
   }break;
 case WM_CLOSE:DestroyWindow(hwnd);return 0;
 case WM_DESTROY:dictWindow=nullptr;dictEdit=nullptr;dictKey=dictValue=dictFeedback=nullptr;for(auto& b:dictKindButtons)b=nullptr;dictOpenedBytes.clear();dictOpenedState=cybtype::ConfigStatus::Invalid;return 0;
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
void open_dictionary(HWND owner){
 if(dictWindow&&IsWindow(dictWindow)){ShowWindow(dictWindow,SW_SHOW);SetForegroundWindow(dictWindow);return;}
 WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=DictionaryWnd;cls.lpszClassName=L"CybTypeDictionary";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=nullptr;
 if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 auto w=CreateWindowW(cls.lpszClassName,L"CybType — личный словарь",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
                    CW_USEDEFAULT,CW_USEDEFAULT,665,590,owner,nullptr,cls.hInstance,nullptr);
 if(w){dictWindow=w;ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(dictKey);}
}
LRESULT CALLBACK ExclusionsWnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:{
   add(hwnd,L"STATIC",L"Исключения приложений",0,16,12,615,25);
   add(hwnd,L"STATIC",L"Один файл .exe на строку (только имя, без пути). Регистр не важен. Строки с # — комментарии. Не храните здесь данные документов.",0,16,44,615,52);
   exclusions_edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,16,100,615,250,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
   if(!exclusions_edit)return -1;
   SendMessageW(exclusions_edit,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
   SendMessageW(exclusions_edit,EM_SETLIMITTEXT,65536,0);
   std::string bytes;std::wstring words;auto state=cybtype::read_exclusions_file(bytes);
   if(state==cybtype::ConfigStatus::Invalid||(state==cybtype::ConfigStatus::Ready&&!cybtype::utf8_to_wide(bytes,words))){
     MessageBoxW(hwnd,L"Файл исключений недоступен. Исходный файл не изменён.",L"CybType",MB_OK|MB_ICONWARNING);return -1;
   }
   exclusionsOpenedState=state;exclusionsOpenedBytes=bytes;
   if(state==cybtype::ConfigStatus::Missing)words=L"# Примеры: уберите # у нужного приложения.\r\n# chrome.exe\r\n# game.exe\r\n";
   std::wstring display;display.reserve(words.size()+32);
   for(size_t i=0;i<words.size();++i){if(words[i]==L'\n'&&(i==0||words[i-1]!=L'\r'))display+=L'\r';display+=words[i];}
   SetWindowTextW(exclusions_edit,display.c_str());
   add(hwnd,L"BUTTON",L"Сохранить исключения",BS_OWNERDRAW,16,365,293,33,IdSaveExclusions);
   add(hwnd,L"BUTTON",L"Отмена",BS_OWNERDRAW,337,365,294,33,IdCancelExclusions);
   SetFocus(exclusions_edit);return 0;
 }
 case WM_ERASEBKGND:return paint_background(hwnd,wp);
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return color_control(wp,lp);
 case WM_DRAWITEM:return draw_button(lp);
 case WM_COMMAND:
   if(LOWORD(wp)==IdCancelExclusions){DestroyWindow(hwnd);return 0;}
   if(LOWORD(wp)==IdSaveExclusions){
     std::string current;const auto state=cybtype::read_exclusions_file(current);
     if(state!=exclusionsOpenedState||current!=exclusionsOpenedBytes){
       MessageBoxW(hwnd,L"Файл исключений изменён после открытия. Скопируйте нужные строки, закройте окно и откройте исключения снова. Чужие изменения не перезаписаны.",L"CybType",MB_OK|MB_ICONWARNING);return 0;
     }
     const int n=GetWindowTextLengthW(exclusions_edit);
     if(n<0||n>65536)return 0;
     std::wstring buffer(static_cast<size_t>(n)+1,L'\0');int got=GetWindowTextW(exclusions_edit,buffer.data(),n+1);buffer.resize(got);
     std::string bytes;std::uint32_t line=0;
     if(!cybtype::wide_to_utf8(buffer,bytes)||!cybtype::save_exclusions_file(bytes,line)){
       auto message=line?L"Неверное имя .exe в строке "+std::to_wstring(line)+L". Исходный файл сохранён.":std::wstring(L"Не удалось сохранить исключения.");
       MessageBoxW(hwnd,message.c_str(),L"CybType",MB_OK|MB_ICONWARNING);return 0;
     }
     MessageBoxW(hwnd,L"Исключения сохранены локально. Они действуют во всех режимах после обновления настроек.",L"CybType",MB_OK|MB_ICONINFORMATION);DestroyWindow(hwnd);return 0;
   }break;
 case WM_CLOSE:DestroyWindow(hwnd);return 0;
 case WM_DESTROY:exclusions_window=exclusions_edit=nullptr;exclusionsOpenedBytes.clear();exclusionsOpenedState=cybtype::ConfigStatus::Invalid;return 0;
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
void open_exclusions(HWND owner){
 if(exclusions_window&&IsWindow(exclusions_window)){ShowWindow(exclusions_window,SW_SHOW);SetForegroundWindow(exclusions_window);return;}
 WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=ExclusionsWnd;cls.lpszClassName=L"CybTypeExclusions";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=nullptr;
 if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 HWND w=CreateWindowW(cls.lpszClassName,L"CybType — исключения приложений",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
                    CW_USEDEFAULT,CW_USEDEFAULT,665,450,owner,nullptr,cls.hInstance,nullptr);
 if(w){exclusions_window=w;ShowWindow(w,SW_SHOW);SetForegroundWindow(w);SetFocus(exclusions_edit);}
}
void refresh_journal(){
 cybtype::JournalData data{};
 if(!journal.snapshot(data)){
   SetWindowTextW(journalStatus,L"Журнал недоступен. Перезапустите панель.");
   EnableWindow(journalToggle,FALSE);return;
 }
 const wchar_t* labels[]={L"Исправление раскладки",L"Исправление текста",L"Подсказка Tab",L"Отмена"};
 auto n=[&](size_t i){return std::to_wstring(data.totals[i]);};
 auto counts=L"Раскладка: "+n(0)+L"  •  Текст: "+n(1)+L"  •  Tab: "+n(2)+L"  •  Отмены: "+n(3);
 SetWindowTextW(journalStatus,counts.c_str());
 SetWindowTextW(journalToggle,data.enabled?L"Отключить и очистить":L"Включить журнал сеанса");
 std::wstring events;
 for(DWORD i=0;i<data.size;++i){
   const auto& e=data.entries[(data.next+cybtype::JournalLimit-1-i)%cybtype::JournalLimit];
   if(e.kind>=static_cast<DWORD>(cybtype::JournalKind::Count))continue;
   wchar_t time[32]{};swprintf_s(time,L"%02u:%02u:%02u",unsigned(e.time.wHour),unsigned(e.time.wMinute),unsigned(e.time.wSecond));
   events+=time;events+=L"   ";events+=labels[e.kind];events+=L"\r\n";
 }
 if(events.empty())events=L"Нет событий.";
 if(GetWindowTextLengthW(journalList)==static_cast<int>(events.size())){
   std::wstring old(events.size()+1,L'\0');int got=GetWindowTextW(journalList,old.data(),static_cast<int>(old.size()));old.resize(got);
   if(old==events)return;
 }
 SetWindowTextW(journalList,events.c_str());
}
LRESULT CALLBACK JournalWnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:
   add(hwnd,L"STATIC",L"Журнал исправлений · статистика текущего сеанса",0,16,12,615,25);
   add(hwnd,L"STATIC",L"По умолчанию выключен. Только время и тип успешной правки. Слова, фразы, содержимое полей и имена приложений не записываются.",0,16,44,615,52);
   journalStatus=add(hwnd,L"STATIC",L"",0,16,102,615,27);
   journalToggle=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,16,136,296,33,IdJournalToggle);
   add(hwnd,L"BUTTON",L"Очистить статистику и журнал",BS_OWNERDRAW,329,136,302,33,IdJournalClear);
   journalList=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,16,181,615,232,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
   if(!journalList)return -1;
   SendMessageW(journalList,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
   add(hwnd,L"STATIC",L"Последние 100 событий. Счётчики — за сеанс. Ничего не сохраняется в файл.",0,16,423,615,25);
   refresh_journal();SetTimer(hwnd,1,1000,nullptr);return 0;
 case WM_ERASEBKGND:return paint_background(hwnd,wp);
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return color_control(wp,lp);
 case WM_DRAWITEM:return draw_button(lp);
 case WM_TIMER:refresh_journal();return 0;
 case WM_COMMAND:
   if(LOWORD(wp)==IdJournalToggle||LOWORD(wp)==IdJournalClear){
     cybtype::JournalData data{};
     if(!journal.snapshot(data)||!journal.reset(LOWORD(wp)==IdJournalToggle?!data.enabled:data.enabled!=0))
       MessageBoxW(hwnd,L"Не удалось изменить журнал. Попробуйте ещё раз.",L"CybType",MB_OK|MB_ICONWARNING);
     refresh_journal();return 0;
   }break;
 case WM_CLOSE:DestroyWindow(hwnd);return 0;
 case WM_DESTROY:KillTimer(hwnd,1);journalWindow=journalStatus=journalToggle=journalList=nullptr;return 0;
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
void open_journal(HWND owner){
 if(journalWindow&&IsWindow(journalWindow)){ShowWindow(journalWindow,SW_SHOW);SetForegroundWindow(journalWindow);return;}
 WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=JournalWnd;cls.lpszClassName=L"CybTypeJournal";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=nullptr;
 if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 journalWindow=CreateWindowW(cls.lpszClassName,L"CybType — журнал и статистика",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
                    CW_USEDEFAULT,CW_USEDEFAULT,665,500,owner,nullptr,cls.hInstance,nullptr);
 if(journalWindow){ShowWindow(journalWindow,SW_SHOW);SetForegroundWindow(journalWindow);}
}
void refresh_word_diag(){
 if(!wordDiagText)return;
 cybtype::WordDiagSnapshot data{};
 if(!wordDiag.snapshot(data)){
   const std::wstring unavailable=L"Диагностика недоступна.";
   if(renderedWordDiag!=unavailable){renderedWordDiag=unavailable;SetWindowTextW(wordDiagText,renderedWordDiag.c_str());RedrawWindow(wordDiagText,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE);}
   return;
 }
 std::wstring report=L"Последний этап: ";
 report+=data.last?cybtype::diagnostic_stage_label(diagTarget,static_cast<cybtype::WordStage>(data.last-1)):
   (diagTarget==cybtype::DiagnosticTarget::ChatGPT?L"Нет событий ChatGPT. Заново выберите профиль CybType в тестовом поле.":L"Нет событий Word. После включения режима заново выберите профиль CybType.");
 report+=L"\r\n\r\nОтмеченные этапы (без текста и счётчиков):\r\n";
 for(DWORD i=0;i<cybtype::WordStageCount;++i){
   const auto stage=static_cast<cybtype::WordStage>(i);
   if(data.has(stage)){report+=L"• ";report+=cybtype::diagnostic_stage_label(diagTarget,stage);report+=L"\r\n";}
 }
 // Avoid repainting/resetting the scroll position for identical stage flags.
 if(renderedWordDiag==report)return;
 renderedWordDiag=std::move(report);
 SetWindowTextW(wordDiagText,renderedWordDiag.c_str());
 RedrawWindow(wordDiagText,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE);
}
LRESULT CALLBACK WordDiagWnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:{
   if(!wordDiag.open(diagTarget)){MessageBoxW(hwnd,L"Не удалось открыть сеанс диагностики.",L"CybType",MB_OK|MB_ICONWARNING);return -1;}
   add(hwnd,L"STATIC",diagTarget==cybtype::DiagnosticTarget::ChatGPT?
   L"Только пустое тестовое поле ChatGPT Desktop. Выберите профиль CybType, наберите ghbdtn и пробел НЕ отправляя сообщение. Сотрите черновик. Текст, клавиши и время не записываются.":
   L"Только пустой тестовый документ Word. Заново выберите профиль CybType через Win+Space, наберите ghbdtn и пробел, затем вернитесь сюда. Текст, клавиши и время не записываются.",0,16,12,615,75);
   wordDiagText=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,16,92,615,265,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
   if(!wordDiagText){wordDiag.close();return -1;}
   SendMessageW(wordDiagText,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
   add(hwnd,L"BUTTON",L"Сбросить этапы",BS_OWNERDRAW,16,369,300,35,IdWordDiagReset);
   add(hwnd,L"BUTTON",L"Закрыть диагностику",BS_OWNERDRAW,331,369,300,35,IdWordDiagClose);
   SetTimer(hwnd,1,500,nullptr);refresh_word_diag();return 0;
 }
 case WM_TIMER:
   if(!cybtype::enabled()||!cybtype::diagnostic_session_enabled(diagTarget)){DestroyWindow(hwnd);return 0;}
   refresh_word_diag();return 0;
 case WM_ERASEBKGND:return paint_background(hwnd,wp);
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return color_control(wp,lp);
 case WM_DRAWITEM:return draw_button(lp);
 case WM_COMMAND:
   if(LOWORD(wp)==IdWordDiagReset){wordDiag.reset();refresh_word_diag();return 0;}
   if(LOWORD(wp)==IdWordDiagClose){DestroyWindow(hwnd);return 0;}
   break;
 case WM_CLOSE:DestroyWindow(hwnd);return 0;
 case WM_DESTROY:KillTimer(hwnd,1);wordDiag.close();renderedWordDiag.clear();wordDiagWindow=wordDiagText=nullptr;return 0;
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
void open_word_diag(HWND owner){
 if(wordDiagWindow&&IsWindow(wordDiagWindow)){ShowWindow(wordDiagWindow,SW_SHOW);SetForegroundWindow(wordDiagWindow);return;}
 diagTarget=cybtype::word_preview()?cybtype::DiagnosticTarget::Word:
   cybtype::universal_mode()?cybtype::DiagnosticTarget::ChatGPT:cybtype::DiagnosticTarget::Word;
 if(!cybtype::enabled()||!cybtype::diagnostic_session_enabled(diagTarget)){MessageBoxW(owner,L"Сначала разрешите помощник и включите пробный режим Word или Системный режим только для тестового поля.",L"CybType",MB_OK|MB_ICONINFORMATION);return;}
 const bool chat=diagTarget==cybtype::DiagnosticTarget::ChatGPT;
 if(MessageBoxW(owner,chat?L"Запустить диагностику только для установленного ChatGPT Desktop? Используйте пустой черновик и не отправляйте сообщение. Только этапы допуска и обработки: без текста, клавиш, счётчиков, времени и записи на диск. Закрытие окна прекращает диагностику.":
   L"Запустить диагностику исключительно на тестовом документе Word? Отмечаются только этапы допуска и обработки, без текста, клавиш, счётчиков, времени и записи на диск. Закрытие окна прекращает диагностику.",L"CybType",MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)!=IDYES)return;
 WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=WordDiagWnd;cls.lpszClassName=L"CybTypeWordDiagnostic";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=nullptr;
 if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 wordDiagWindow=CreateWindowW(cls.lpszClassName,chat?L"CybType — диагностика ChatGPT":L"CybType — диагностика Word",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
                    CW_USEDEFAULT,CW_USEDEFAULT,665,465,owner,nullptr,cls.hInstance,nullptr);
 if(wordDiagWindow){ShowWindow(wordDiagWindow,SW_SHOW);SetForegroundWindow(wordDiagWindow);}
}
LRESULT CALLBACK Wnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:{
   HWND title=add(hwnd,L"STATIC",L"CybType",0,18,16,145,30);
   themeButtons[0]=add(hwnd,L"BUTTON",L"Светлая",BS_OWNERDRAW,178,14,92,34,IdThemeLight);
   themeButtons[1]=add(hwnd,L"BUTTON",L"Тёмная",BS_OWNERDRAW,276,14,92,34,IdThemeDark);
   themeButtons[2]=add(hwnd,L"BUTTON",L"Система",BS_OWNERDRAW,374,14,103,34,IdThemeSystem);
   if(headingFont)SendMessageW(title,WM_SETFONT,reinterpret_cast<WPARAM>(headingFont),TRUE);
   status=add(hwnd,L"STATIC",L"",0,18,54,455,40);
   toggle=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,100,225,36,IdToggle);
   add(hwnd,L"BUTTON",L"Настройки языков Windows",BS_OWNERDRAW,252,100,225,36,IdSettings);
   add(hwnd,L"BUTTON",L"Проверить нативный ввод",BS_OWNERDRAW,18,148,225,36,IdProbe);
   add(hwnd,L"BUTTON",L"Редактор и слепая печать",BS_OWNERDRAW,252,148,225,36,IdDashboard);
   mode=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,196,225,36,IdMode);
   add(hwnd,L"BUTTON",L"Словарь и сокращения",BS_OWNERDRAW,252,196,225,36,IdDictionary);
   add(hwnd,L"BUTTON",L"Журнал и статистика",BS_OWNERDRAW,18,244,225,36,IdJournal);
   layout_button=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,252,244,225,36,IdLayout);
   EnableWindow(layout_button,layout_event!=nullptr&&instant_event!=nullptr);
   word_button=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,292,225,36,IdWord);
   diagnosticButton=add(hwnd,L"BUTTON",L"Диагностика Word",BS_OWNERDRAW,252,292,225,36,IdWordDiag);
   EnableWindow(word_button,word_event!=nullptr);
   universal_button=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,340,225,36,IdUniversal);
   EnableWindow(universal_button,universal_event!=nullptr);
   add(hwnd,L"BUTTON",L"Исключения приложений",BS_OWNERDRAW,252,340,225,36,IdExclusions);
   add(hwnd,L"STATIC",L"Выберите профиль CybType через Win+Space.\r\nПилот: Блокнот и тестовое окно с обычным InputScope.\r\nF8, Ctrl+Alt+Z или двойной Shift — отмена правки.\r\nТема и доступ: сеанс. Без записи текста и сети.",0,18,389,455,91);
   add(hwnd,L"BUTTON",L"Закрыть панель и поставить на паузу",BS_OWNERDRAW,18,486,459,35,IdExit);
   nid.cbSize=sizeof(nid);nid.hWnd=hwnd;nid.uID=1;nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;nid.uCallbackMessage=TrayMsg;
   nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wcscpy_s(nid.szTip,L"CybType");
   tray=Shell_NotifyIconW(NIM_ADD,&nid)!=FALSE;refresh();refresh_appearance(hwnd);return 0;}
 case WM_ERASEBKGND:return paint_background(hwnd,wp);
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return color_control(wp,lp);
 case WM_DRAWITEM:return draw_button(lp);
 case WM_COMMAND:
   switch(LOWORD(wp)){
   case IdThemeLight:case IdThemeDark:case IdThemeSystem:
     theme=static_cast<Theme>(LOWORD(wp)-IdThemeLight);refresh_appearance(hwnd);break;
   case IdToggle:flip(hwnd);break;
   case IdMode:if(!cybtype::set_enabled(lite,!cybtype::lite_mode()))MessageBoxW(hwnd,L"Не удалось сменить режим.",L"CybType",MB_OK|MB_ICONERROR);refresh();break;
   case IdDictionary:open_dictionary(hwnd);break;
   case IdJournal:open_journal(hwnd);break;
   case IdWordDiag:open_word_diag(hwnd);break;
   case IdExclusions:open_exclusions(hwnd);break;
   case IdUniversal:{
     const bool on=!cybtype::universal_mode();
     if(on&&MessageBoxW(hwnd,L"Системный режим — пробный: только явно обычные текстовые поля. Не все приложения совместимы. Не используйте конфиденциальные документы при тестировании. Включить на текущий сеанс?",L"CybType",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)break;
     if(!cybtype::set_enabled(universal_event,on))MessageBoxW(hwnd,L"Настройка недоступна.",L"CybType",MB_OK|MB_ICONWARNING);
     if(!on&&wordDiagWindow&&diagTarget==cybtype::DiagnosticTarget::ChatGPT)DestroyWindow(wordDiagWindow);
     refresh();break;
   }
   case IdWord:{
     const bool on=!cybtype::word_preview();
     if(on&&MessageBoxW(hwnd,L"Работа исправлений в Word ещё не подтверждена. Проверяются только обычные редактируемые области; остальные пропускаются. Только тестовые документы в изолированной среде. Не используйте рабочие документы. После включения выберите обычную раскладку, затем профиль CybType заново. Разрешить пробный режим текущего сеанса?",L"CybType",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)break;
     if(!cybtype::set_enabled(word_event,on))MessageBoxW(hwnd,L"Настройка недоступна.",L"CybType",MB_OK|MB_ICONWARNING);
     if(!on&&wordDiagWindow&&diagTarget==cybtype::DiagnosticTarget::Word)DestroyWindow(wordDiagWindow);
     refresh();break;
   }
   case IdLayout:{
     bool ok=false;
     if(!cybtype::auto_layout())ok=cybtype::set_enabled(instant_event,true)&&cybtype::set_enabled(layout_event,true);
     else if(cybtype::instant_layout())ok=cybtype::set_enabled(instant_event,false);
     else ok=cybtype::set_enabled(layout_event,false);
     if(!ok)MessageBoxW(hwnd,L"Настройка недоступна.",L"CybType",MB_OK|MB_ICONWARNING);
     refresh();break;
   }
   case IdSettings:launch(hwnd,L"ms-settings:regionlanguage");break;
   case IdProbe:launch(hwnd,beside(L"CybTypeTsfProbe.exe"));break;
   case IdDashboard:launch(hwnd,beside(L"CybType.html"));break;
   case IdOpen:ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();break;
   case IdExit:cybtype::set_enabled(permit,false);if(wordDiagWindow)DestroyWindow(wordDiagWindow);if(dictWindow)DestroyWindow(dictWindow);if(journalWindow)DestroyWindow(journalWindow);if(exclusions_window)DestroyWindow(exclusions_window);DestroyWindow(hwnd);break;
   }return 0;
 case WM_SETTINGCHANGE:case WM_SYSCOLORCHANGE:case WM_THEMECHANGED:
   refresh_appearance(hwnd);return 0;
 case TrayMsg:
   if(lp==WM_LBUTTONUP){ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();}
   if(lp==WM_RBUTTONUP){POINT pos{};GetCursorPos(&pos);HMENU menu=CreatePopupMenu();
     AppendMenuW(menu,MF_STRING,IdOpen,L"Открыть панель");AppendMenuW(menu,MF_STRING,IdToggle,cybtype::enabled()?L"Пауза":L"Разрешить");
     AppendMenuW(menu,MF_STRING,IdDictionary,L"Личный словарь");AppendMenuW(menu,MF_STRING,IdJournal,L"Журнал и статистика");AppendMenuW(menu,MF_STRING,IdExclusions,L"Исключения приложений");
     AppendMenuW(menu,MF_STRING,IdMode,cybtype::lite_mode()?L"Умный режим":L"Экономичный режим");
     AppendMenuW(menu,MF_STRING,IdExit,L"Выход и пауза");SetForegroundWindow(hwnd);
     TrackPopupMenu(menu,TPM_BOTTOMALIGN|TPM_RIGHTBUTTON,pos.x,pos.y,0,hwnd,nullptr);DestroyMenu(menu);
   }return 0;
 case WM_CLOSE:if(wordDiagWindow)DestroyWindow(wordDiagWindow);if(tray){ShowWindow(hwnd,SW_HIDE);return 0;}cybtype::set_enabled(permit,false);DestroyWindow(hwnd);return 0;
 case WM_DESTROY:cybtype::set_enabled(permit,false);if(tray)Shell_NotifyIconW(NIM_DELETE,&nid);PostQuitMessage(0);return 0;
 }return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return 1;
 struct ComGuard{~ComGuard(){CoUninitialize();}} guard;
 permit=cybtype::create_control_event();
 if(!permit){MessageBoxW(nullptr,L"Панель уже запущена или не удалось создать разрешение текущего сеанса.",L"CybType",MB_OK|MB_ICONINFORMATION);return 1;}
 lite=cybtype::create_mode_event();
 if(!lite){CloseHandle(permit);MessageBoxW(nullptr,L"Не удалось создать настройки режима сеанса.",L"CybType",MB_OK|MB_ICONERROR);return 1;}
 layout_event=cybtype::create_layout_event();instant_event=cybtype::create_instant_event();word_event=cybtype::create_word_event();universal_event=cybtype::create_universal_event();
 journal.open(); // Optional: correction works even if journal IPC is unavailable.
 font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
 headingFont=CreateFontW(-23,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
 if(!reload_palette()){CloseHandle(permit);CloseHandle(lite);if(headingFont)DeleteObject(headingFont);if(font)DeleteObject(font);return 1;}
 WNDCLASSW cls{};cls.lpfnWndProc=Wnd;cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=nullptr;cls.lpszClassName=L"CybTypeControlPreview";
 if(!RegisterClassW(&cls)){CloseHandle(permit);CloseHandle(lite);if(headingFont)DeleteObject(headingFont);DeleteObject(font);DeleteObject(background);DeleteObject(editBackground);return 1;}
 // Display only the validated installer folder identity, never the path.
 wchar_t executable[1024]{};
 const DWORD length=GetModuleFileNameW(nullptr,executable,static_cast<DWORD>(sizeof(executable)/sizeof(executable[0])));
 const auto build=(length&&length<sizeof(executable)/sizeof(executable[0]))?cybtype::installed_build_id(std::wstring_view(executable,length)):std::wstring_view{};
 const std::wstring caption=build.empty()?L"CybType — локальный предпросмотр":L"CybType — сборка "+std::wstring(build);
 HWND hwnd=CreateWindowW(cls.lpszClassName,caption.c_str(),WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,520,586,nullptr,nullptr,instance,nullptr);
 if(!hwnd){CloseHandle(permit);CloseHandle(lite);if(headingFont)DeleteObject(headingFont);DeleteObject(font);DeleteObject(background);DeleteObject(editBackground);return 2;}ShowWindow(hwnd,show);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){
   if(msg.message==WM_KEYDOWN&&msg.wParam==VK_TAB&&!(GetKeyState(VK_CONTROL)&0x8000)){
     HWND active=GetAncestor(msg.hwnd,GA_ROOT);
     if(active&&(active==hwnd||active==dictWindow||active==exclusions_window||active==journalWindow||active==wordDiagWindow)&&IsDialogMessageW(active,&msg))continue;
   }
   TranslateMessage(&msg);DispatchMessageW(&msg);
 }cybtype::set_enabled(permit,false);CloseHandle(permit);if(layout_event){cybtype::set_enabled(layout_event,false);CloseHandle(layout_event);}if(instant_event){cybtype::set_enabled(instant_event,false);CloseHandle(instant_event);}if(word_event){cybtype::set_enabled(word_event,false);CloseHandle(word_event);}if(universal_event){cybtype::set_enabled(universal_event,false);CloseHandle(universal_event);}cybtype::set_enabled(lite,false);CloseHandle(lite);if(headingFont)DeleteObject(headingFont);DeleteObject(font);DeleteObject(background);DeleteObject(editBackground);return static_cast<int>(msg.wParam);
}
