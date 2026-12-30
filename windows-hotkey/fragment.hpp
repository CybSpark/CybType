#pragma once
#include <string>
#include <string_view>
#include "../windows/rules.hpp"
namespace hotkey {
constexpr std::size_t MaxText=4096;
// Explicitly provided text only. Keep punctuation and all existing spacing
// except a positively identified two-word split/comma/grammar repair.
std::wstring correct_fragment(std::wstring_view source,cybtype::Mode mode,bool start_of_sentence);
bool valid_utf16(std::wstring_view source);
}
