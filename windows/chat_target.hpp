#pragma once
#include <windows.h>
#include <appmodel.h>
#include <string_view>

namespace cybtype {
// This identity is ONLY for the opt-in ChatGPT diagnostics route. It never
// confers ordinary text scope, process permission, or access to a document.
inline bool chat_diagnostic_identity(std::wstring_view family,std::wstring_view executable) noexcept {
 return family==L"OpenAI.Codex_2p2nqsd0c76g0"&&executable==L"ChatGPT.exe";
}
inline bool current_chat_diagnostic_target() noexcept {
 wchar_t family[PACKAGE_FAMILY_NAME_MAX_LENGTH+1]{},path[MAX_PATH]{};
 UINT32 count=static_cast<UINT32>(sizeof(family)/sizeof(family[0]));
 if(GetCurrentPackageFamilyName(&count,family)!=ERROR_SUCCESS||!count||
    count>sizeof(family)/sizeof(family[0])||family[count-1]!=L'\0')return false;
 DWORD length=GetModuleFileNameW(nullptr,path,MAX_PATH);
 if(!length||length>=MAX_PATH)return false;
 std::wstring_view full(path,length);
 const auto split=full.find_last_of(L"\\/");
 if(split==std::wstring_view::npos)return false;
 return chat_diagnostic_identity(std::wstring_view(family,count-1),full.substr(split+1));
}
}
