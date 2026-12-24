#pragma once
#include <windows.h>
namespace cybtype {
// Session-only permission: if the user does not run and enable the panel,
// the named event does not exist (or is reset). No registry text/log writes.
inline constexpr wchar_t ConsentEvent[]=L"Local\\CybSpark.CybType.PermitPreview.v1";
inline constexpr wchar_t AutoLayoutEvent[]=L"Local\\CybSpark.CybType.AutoLayoutOnCommit.v1";
inline constexpr wchar_t InstantLayoutEvent[]=L"Local\\CybSpark.CybType.InstantLayout.v1";
inline constexpr wchar_t WordPreviewEvent[]=L"Local\\CybSpark.CybType.WordPreview.v1";
inline constexpr wchar_t UniversalEvent[]=L"Local\\CybSpark.CybType.UniversalPreview.v1";
inline constexpr wchar_t LiteEvent[]=L"Local\\CybSpark.CybType.LitePreview.v1";
inline bool event_is_set(const wchar_t* name){
 HANDLE event=OpenEventW(SYNCHRONIZE,FALSE,name);
 if(!event)return false;
 const bool on=WaitForSingleObject(event,0)==WAIT_OBJECT_0;
 CloseHandle(event);return on;
}
inline bool enabled(){return event_is_set(ConsentEvent);}
inline bool auto_layout(){return event_is_set(AutoLayoutEvent);}
inline bool instant_layout(){return auto_layout()&&event_is_set(InstantLayoutEvent);}
inline bool word_preview(){return event_is_set(WordPreviewEvent);}
inline bool universal_mode(){return event_is_set(UniversalEvent);}
inline bool lite_mode(){return event_is_set(LiteEvent);}
inline HANDLE create_session_event(const wchar_t* name){
 SetLastError(ERROR_SUCCESS);
 HANDLE event=CreateEventW(nullptr,TRUE,FALSE,name);
 if(event&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(event);return nullptr;}
 return event;
}
inline HANDLE create_control_event(){return create_session_event(ConsentEvent);}
inline HANDLE create_layout_event(){return create_session_event(AutoLayoutEvent);}
inline HANDLE create_instant_event(){return create_session_event(InstantLayoutEvent);}
inline HANDLE create_word_event(){return create_session_event(WordPreviewEvent);}
inline HANDLE create_universal_event(){return create_session_event(UniversalEvent);}
inline HANDLE create_mode_event(){return create_session_event(LiteEvent);}
inline bool set_enabled(HANDLE event,bool on){return event&&(on?SetEvent(event):ResetEvent(event))!=FALSE;}
}
