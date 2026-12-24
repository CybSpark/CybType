#pragma once
#include <windows.h>
#include <sddl.h>
#include <cstdint>
#include <cwchar>
#include "settings.hpp"

namespace cybtype {
// Session-only metadata, not typed text. Even custom expansions and
// completions record only a category. No window names, paths, or text.
enum class JournalKind : DWORD { Layout, Correction, Completion, Undo, Count };
inline constexpr wchar_t JournalMap[]=L"Local\\CybSpark.CybType.Journal.v1";
inline constexpr wchar_t JournalLock[]=L"Local\\CybSpark.CybType.JournalLock.v1";
inline constexpr DWORD JournalLimit=100, JournalMagic=0x43594a31;
struct JournalEntry { DWORD kind; SYSTEMTIME time; };
struct JournalData {
 DWORD magic, enabled, next, size;
 ULONGLONG totals[static_cast<DWORD>(JournalKind::Count)];
 JournalEntry entries[JournalLimit];
};
inline bool valid_journal(const JournalData* d){
 return d&&d->magic==JournalMagic&&d->enabled<=1&&d->next<JournalLimit&&d->size<=JournalLimit;
}
struct JournalGuard{
 HANDLE handle;bool held;
 explicit JournalGuard(HANDLE h,DWORD wait):handle(h),held(false){
   if(!h)return;auto result=WaitForSingleObject(h,wait);
   if(result==WAIT_OBJECT_0)held=true;
   // An interrupted writer is not trusted. Release and fail this operation.
   if(result==WAIT_ABANDONED)ReleaseMutex(h);
 }
 ~JournalGuard(){if(held)ReleaseMutex(handle);}
};
// Private to the current user and LocalSystem, within the current session.
// Do not use shared, world-writable named objects for the journal.
inline PSECURITY_DESCRIPTOR journal_security(){
 HANDLE token=nullptr;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return nullptr;
 DWORD size=0;GetTokenInformation(token,TokenUser,nullptr,0,&size);
 if(!size||size>65536){CloseHandle(token);return nullptr;}
 HLOCAL buffer=LocalAlloc(LMEM_FIXED,size);
 if(!buffer){CloseHandle(token);return nullptr;}
 LPWSTR sid=nullptr;
 bool ok=GetTokenInformation(token,TokenUser,buffer,size,&size)&&ConvertSidToStringSidW(static_cast<TOKEN_USER*>(buffer)->User.Sid,&sid);
 PSECURITY_DESCRIPTOR descriptor=nullptr;
 if(ok){
   wchar_t sddl[256]{};
   if(swprintf_s(sddl,L"D:P(A;;GA;;;SY)(A;;GA;;;%s)",sid)>0)
     ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&descriptor,nullptr);
 }
 if(sid)LocalFree(sid);LocalFree(buffer);CloseHandle(token);return descriptor;
}
class JournalSession {
 HANDLE map_=nullptr,lock_=nullptr;JournalData* data_=nullptr;
 public:
 JournalSession()=default;
 JournalSession(const JournalSession&)=delete;
 JournalSession& operator=(const JournalSession&)=delete;
 ~JournalSession(){close();}
 bool open(){
   if(data_)return false;
   auto sd=journal_security();if(!sd)return false;
   SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
   SetLastError(ERROR_SUCCESS);lock_=CreateMutexW(&sa,FALSE,JournalLock);
   bool fresh=lock_&&GetLastError()!=ERROR_ALREADY_EXISTS;
   if(fresh){SetLastError(ERROR_SUCCESS);map_=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(JournalData),JournalMap);fresh=map_&&GetLastError()!=ERROR_ALREADY_EXISTS;}
   LocalFree(sd);
   if(!fresh){close();return false;}
   data_=static_cast<JournalData*>(MapViewOfFile(map_,FILE_MAP_ALL_ACCESS,0,0,sizeof(JournalData)));
   if(!data_){close();return false;}
   JournalGuard guard(lock_,50);
   if(!guard.held)return false;
   ZeroMemory(data_,sizeof(*data_));data_->magic=JournalMagic;return true;
 }
 bool reset(bool enable){
   JournalGuard g(lock_,50);if(!g.held||!valid_journal(data_))return false;
   ZeroMemory(data_,sizeof(*data_));data_->magic=JournalMagic;data_->enabled=enable?1:0;return true;
 }
 bool snapshot(JournalData& out){
   JournalGuard g(lock_,50);if(!g.held||!valid_journal(data_))return false;
   out=*data_;return true;
 }
 void close(){
   if(data_){reset(false);UnmapViewOfFile(data_);data_=nullptr;}
   if(map_)CloseHandle(map_);if(lock_)CloseHandle(lock_);map_=lock_=nullptr;
 }
};
inline void journal_record(JournalKind kind){
 if(static_cast<DWORD>(kind)>=static_cast<DWORD>(JournalKind::Count)||!enabled())return;
 // Open, do not create or retain the section: panel lifetime owns it.
 HANDLE lock=OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,JournalLock);
 if(!lock)return;
 HANDLE map=OpenFileMappingW(FILE_MAP_WRITE,FALSE,JournalMap);
 if(map){
   auto* d=static_cast<JournalData*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(JournalData)));
   if(d){
     {JournalGuard g(lock,0);
       if(g.held&&valid_journal(d)&&d->enabled&&enabled()){
         auto k=static_cast<DWORD>(kind);
         auto& e=d->entries[d->next];e.kind=k;GetLocalTime(&e.time);
         if(d->totals[k]!=~ULONGLONG(0))++d->totals[k];
         d->next=(d->next+1)%JournalLimit;if(d->size<JournalLimit)++d->size;
       }
     }
     UnmapViewOfFile(d);
   }
   CloseHandle(map);
 }
 CloseHandle(lock);
}
}
