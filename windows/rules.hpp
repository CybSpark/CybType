#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace cybtype {
struct Correction { std::wstring text; bool layout_changed = false; };
Correction correct_boundary(std::wstring_view owned);
bool plain_word(std::wstring_view word);
}
