#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <cwchar>
// Unique, non-keyboard, disposable research IDs, unrelated to released CybType.
inline constexpr GUID LabClsid={0xe39fa5b1,0xc0ad,0x4595,{0x95,0xcd,0x5e,0x04,0xdc,0x32,0xc2,0xa1}};
inline constexpr GUID LabCategory={0xaa143c11,0xf26b,0x41fd,{0x99,0x7c,0x93,0x88,0x13,0x47,0x17,0xde}};
inline constexpr GUID LabEn={0xcd469762,0x571b,0x40e1,{0xb7,0x50,0x4c,0x2a,0xe0,0x01,0x8c,0x45}};
inline constexpr GUID LabRu={0xdcd643da,0xb406,0x4d95,{0xb5,0xa8,0x01,0xbb,0x10,0x5d,0x3e,0x21}};
inline constexpr wchar_t LabClassPath[]=L"Software\\Classes\\CLSID\\{E39FA5B1-C0AD-4595-95CD-5E04DC32C2A1}";
inline bool lab_hosted(){
 wchar_t a[32]{},b[64]{};
 return GetEnvironmentVariableW(L"GITHUB_ACTIONS",a,32)&&_wcsicmp(a,L"true")==0&&
        GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",b,64)&&_wcsicmp(b,L"github-hosted")==0;
}
inline bool lab_process(){
 if(!lab_hosted())return false;
 wchar_t name[MAX_PATH]{};
 const DWORD n=GetModuleFileNameW(nullptr,name,MAX_PATH);
 if(!n||n>=MAX_PATH)return false;
 const wchar_t* base=wcsrchr(name,L'\\');
 return _wcsicmp(base?base+1:name,L"aux_tsf_probe.exe")==0;
}
