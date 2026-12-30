#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <string>
#include <atomic>
namespace cybauto {
class Session {
public:
 explicit Session(IUIAutomation* automation);
 ~Session();
 bool active()const;
 // User explicitly presses the toggle in the current empty ordinary field.
 // No automatic arming of another field or application.
 bool enable_current();
 void pause(const wchar_t* reason=L"Автоматический режим выключен.");
 void poll();
 const wchar_t* status()const{return status_.c_str();}
 unsigned repairs()const{return repairs_;}
 unsigned switches()const{return switches_;}
 HWND field()const{return field_;}
private:
 struct Line {unsigned number=0,base=0,start=0,end=0;std::wstring text;};
 class Handler;
 Microsoft::WRL::ComPtr<IUIAutomation> automation_;
 Microsoft::WRL::ComPtr<IUIAutomationElement> element_;
 Microsoft::WRL::ComPtr<Handler> handler_;
 HWINEVENTHOOK event_=nullptr;
 HANDLE process_=nullptr;
 HWND root_=nullptr,field_=nullptr;
 DWORD pid_=0,tid_=0;
 bool on_=false,queued_=false,editing_=false;
 DWORD tick_=0;
 unsigned repairs_=0,switches_=0;
 Line last_{};
 std::wstring status_=L"Автоматический режим выключен.";
 static Session* instance_;
 static void CALLBACK value_event(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
 bool exact()const;
 bool send(UINT,WPARAM,LPARAM,DWORD_PTR&)const;
 bool metadata();
 bool subscribe();
 bool read_line(unsigned,Line&)const;
 bool snapshot(Line&)const;
 bool transition(const Line&)const;
 bool switch_stock(LANGID);
 void process_event();
 void clear();
};
}
