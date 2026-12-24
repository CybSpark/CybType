#pragma once
#include <windows.h>
#include <string>
#include <algorithm>
namespace cybtype {
// Non-activating, short-lived, explicitly accepted suggestion.
// The label is a known dictionary candidate, never the active editor's contents.
class SuggestionPopup {
 HWND window_=nullptr,focus_=nullptr,root_=nullptr;
 HINSTANCE module_=nullptr;
 ULONGLONG expiry_=0;
 static constexpr wchar_t ClassName[]=L"CybSpark.CybType.Suggestion.Preview";
 static LRESULT CALLBACK wnd(HWND w,UINT m,WPARAM wp,LPARAM lp){
   auto* self=reinterpret_cast<SuggestionPopup*>(GetWindowLongPtrW(w,GWLP_USERDATA));
   if(m==WM_NCCREATE){
     self=static_cast<SuggestionPopup*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
     SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
   }
   if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATEANDEAT;
   if(m==WM_NCHITTEST)return HTTRANSPARENT;
   if(m==WM_TIMER&&self){if(!self->visible())self->hide();return 0;}
   if(m==WM_ERASEBKGND)return 1;
   if(m==WM_PAINT){
     PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
     HBRUSH bg=CreateSolidBrush(RGB(255,255,255));FillRect(dc,&r,bg);DeleteObject(bg);
     HBRUSH border=CreateSolidBrush(RGB(213,217,222));FrameRect(dc,&r,border);DeleteObject(border);
     SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(32,39,47));
     HGDIOBJ old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
     wchar_t label[96]{};GetWindowTextW(w,label,96);
     InflateRect(&r,-10,-4);DrawTextW(dc,label,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
     SelectObject(dc,old);EndPaint(w,&ps);return 0;
   }
   return DefWindowProcW(w,m,wp,lp);
 }
 bool ensure(HINSTANCE module,HWND parent){
   if(window_&&IsWindow(window_))return true;
   module_=module;
   WNDCLASSW cls{};cls.hInstance=module;cls.lpfnWndProc=wnd;cls.lpszClassName=ClassName;
   cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
   if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
   window_=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,ClassName,L"",
                         WS_POPUP|WS_BORDER,0,0,200,30,parent,nullptr,module,this);
   return window_!=nullptr;
 }
 public:
 ~SuggestionPopup(){destroy();}
 SuggestionPopup()=default;
 SuggestionPopup(const SuggestionPopup&)=delete;
 SuggestionPopup& operator=(const SuggestionPopup&)=delete;
 bool visible()const{
   return window_&&IsWindow(window_)&&IsWindowVisible(window_)&&
          GetFocus()==focus_&&GetForegroundWindow()==root_&&GetTickCount64()<expiry_;
 }
 void hide(){
   if(window_&&IsWindow(window_)){KillTimer(window_,1);ShowWindow(window_,SW_HIDE);SetWindowTextW(window_,L"");}
   focus_=root_=nullptr;expiry_=0;
 }
 void destroy(){
   hide();
   if(window_&&IsWindow(window_))DestroyWindow(window_);
   window_=nullptr;if(module_){UnregisterClassW(ClassName,module_);module_=nullptr;}
 }
 bool show(HINSTANCE module,HWND focus,RECT caret,const std::wstring& word){
   hide();if(!focus||word.empty()||word.size()>40||caret.right<caret.left||caret.bottom<caret.top)return false;
   HWND root=GetForegroundWindow();
   if(!root||GetFocus()!=focus||GetAncestor(focus,GA_ROOT)!=root||!ensure(module,root))return false;
   const std::wstring label=L"Tab  →  "+word;
   HDC dc=GetDC(window_);if(!dc)return false;
   HGDIOBJ old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));SIZE size{};
   BOOL measured=GetTextExtentPoint32W(dc,label.c_str(),static_cast<int>(label.size()),&size);
   SelectObject(dc,old);ReleaseDC(window_,dc);
   if(!measured||size.cx>400)return false;
   int w=std::max(120,static_cast<int>(size.cx)+24),h=std::max(26,static_cast<int>(size.cy)+12);
   POINT point{caret.left,caret.bottom};MONITORINFO mon{};mon.cbSize=sizeof(mon);
   if(!GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),&mon))return false;
   int x=std::clamp(static_cast<int>(point.x),static_cast<int>(mon.rcWork.left),static_cast<int>(std::max(mon.rcWork.left,mon.rcWork.right-w)));
   int y=point.y+5;if(y+h>mon.rcWork.bottom)y=caret.top-h-5;
   y=std::clamp(y,static_cast<int>(mon.rcWork.top),static_cast<int>(std::max(mon.rcWork.top,mon.rcWork.bottom-h)));
   focus_=focus;root_=root;expiry_=GetTickCount64()+3000;
   SetWindowTextW(window_,label.c_str());
   if(!SetWindowPos(window_,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW)){hide();return false;}
   if(!SetTimer(window_,1,120,nullptr)){hide();return false;}
   InvalidateRect(window_,nullptr,FALSE);
   return visible();
 }
};
}
