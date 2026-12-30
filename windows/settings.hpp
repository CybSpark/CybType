#pragma once
#include <windows.h>
#include <sddl.h>
#include <string>
#include <array>
#include <cwchar>
namespace cybtype {
// Session-local cooperative permission, not an isolation boundary against a
// hostile process already running as the same Windows account. Reject bare
// event names: an owner record must identify a live, expected panel binary.
inline constexpr wchar_t ConsentEvent[]=L"Local\\CybSpark.CybType.PermitPreview.v2";
inline constexpr wchar_t AutoLayoutEvent[]=L"Local\\CybSpark.CybType.AutoLayoutOnCommit.v2";
inline constexpr wchar_t InstantLayoutEvent[]=L"Local\\CybSpark.CybType.InstantLayout.v2";
inline constexpr wchar_t WordPreviewEvent[]=L"Local\\CybSpark.CybType.WordPreview.v2";
inline constexpr wchar_t UniversalEvent[]=L"Local\\CybSpark.CybType.UniversalPreview.v2";
inline constexpr wchar_t LiteEvent[]=L"Local\\CybSpark.CybType.LitePreview.v2";
struct PermissionOwner { DWORD magic,pid; FILETIME created; };
inline constexpr DWORD OwnerMagic=0x43595032;
inline std::wstring owner_name(const wchar_t* name){return std::wstring(name)+L".owner";}
inline PSECURITY_DESCRIPTOR private_permission_acl(){
 HANDLE token=nullptr;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return nullptr;
 DWORD n=0;GetTokenInformation(token,TokenUser,nullptr,0,&n);
 if(!n||n>65536){CloseHandle(token);return nullptr;}
 auto data=LocalAlloc(LMEM_FIXED,n);LPWSTR sid=nullptr;PSECURITY_DESCRIPTOR sd=nullptr;
 if(data&&GetTokenInformation(token,TokenUser,data,n,&n)&&ConvertSidToStringSidW(static_cast<TOKEN_USER*>(data)->User.Sid,&sid)){
   auto sddl=std::wstring(L"D:P(A;;GA;;;SY)(A;;GA;;;")+sid+L")";
   ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&sd,nullptr);
 }
 if(sid)LocalFree(sid);if(data)LocalFree(data);CloseHandle(token);return sd;
}
inline std::wstring canonical_path(const std::wstring& path){
 wchar_t full[MAX_PATH]{};auto n=GetFullPathNameW(path.c_str(),MAX_PATH,full,nullptr);
 return n&&n<MAX_PATH?std::wstring(full,n):std::wstring{};
}
inline bool owner_path_allowed(const std::wstring& image,DWORD pid){
 // The DLL and trusted panel share an administrator-owned package directory.
 // x86 in the unified package uses its sibling x64 panel. Standalone manual
 // artifacts and synthetic fixtures have the same-directory binaries.
 HMODULE module=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&owner_path_allowed),&module))return false;
 wchar_t self[MAX_PATH]{};DWORD len=GetModuleFileNameW(module,self,MAX_PATH);
 if(!len||len>=MAX_PATH)return false;
 std::wstring path(self,len);auto sep=path.find_last_of(L'\\');if(sep==std::wstring::npos)return false;
 auto dir=path.substr(0,sep);auto same=[&](const std::wstring& candidate){auto full=canonical_path(candidate);return !full.empty()&&_wcsicmp(image.c_str(),full.c_str())==0;};
 if(same(dir+L"\\CybTypeControl.exe"))return true;
 auto folder=dir.substr(dir.find_last_of(L'\\')+1);
 if(_wcsicmp(folder.c_str(),L"x86")==0&&same(dir+L"\\..\\x64\\CybTypeControl.exe"))return true;
 // A bundled synthetic probe can consent to input only in its OWN process.
 if(pid==GetCurrentProcessId()&&(same(dir+L"\\CybTypeTsfProbe.exe")||same(dir+L"\\com_smoke.exe")))return true;
#ifdef CYBTYPE_TEST_DIAGNOSTICS
 // Diagnostic binaries are not shipped. Hosted test harnesses may exercise
 // the isolated external Notepad/browser and renamed generic probe fixture.
 if(same(dir+L"\\notepad_acceptance.exe")||same(dir+L"\\browser_acceptance_host.exe")||same(dir+L"\\webview2_acceptance.exe")||
    (pid==GetCurrentProcessId()&&(same(dir+L"\\CybTypeGenericProbe.exe")||same(dir+L"\\notepad.exe"))))return true;
#endif
 return false;
}
inline bool permission_owner_live(const wchar_t* name){
 HANDLE map=OpenFileMappingW(FILE_MAP_READ,FALSE,owner_name(name).c_str());if(!map)return false;
 const auto* view=static_cast<const PermissionOwner*>(MapViewOfFile(map,FILE_MAP_READ,0,0,sizeof(PermissionOwner)));
 PermissionOwner owner{};if(view){owner=*view;UnmapViewOfFile(view);}CloseHandle(map);
 if(owner.magic!=OwnerMagic||!owner.pid)return false;
 HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,owner.pid);if(!process)return false;
 FILETIME created{},exited{},kernel{},user{};wchar_t image[MAX_PATH]{};DWORD chars=MAX_PATH;
 bool ok=WaitForSingleObject(process,0)==WAIT_TIMEOUT&&GetProcessTimes(process,&created,&exited,&kernel,&user)&&
   CompareFileTime(&created,&owner.created)==0&&QueryFullProcessImageNameW(process,0,image,&chars)&&chars&&
   owner_path_allowed(std::wstring(image,chars),owner.pid);
 CloseHandle(process);return ok;
}
inline bool event_is_set(const wchar_t* name){
 HANDLE event=OpenEventW(SYNCHRONIZE,FALSE,name);if(!event)return false;
 const bool on=permission_owner_live(name)&&WaitForSingleObject(event,0)==WAIT_OBJECT_0;
 CloseHandle(event);return on;
}
inline bool enabled(){return event_is_set(ConsentEvent);}
inline bool auto_layout(){return event_is_set(AutoLayoutEvent);}
inline bool instant_layout(){return auto_layout()&&event_is_set(InstantLayoutEvent);}
inline bool word_preview(){return event_is_set(WordPreviewEvent);}
inline bool universal_mode(){return event_is_set(UniversalEvent);}
inline bool lite_mode(){return event_is_set(LiteEvent);}
// Mapping lifetime is tied to this process, and individual event handles are
// owned/closed by existing panel logic. No state persists across process exit.
struct OwnerMappings {
 std::array<HANDLE,6> maps{};
 ~OwnerMappings(){for(auto h:maps)if(h)CloseHandle(h);}
};
inline OwnerMappings permission_maps;
inline HANDLE create_session_event(const wchar_t* name){
 size_t slot=0;const wchar_t* names[]={ConsentEvent,AutoLayoutEvent,InstantLayoutEvent,WordPreviewEvent,UniversalEvent,LiteEvent};
 while(slot<6&&wcscmp(name,names[slot])!=0)++slot;
 if(slot==6||permission_maps.maps[slot])return nullptr;
 auto sd=private_permission_acl();if(!sd)return nullptr;
 SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
 SetLastError(ERROR_SUCCESS);HANDLE event=CreateEventW(&sa,TRUE,FALSE,name);
 const bool fresh=event&&GetLastError()!=ERROR_ALREADY_EXISTS;
 if(!fresh){if(event)CloseHandle(event);LocalFree(sd);return nullptr;}
 SetLastError(ERROR_SUCCESS);HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(PermissionOwner),owner_name(name).c_str());
 bool map_fresh=map&&GetLastError()!=ERROR_ALREADY_EXISTS;LocalFree(sd);
 if(!map_fresh){if(map)CloseHandle(map);CloseHandle(event);return nullptr;}
 auto* view=static_cast<PermissionOwner*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(PermissionOwner)));
 FILETIME created{},exited{},kernel{},user{};
 if(!view||!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)){
   if(view)UnmapViewOfFile(view);CloseHandle(map);CloseHandle(event);return nullptr;
 }
 *view=PermissionOwner{OwnerMagic,GetCurrentProcessId(),created};UnmapViewOfFile(view);
 permission_maps.maps[slot]=map;return event;
}
inline HANDLE create_control_event(){return create_session_event(ConsentEvent);}
inline HANDLE create_layout_event(){return create_session_event(AutoLayoutEvent);}
inline HANDLE create_instant_event(){return create_session_event(InstantLayoutEvent);}
inline HANDLE create_word_event(){return create_session_event(WordPreviewEvent);}
inline HANDLE create_universal_event(){return create_session_event(UniversalEvent);}
inline HANDLE create_mode_event(){return create_session_event(LiteEvent);}
inline bool set_enabled(HANDLE event,bool on){return event&&(on?SetEvent(event):ResetEvent(event))!=FALSE;}
// The public control has ONE permission switch. Scope-specific events are
// implementation details kept for isolation/legacy tests. Master is the last
// event enabled and first disabled; a partial enable leaves input passive.
inline bool set_system_enabled(HANDLE permit,HANDLE universal,HANDLE word,bool on){
 if(!permit||!set_enabled(permit,false))return false;
 if(!on){
   const bool a=set_enabled(universal,false),b=set_enabled(word,false);
   return a&&b;
 }
 if(set_enabled(universal,true)&&set_enabled(word,true)&&set_enabled(permit,true))return true;
 set_enabled(permit,false);set_enabled(universal,false);set_enabled(word,false);
 return false;
}

}
