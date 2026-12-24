#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include "settings.hpp"
namespace {
constexpr UINT TrayMsg=WM_APP+10;constexpr UINT IdToggle=101,IdOpen=102,IdSettings=103,IdProbe=104,IdExit=105,IdDashboard=106,IdMode=107;
HWND status=nullptr,toggle=nullptr,mode=nullptr;NOTIFYICONDATAW nid{};bool tray=false;
HANDLE permit=nullptr,lite=nullptr;HFONT font=nullptr;HBRUSH background=nullptr;
constexpr COLORREF Bg=RGB(13,25,40),Card=RGB(24,43,59),Accent=RGB(37,194,181),Ink=RGB(222,239,244);
std::wstring beside(const wchar_t* name){
 wchar_t buf[MAX_PATH]{};auto n=GetModuleFileNameW(nullptr,buf,MAX_PATH);if(!n||n>=MAX_PATH)return L"";
 std::wstring p(buf,n);auto pos=p.find_last_of(L"\\/");return pos==std::wstring::npos?L"":p.substr(0,pos+1)+name;
}
void launch(HWND owner,const std::wstring& path){if(path.empty()||reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)MessageBoxW(owner,L"Соседний файл не найден или не удалось открыть.",L"CybType",MB_OK|MB_ICONWARNING);}
void refresh(){
 bool on=cybtype::enabled();
 SetWindowTextW(status,on?L"Помощник разрешён · только допустимые текстовые поля":L"Помощник на паузе · ввод не исправляется");
 SetWindowTextW(toggle,on?L"Поставить на паузу":L"Разрешить помощник");
 SetWindowTextW(mode,cybtype::lite_mode()?L"Экономичный режим: вкл.":L"Умный режим: вкл.");
 if(tray){nid.uFlags=NIF_TIP;wcscpy_s(nid.szTip,on?L"CybType — разрешён":L"CybType — пауза");Shell_NotifyIconW(NIM_MODIFY,&nid);}
}
void flip(HWND hwnd){if(!cybtype::set_enabled(permit,!cybtype::enabled()))MessageBoxW(hwnd,L"Не удалось сохранить настройку.",L"CybType",MB_OK|MB_ICONERROR);refresh();}
HWND add(HWND parent,const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,UINT id=0){
 HWND c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
 SendMessageW(c,WM_SETFONT,(font?reinterpret_cast<WPARAM>(font):reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT))),TRUE);return c;
}
LRESULT CALLBACK Wnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:
   add(hwnd,L"STATIC",L"CybType  •  Windows Native Preview",0,18,18,445,30);
   status=add(hwnd,L"STATIC",L"",0,18,54,455,40);
   toggle=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,100,225,36,IdToggle);
   add(hwnd,L"BUTTON",L"Настройки языков Windows",BS_OWNERDRAW,252,100,225,36,IdSettings);
   add(hwnd,L"BUTTON",L"Проверить нативный ввод",BS_OWNERDRAW,18,148,225,36,IdProbe);
   add(hwnd,L"BUTTON",L"Редактор и слепая печать",BS_OWNERDRAW,252,148,225,36,IdDashboard);
   mode=add(hwnd,L"BUTTON",L"",BS_OWNERDRAW,18,196,459,36,IdMode);
   add(hwnd,L"STATIC",L"Выберите профиль CybType через Win+Space.\r\nПилот: Блокнот, WordPad и тестовое окно с обычным InputScope.\r\nF8 или Ctrl+Alt+Z — отмена своей последней правки.\r\nТолько текущий сеанс. Без записи текста, без сети.",0,18,245,455,91);
   add(hwnd,L"BUTTON",L"Закрыть панель и поставить на паузу",BS_OWNERDRAW,18,342,459,35,IdExit);
   nid.cbSize=sizeof(nid);nid.hWnd=hwnd;nid.uID=1;nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;nid.uCallbackMessage=TrayMsg;
   nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wcscpy_s(nid.szTip,L"CybType");
   tray=Shell_NotifyIconW(NIM_ADD,&nid)!=FALSE;refresh();return 0;
 case WM_CTLCOLORSTATIC:
   SetTextColor(reinterpret_cast<HDC>(wp),Ink);SetBkMode(reinterpret_cast<HDC>(wp),TRANSPARENT);
   return reinterpret_cast<LRESULT>(background);
 case WM_DRAWITEM:{
   auto* d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
   if(!d||d->CtlType!=ODT_BUTTON)return FALSE;
   const bool active=d->CtlID==IdToggle,pressed=(d->itemState&ODS_SELECTED)!=0;
   HBRUSH fill=CreateSolidBrush(active?(pressed?RGB(28,148,142):Accent):(pressed?RGB(40,70,88):Card));
   FillRect(d->hDC,&d->rcItem,fill);DeleteObject(fill);
   SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,active?Bg:Ink);
   RECT r=d->rcItem;wchar_t label[160]{};GetWindowTextW(d->hwndItem,label,160);
   DrawTextW(d->hDC,label,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
   if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(d->hDC,&r);}return TRUE;
 }
 case WM_COMMAND:
   switch(LOWORD(wp)){
   case IdToggle:flip(hwnd);break;
   case IdMode:if(!cybtype::set_enabled(lite,!cybtype::lite_mode()))MessageBoxW(hwnd,L"Не удалось сменить режим.",L"CybType",MB_OK|MB_ICONERROR);refresh();break;
   case IdSettings:launch(hwnd,L"ms-settings:regionlanguage");break;
   case IdProbe:launch(hwnd,beside(L"CybTypeTsfProbe.exe"));break;
   case IdDashboard:launch(hwnd,beside(L"CybType.html"));break;
   case IdOpen:ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();break;
   case IdExit:cybtype::set_enabled(permit,false);DestroyWindow(hwnd);break;
   }return 0;
 case TrayMsg:
   if(lp==WM_LBUTTONUP){ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();}
   if(lp==WM_RBUTTONUP){POINT pos{};GetCursorPos(&pos);HMENU menu=CreatePopupMenu();
     AppendMenuW(menu,MF_STRING,IdOpen,L"Открыть панель");AppendMenuW(menu,MF_STRING,IdToggle,cybtype::enabled()?L"Пауза":L"Разрешить");
     AppendMenuW(menu,MF_STRING,IdMode,cybtype::lite_mode()?L"Умный режим":L"Экономичный режим");
     AppendMenuW(menu,MF_STRING,IdExit,L"Выход и пауза");SetForegroundWindow(hwnd);
     TrackPopupMenu(menu,TPM_BOTTOMALIGN|TPM_RIGHTBUTTON,pos.x,pos.y,0,hwnd,nullptr);DestroyMenu(menu);
   }return 0;
 case WM_CLOSE:if(tray){ShowWindow(hwnd,SW_HIDE);return 0;}cybtype::set_enabled(permit,false);DestroyWindow(hwnd);return 0;
 case WM_DESTROY:cybtype::set_enabled(permit,false);if(tray)Shell_NotifyIconW(NIM_DELETE,&nid);PostQuitMessage(0);return 0;
 }return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
 permit=cybtype::create_control_event();
 if(!permit){MessageBoxW(nullptr,L"Панель уже запущена или не удалось создать разрешение текущего сеанса.",L"CybType",MB_OK|MB_ICONINFORMATION);return 1;}
 lite=cybtype::create_mode_event();
 if(!lite){CloseHandle(permit);MessageBoxW(nullptr,L"Не удалось создать настройки режима сеанса.",L"CybType",MB_OK|MB_ICONERROR);return 1;}
 font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
 background=CreateSolidBrush(Bg);
 WNDCLASSW cls{};cls.lpfnWndProc=Wnd;cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=background;cls.lpszClassName=L"CybTypeControlPreview";
 if(!RegisterClassW(&cls)){CloseHandle(permit);CloseHandle(lite);DeleteObject(font);DeleteObject(background);return 1;}
 HWND hwnd=CreateWindowW(cls.lpszClassName,L"CybType — панель управления (Preview)",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,520,440,nullptr,nullptr,instance,nullptr);
 if(!hwnd){CloseHandle(permit);CloseHandle(lite);DeleteObject(font);DeleteObject(background);return 2;}ShowWindow(hwnd,show);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}cybtype::set_enabled(permit,false);CloseHandle(permit);cybtype::set_enabled(lite,false);CloseHandle(lite);DeleteObject(font);DeleteObject(background);return static_cast<int>(msg.wParam);
}
