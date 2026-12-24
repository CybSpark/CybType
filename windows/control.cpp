#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include "settings.hpp"
namespace {
constexpr UINT TrayMsg=WM_APP+10;constexpr UINT IdToggle=101,IdOpen=102,IdSettings=103,IdProbe=104,IdExit=105,IdDashboard=106;
HWND status=nullptr,toggle=nullptr;NOTIFYICONDATAW nid{};bool tray=false;
std::wstring beside(const wchar_t* name){
 wchar_t buf[MAX_PATH]{};auto n=GetModuleFileNameW(nullptr,buf,MAX_PATH);if(!n||n>=MAX_PATH)return L"";
 std::wstring p(buf,n);auto pos=p.find_last_of(L"\\/");return pos==std::wstring::npos?L"":p.substr(0,pos+1)+name;
}
void launch(HWND owner,const std::wstring& path){if(path.empty()||reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)MessageBoxW(owner,L"Соседний файл не найден или не удалось открыть.",L"CybType",MB_OK|MB_ICONWARNING);}
void refresh(){
 bool on=cybtype::enabled();
 SetWindowTextW(status,on?L"Помощник разрешён · только проверенные текстовые поля":L"Помощник на паузе · ввод не исправляется");
 SetWindowTextW(toggle,on?L"Поставить на паузу":L"Разрешить помощник");
 if(tray){nid.uFlags=NIF_TIP;wcscpy_s(nid.szTip,on?L"CybType — разрешён":L"CybType — пауза");Shell_NotifyIconW(NIM_MODIFY,&nid);}
}
void flip(HWND hwnd){if(!cybtype::set_enabled(!cybtype::enabled()))MessageBoxW(hwnd,L"Не удалось сохранить настройку.",L"CybType",MB_OK|MB_ICONERROR);refresh();}
HWND add(HWND parent,const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,UINT id=0){
 HWND c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
 SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);return c;
}
LRESULT CALLBACK Wnd(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:
   add(hwnd,L"STATIC",L"CybType  •  Windows Native Preview",0,18,18,445,26);
   status=add(hwnd,L"STATIC",L"",0,18,54,455,40);
   toggle=add(hwnd,L"BUTTON",L"",BS_PUSHBUTTON,18,100,225,36,IdToggle);
   add(hwnd,L"BUTTON",L"Настройки языков Windows",BS_PUSHBUTTON,252,100,225,36,IdSettings);
   add(hwnd,L"BUTTON",L"Проверить нативный ввод",BS_PUSHBUTTON,18,148,225,36,IdProbe);
   add(hwnd,L"BUTTON",L"Редактор и слепая печать",BS_PUSHBUTTON,252,148,225,36,IdDashboard);
   add(hwnd,L"STATIC",L"Выберите профиль CybType через Win+Space.\r\nПилот: Блокнот, WordPad и тестовое окно при явном обычном InputScope.\r\nF8 или Ctrl+Alt+Z — отмена своей последней правки.\r\nНикакого глобального перехвата, записи текста или отправки в сеть.",0,18,201,455,91);
   add(hwnd,L"BUTTON",L"Закрыть панель и поставить на паузу",BS_PUSHBUTTON,18,295,459,35,IdExit);
   nid.cbSize=sizeof(nid);nid.hWnd=hwnd;nid.uID=1;nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;nid.uCallbackMessage=TrayMsg;
   nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wcscpy_s(nid.szTip,L"CybType");
   tray=Shell_NotifyIconW(NIM_ADD,&nid)!=FALSE;refresh();return 0;
 case WM_COMMAND:
   switch(LOWORD(wp)){
   case IdToggle:flip(hwnd);break;
   case IdSettings:launch(hwnd,L"ms-settings:regionlanguage");break;
   case IdProbe:launch(hwnd,beside(L"CybTypeTsfProbe.exe"));break;
   case IdDashboard:launch(hwnd,beside(L"CybType.html"));break;
   case IdOpen:ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();break;
   case IdExit:cybtype::set_enabled(false);DestroyWindow(hwnd);break;
   }return 0;
 case TrayMsg:
   if(lp==WM_LBUTTONUP){ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);refresh();}
   if(lp==WM_RBUTTONUP){POINT pos{};GetCursorPos(&pos);HMENU menu=CreatePopupMenu();
     AppendMenuW(menu,MF_STRING,IdOpen,L"Открыть панель");AppendMenuW(menu,MF_STRING,IdToggle,cybtype::enabled()?L"Пауза":L"Разрешить");
     AppendMenuW(menu,MF_STRING,IdExit,L"Выход и пауза");SetForegroundWindow(hwnd);
     TrackPopupMenu(menu,TPM_BOTTOMALIGN|TPM_RIGHTBUTTON,pos.x,pos.y,0,hwnd,nullptr);DestroyMenu(menu);
   }return 0;
 case WM_CLOSE:if(tray){ShowWindow(hwnd,SW_HIDE);return 0;}cybtype::set_enabled(false);DestroyWindow(hwnd);return 0;
 case WM_DESTROY:cybtype::set_enabled(false);if(tray)Shell_NotifyIconW(NIM_DELETE,&nid);PostQuitMessage(0);return 0;
 }return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
 WNDCLASSW cls{};cls.lpfnWndProc=Wnd;cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);cls.lpszClassName=L"CybTypeControlPreview";
 if(!RegisterClassW(&cls))return 1;
 HWND hwnd=CreateWindowW(cls.lpszClassName,L"CybType — панель управления (Preview)",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,520,395,nullptr,nullptr,instance,nullptr);
 if(!hwnd)return 2;ShowWindow(hwnd,show);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return static_cast<int>(msg.wParam);
}
