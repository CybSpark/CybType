#pragma once
#include <string>
#include <string_view>
namespace cybtype {
struct Correction { std::wstring text; bool layout_changed = false; };
enum class Mode : unsigned { Off=0, Lite=1, Smart=2 };
Correction correct_boundary(std::wstring_view owned, Mode mode=Mode::Smart);
bool plain_word(std::wstring_view word);
}
