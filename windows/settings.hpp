#pragma once
#include <windows.h>
namespace cybtype {
// Session-only permission: if the user does not run and enable the panel,
// the named event does not exist (or is reset). No registry text/log writes.
inline constexpr wchar_t ConsentEvent[]=L"Local\\CybSpark.CybType.PermitPreview.v1";
inline bool enabled(){
 HANDLE event=OpenEventW(SYNCHRONIZE,FALSE,ConsentEvent);
 if(!event)return false;
 const bool on=WaitForSingleObject(event,0)==WAIT_OBJECT_0;
 CloseHandle(event);return on;
}
inline HANDLE create_control_event(){
 SetLastError(ERROR_SUCCESS);
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,ConsentEvent);
 if(event&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(event);return nullptr;}
 return event;
}
inline bool set_enabled(HANDLE event,bool on){return event&&(on?SetEvent(event):ResetEvent(event))!=FALSE;}
}
