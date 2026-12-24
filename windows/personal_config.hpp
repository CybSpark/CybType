#pragma once
#include <windows.h>
#include <string>
#include <cstdint>
#include "rules.hpp"
namespace cybtype {
constexpr std::size_t MaxPersonalBytes=64*1024;
enum class ConfigStatus { Missing, Ready, Invalid };
std::wstring personal_path(bool create_directories=false);
ConfigStatus read_personal_file(std::string& data);
bool save_personal_file(std::string_view text,std::uint32_t& line);
// In-memory per-instance cache. Only called in eligible TSF text scopes.
// A malformed/unavailable settings file never introduces partial rules.
class PersonalCache {
 Dictionary dictionary_;
 ULONGLONG checked_=0;
 FILETIME stamp_{};
 DWORD bytes_=0;
 bool initialized_=false,valid_=true;
 public:
 const Dictionary* refresh();
};
bool utf8_to_wide(std::string_view bytes,std::wstring& result);
bool wide_to_utf8(std::wstring_view text,std::string& result);
}
