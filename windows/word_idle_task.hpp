#pragma once
#include <windows.h>
#include <functional>
#include <utility>
namespace cybtype {
// One bounded, nonactivating UI-thread task. A posted message can only
// dispatch an already queued local closure; it cannot supply data or work.
class WordIdleTask {
 HWND window_=nullptr;
 HINSTANCE module_=nullptr;
 UINT_PTR generation_=0,timer_=0;
 ULONGLONG due_=0;
 std::function<void()> pending_;
 static constexpr wchar_t ClassName[]=L"CybSpark.CybType.WordIdle.Preview";
 static constexpr UINT Message=WM_APP+0x3b;
 static LRESULT CALLBACK wnd(HWND w,UINT msg,WPARAM wp,LPARAM lp){
   auto* self=reinterpret_cast<WordIdleTask*>(GetWindowLongPtrW(w,GWLP_USERDATA));
   if(msg==WM_NCCREATE){
     self=static_cast<WordIdleTask*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
     SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
   }
   if(msg==Message||msg==WM_TIMER){
     if(self&&self->generation_==wp&&self->pending_){
       if(msg==WM_TIMER){
         // A real WM_TIMER runs only at idle priority after its delay.
         // Do not accept early or stale timer messages.
         if(!self->timer_||self->timer_!=wp||GetTickCount64()<self->due_)return 0;
         KillTimer(w,self->timer_);self->timer_=0;self->due_=0;
       }else if(self->timer_)return 0;
       auto task=std::move(self->pending_);
       self->pending_={};
       try { task(); }catch(...){/* A diagnostic must not break host input. */}
       // The closure may have released its owning service. Do not use self.
     }
     return 0;
   }
   if(msg==WM_NCDESTROY)SetWindowLongPtrW(w,GWLP_USERDATA,0);
   return DefWindowProcW(w,msg,wp,lp);
 }
 bool ensure(HINSTANCE module){
   if(window_)return IsWindow(window_)!=FALSE;
   if(!module)return false;
   WNDCLASSW cls{};cls.hInstance=module;cls.lpfnWndProc=wnd;cls.lpszClassName=ClassName;
   if(!RegisterClassW(&cls)){
     if(GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
     WNDCLASSW existing{};
     if(!GetClassInfoW(module,ClassName,&existing)||existing.lpfnWndProc!=wnd||existing.hInstance!=module)return false;
   }
   module_=module;
   window_=CreateWindowExW(0,ClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module,this);
   return window_!=nullptr;
 }
 public:
 WordIdleTask()=default;
 WordIdleTask(const WordIdleTask&)=delete;
 WordIdleTask& operator=(const WordIdleTask&)=delete;
 ~WordIdleTask(){destroy();}
 void cancel(){
   if(timer_&&window_)KillTimer(window_,timer_);
   timer_=0;due_=0;++generation_;pending_={};
 }
 void destroy(){
   cancel();
   if(window_){DestroyWindow(window_);window_=nullptr;}
   if(module_){UnregisterClassW(ClassName,module_);module_=nullptr;}
 }
 // Short nonblocking, low-priority deferral for native snapshots after
 // host input. If the next physical key arrives first the owning generation
 // cancels this sample; no guessing or recovery of old document text.
 bool post_after_input(HINSTANCE module,std::function<void()> task){
   if(pending_||!task||!ensure(module))return false;
   pending_=std::move(task);
   if(++generation_==0)++generation_;
   constexpr UINT delay=15;
   due_=GetTickCount64()+delay;
   timer_=SetTimer(window_,generation_,delay,nullptr);
   if(timer_!=generation_){cancel();return false;}
   return true;
 }
 bool post(HINSTANCE module,std::function<void()> task){
   if(pending_||!task||!ensure(module))return false;
   pending_=std::move(task);
   ++generation_;
   if(!PostMessageW(window_,Message,generation_,0)){cancel();return false;}
   return true;
 }
};
}
