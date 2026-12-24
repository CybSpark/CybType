#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <inputscope.h>
#include <msctf.h>
#include <objbase.h>
#include <wrl/client.h>
#include <string>
#include "tsf_ids.hpp"
using Microsoft::WRL::ComPtr;
namespace {
HWND normal=nullptr;
HRESULT set_scope(HWND window,InputScope scope){
 HMODULE msctf=LoadLibraryExW(L"msctf.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!msctf)return HRESULT_FROM_WIN32(GetLastError());
 using SetScope=HRESULT(WINAPI*)(HWND,InputScope);
 auto set=reinterpret_cast<SetScope>(GetProcAddress(msctf,"SetInputScope"));
 HRESULT result=set?set(window,scope):E_NOTIMPL;FreeLibrary(msctf);return result;
}
LRESULT CALLBACK Wnd(HWND w,UINT m,WPARAM p,LPARAM l){
 switch(m){
 case WM_CREATE:{
   auto i=reinterpret_cast<CREATESTRUCTW*>(l)->hInstance;
   CreateWindowW(L"STATIC",L"Обычный текст (явная область IS_TEXT). Включите CybType и выберите профиль через Win+Space.",WS_CHILD|WS_VISIBLE,16,15,670,44,w,nullptr,i,nullptr);
   normal=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,16,65,670,180,w,reinterpret_cast<HMENU>(101),i,nullptr);
   if(FAILED(set_scope(normal,IS_TEXT)))MessageBoxW(w,L"Обычная область не подтверждена. Исправление должно быть отключено.",L"CybType",MB_OK|MB_ICONWARNING);
   CreateWindowW(L"STATIC",L"Пароль (синтетический тест, исправлений быть не должно):",WS_CHILD|WS_VISIBLE,16,265,670,25,w,nullptr,i,nullptr);
   HWND password=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,16,298,670,30,w,reinterpret_cast<HMENU>(102),i,nullptr);
   set_scope(password,IS_PRIVATE);
   CreateWindowW(L"STATIC",L"Пример: ghbdtn + пробел, здра вствуйте + пробел. Отмена F8. Не вводите реальные пароли.",WS_CHILD|WS_VISIBLE,16,352,670,35,w,nullptr,i,nullptr);
   SetFocus(normal);return 0;
 }
 case WM_DESTROY:if(normal)set_scope(normal,IS_DEFAULT);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,p,l);
}
}
int WINAPI wWinMain(HINSTANCE i,HINSTANCE,LPWSTR,int n){
 const HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(init))return 1;
 WNDCLASSW c{};c.hInstance=i;c.lpfnWndProc=Wnd;c.lpszClassName=L"CybTypeTsfProbe";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
 if(!RegisterClassW(&c)){CoUninitialize();return 2;}
 auto w=CreateWindowW(c.lpszClassName,L"CybType — тестовое окно",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,730,460,nullptr,nullptr,i,nullptr);
 if(!w){CoUninitialize();return 3;}
 ShowWindow(w,n);SetFocus(normal);
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}CoUninitialize();return static_cast<int>(msg.wParam);
}
