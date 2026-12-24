#define WIN32_LEAN_AND_MEAN
#include "personal_config.hpp"
#include <shlobj.h>
#include <algorithm>
#include <limits>
namespace cybtype {
namespace {
bool local_directory(const std::wstring& path,bool create){
 DWORD attr=GetFileAttributesW(path.c_str());
 if(attr==INVALID_FILE_ATTRIBUTES&&create){
   DWORD e=GetLastError();if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return false;
   if(!CreateDirectoryW(path.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
   attr=GetFileAttributesW(path.c_str());
 }
 if(attr==INVALID_FILE_ATTRIBUTES&&!create){DWORD e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
bool normal_file(DWORD attr){return attr!=INVALID_FILE_ATTRIBUTES&&!(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));}
ConfigStatus read_path(const std::wstring& path,std::string& data){
 data.clear();if(path.empty())return ConfigStatus::Invalid;
 HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,
                     OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
 if(h==INVALID_HANDLE_VALUE){const auto e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND?ConfigStatus::Missing:ConfigStatus::Invalid;}
 BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER size{};
 if(!GetFileInformationByHandle(h,&info)||!normal_file(info.dwFileAttributes)||
    !GetFileSizeEx(h,&size)||size.QuadPart<0||size.QuadPart>MaxPersonalBytes){CloseHandle(h);return ConfigStatus::Invalid;}
 data.resize(static_cast<std::size_t>(size.QuadPart));DWORD actual=0;
 BOOL ok=data.empty()||ReadFile(h,data.data(),static_cast<DWORD>(data.size()),&actual,nullptr);
 LARGE_INTEGER end{};bool stable=GetFileSizeEx(h,&end)&&end.QuadPart==size.QuadPart;
 CloseHandle(h);if(!ok||actual!=data.size()||!stable){data.clear();return ConfigStatus::Invalid;}
 return ConfigStatus::Ready;
}
}
std::wstring personal_path(bool create){
 PWSTR base=nullptr;HRESULT hr=SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DONT_VERIFY,nullptr,&base);
 if(FAILED(hr)||!base){if(base)CoTaskMemFree(base);return {};}
 std::wstring path(base);CoTaskMemFree(base);
 if(path.size()<3||path[1]!=L':'||path[2]!=L'\\'||GetDriveTypeW(path.substr(0,3).c_str())!=DRIVE_FIXED)return {};
 path+=L"\\CybSpark";if(!local_directory(path,create))return {};
 path+=L"\\CybType";if(!local_directory(path,create))return {};
 return path+L"\\personal.txt";
}
bool utf8_to_wide(std::string_view src,std::wstring& dest){
 dest.clear();if(src.empty())return true;
 if(src.size()>MaxPersonalBytes)return false;
 const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,src.data(),static_cast<int>(src.size()),nullptr,0);
 if(!n)return false;dest.resize(n);
 return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,src.data(),static_cast<int>(src.size()),dest.data(),n)==n;
}
bool wide_to_utf8(std::wstring_view src,std::string& dest){
 dest.clear();if(src.empty())return true;if(src.size()>MaxPersonalBytes)return false;
 const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,src.data(),static_cast<int>(src.size()),nullptr,0,nullptr,nullptr);
 if(n<=0||static_cast<std::size_t>(n)>MaxPersonalBytes)return false;dest.resize(n);
 return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,src.data(),static_cast<int>(src.size()),dest.data(),n,nullptr,nullptr)==n;
}
ConfigStatus read_personal_file(std::string& data){return read_path(personal_path(false),data);}
bool save_personal_file(std::string_view text,std::uint32_t& error_line){
 Dictionary check;error_line=0;if(!check.assign(text,error_line))return false;
 const auto path=personal_path(true);if(path.empty())return false;
 DWORD attr=GetFileAttributesW(path.c_str());if(attr!=INVALID_FILE_ATTRIBUTES&&!normal_file(attr))return false;
 auto temp=path+L".tmp."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
 HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 DWORD written=0;BOOL ok=text.empty()||WriteFile(h,text.data(),static_cast<DWORD>(text.size()),&written,nullptr);
 bool flushed=ok&&written==text.size()&&FlushFileBuffers(h);CloseHandle(h);
 if(!flushed||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(temp.c_str());return false;}
 return true;
}
const Dictionary* PersonalCache::refresh(){
 const auto now=GetTickCount64();
 if(initialized_&&now-checked_<1000)return valid_?&dictionary_:nullptr;
 initialized_=true;checked_=now;
 auto path=personal_path(false);WIN32_FILE_ATTRIBUTE_DATA a{};
 if(path.empty()){
   dictionary_.clear();stamp_={};bytes_=0;valid_=false;return nullptr;
 }
 if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)){
   DWORD e=GetLastError();dictionary_.clear();stamp_={};bytes_=0;
   valid_=e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;
   return valid_?&dictionary_:nullptr;
 }
 if(!normal_file(a.dwFileAttributes)||a.nFileSizeHigh||a.nFileSizeLow>MaxPersonalBytes){
   dictionary_.clear();stamp_={};bytes_=0;valid_=false;return nullptr;
 }
 if(CompareFileTime(&stamp_,&a.ftLastWriteTime)==0&&bytes_==a.nFileSizeLow)return valid_?&dictionary_:nullptr;
 std::string data;std::uint32_t line=0;auto state=read_path(path,data);
 stamp_=a.ftLastWriteTime;bytes_=a.nFileSizeLow;
 valid_=state==ConfigStatus::Ready&&dictionary_.assign(data,line);
 if(!valid_)dictionary_.clear();
 return valid_?&dictionary_:nullptr;
}
}
