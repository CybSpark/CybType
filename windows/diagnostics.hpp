#pragma once
#include <windows.h>
#ifdef CYBTYPE_TEST_DIAGNOSTICS
#include <atomic>
// Diagnostic builds used only by the synthetic hosted runner test. No text,
// keystrokes, window names, file paths or sensitive data are collected.
enum Counter { Activated, SinkAdvised, TestKey, KeyDown, NoPermission, NoProcess, NoFocus, Disabled, ReadOnly, NoScope, BadScope, ScopeOk, EditDenied, BeginRejected, ChangeRejected, Started, Changed, Boundary, Count };
inline std::atomic<ULONG> counters[Count]{};
inline void tick(Counter c){++counters[c];}
#else
#define tick(c) ((void)0)
#endif
