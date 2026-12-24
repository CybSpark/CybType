#pragma once
#include <windows.h>
namespace cybtype {
inline constexpr wchar_t SettingsKey[]=L"Software\\CybSpark\\CybType";
inline bool enabled(){
 DWORD value=0,size=sizeof(value);
 return RegGetValueW(HKEY_CURRENT_USER,SettingsKey,L"Enabled",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value==1;
}
inline bool set_enabled(bool on){
 HKEY key=nullptr;if(RegCreateKeyExW(HKEY_CURRENT_USER,SettingsKey,0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS)return false;
 DWORD value=on?1:0;LONG rc=RegSetValueExW(key,L"Enabled",0,REG_DWORD,reinterpret_cast<const BYTE*>(&value),sizeof(value));RegCloseKey(key);return rc==ERROR_SUCCESS;
}
}
