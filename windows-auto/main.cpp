#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include "auto_session.hpp"
using Microsoft::WRL::ComPtr;
namespace {
constexpr UINT TrayMsg=WM_APP+10;constexpr UINT TrayId=1,TimerId=2;constexpr int HotkeyId=9;
constexpr int MenuHelp=100,MenuPause=101,MenuExit=102;
cybauto::Session* session=nullptr;HWND window=nullptr;bool tray=false;
void tray_status(bool notice=false){
 if(!tray||!window||!session)return;
 NOTIFYICONDATAW nid{};nid.cbSize=sizeof(nid);nid.hWnd=window;nid.uID=TrayId;nid.uFlags=NIF_TIP;
 wcscpy_s(nid.szTip,session->active()?L"CybType Auto: включён в текущем поле":L"CybType Auto: пауза. Ctrl+Alt+F9");
 if(notice){nid.uFlags|=NIF_INFO;wcscpy_s(nid.szInfoTitle,L"CybType Auto");
   wcsncpy_s(nid.szInfo,session->status(),_TRUNCATE);nid.dwInfoFlags=NIIF_INFO;}
 Shell_NotifyIconW(NIM_MODIFY,&nid);
}
void turn_off(){
 if(session)session->pause();KillTimer(window,TimerId);tray_status(true);
}
void toggle(){
 if(!session)return;
 if(session->active()){turn_off();return;}
 if(session->enable_current())SetTimer(window,TimerId,15,nullptr);
 tray_status(true);
}
void menu(){
 auto m=CreatePopupMenu();if(!m)return;
 AppendMenuW(m,MF_STRING,MenuHelp,L"Как включить автоматический режим");
 if(session&&session->active())AppendMenuW(m,MF_STRING,MenuPause,L"Пауза");
 AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,MenuExit,L"Выход");
 POINT p{};GetCursorPos(&p);SetForegroundWindow(window);TrackPopupMenu(m,TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);DestroyMenu(m);
}
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 switch(m){
 case WM_HOTKEY:if(p==HotkeyId)toggle();return 0;
 case WM_TIMER:
   if(p==TimerId&&session){const bool was=session->active();session->poll();if(was&&!session->active()){KillTimer(w,TimerId);tray_status(true);}}return 0;
 case WM_COMMAND:
   switch(LOWORD(p)){
    case MenuHelp:MessageBoxW(w,L"Открой пустое обычное поле в поддерживаемом редакторе и нажми Ctrl+Alt+F9 один раз. Далее печатай. Второе нажатие или смена фокуса ставит режим на паузу.\n\nПредварительная версия для стандартных Win32 Edit/RichEdit. Не используй её с конфиденциальными данными. Неизвестные/защищённые поля не читаются. Не устанавливает раскладки.",L"CybType Auto",MB_OK|MB_ICONINFORMATION);break;
    case MenuPause:turn_off();break;
    case MenuExit:DestroyWindow(w);break;
   }return 0;
 case TrayMsg:if(l==WM_RBUTTONUP||l==WM_LBUTTONUP)menu();return 0;
 case WM_DESTROY:
   if(session)session->pause();
   KillTimer(w,TimerId);UnregisterHotKey(w,HotkeyId);
   if(tray){NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=w;n.uID=TrayId;Shell_NotifyIconW(NIM_DELETE,&n);}
   PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,p,l);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
 if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 2;
 ComPtr<IUIAutomation> automation;
 if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(automation.GetAddressOf())))){
   CoUninitialize();return 3;}
 int rc=0;
 {
   cybauto::Session local(automation.Get());session=&local;
   WNDCLASSW c{};c.lpfnWndProc=Wnd;c.hInstance=instance;c.lpszClassName=L"CybTypeStockAutoPreview";
   if(!RegisterClassW(&c))rc=4;
   if(!rc){window=CreateWindowW(c.lpszClassName,L"CybType Auto",WS_OVERLAPPED,0,0,0,0,nullptr,nullptr,instance,nullptr);if(!window)rc=5;}
   if(!rc&&!RegisterHotKey(window,HotkeyId,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F9)){
     MessageBoxW(nullptr,L"Ctrl+Alt+F9 уже используется. CybType Auto не активирован.",L"CybType Auto",MB_OK|MB_ICONWARNING);rc=6;
   }
   if(!rc){
     NOTIFYICONDATAW nid{};nid.cbSize=sizeof(nid);nid.hWnd=window;nid.uID=TrayId;nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
     nid.uCallbackMessage=TrayMsg;nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
     wcscpy_s(nid.szTip,L"CybType Auto: пауза. Ctrl+Alt+F9");
     tray=Shell_NotifyIconW(NIM_ADD,&nid)!=FALSE;
     if(!tray){MessageBoxW(nullptr,L"Не удалось показать значок в трее; программа выключена.",L"CybType Auto",MB_OK|MB_ICONWARNING);rc=7;}
   }
   if(!rc){MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}}
   if(window&&IsWindow(window))DestroyWindow(window);
   session=nullptr;
 }
 automation.Reset();CoUninitialize();return rc;
}
