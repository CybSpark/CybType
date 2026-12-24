#pragma once
#include <windows.h>
#ifdef CYBTYPE_TEST_DIAGNOSTICS
#include <atomic>
#include <string>
// Diagnostic builds used only by the synthetic hosted runner test. No text,
// keystrokes, window names, file paths or sensitive data are collected.
enum Counter { Activated, SinkAdvised, TestKey, KeyDown, NoPermission, NoProcess, NoFocus, Disabled, ReadOnly, NoScope, BadScope, ScopeOk, EditDenied, BeginRejected, ChangeRejected, Started, Changed, Boundary, NoPropertyApi, PropertyEmpty, PropertyOther, ClassicPath, ClassicRoot, ClassicStyle, ClassicMask, ClassicCount, ClassicView, ClassicOk, CommittedReady, CommittedRejected, TransferAdopted, InstantSwitched, TransitionQueued, TransitionFired, TransitionCancelled, TransitionRejected, NativeUndo, NativeAnchorAttempt, Count };
inline std::atomic<ULONG> counters[Count]{};
inline std::wstring shared_counter_name(DWORD pid){return L"Local\\CybType.CI.SyntheticCounters."+std::to_wstring(pid);}
inline void tick(Counter c){
 ++counters[c];
 // The CI harness creates its PID-specific mapping before starting its own
 // synthetic Notepad process. Do not create mappings or log data here.
 wchar_t ci[16]{};GetEnvironmentVariableW(L"GITHUB_ACTIONS",ci,16);
 if(_wcsicmp(ci,L"true")!=0)return;
 HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,shared_counter_name(GetCurrentProcessId()).c_str());
 if(!h)return;
 auto* data=static_cast<volatile LONG*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(LONG)*Count));
 if(data){InterlockedIncrement(data+c);UnmapViewOfFile(const_cast<LONG*>(data));}
 CloseHandle(h);
}
#else
#define tick(c) ((void)0)
#endif
