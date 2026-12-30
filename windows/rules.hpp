#pragma once
#include <string>
#include <string_view>
#include <cstdint>
namespace cybtype {
struct Correction { std::wstring text; bool layout_changed = false; };
enum class Mode : unsigned { Off=0, Lite=1, Smart=2 };
// Opaque Rust allocation, freed by the same Rust library.
class Dictionary {
 void* handle_=nullptr;
 public:
 Dictionary()=default;
 ~Dictionary();
 Dictionary(const Dictionary&)=delete;
 Dictionary& operator=(const Dictionary&)=delete;
 bool assign(std::string_view utf8,std::uint32_t& error_line);
 void clear();
 const void* handle()const{return handle_;}
};
Correction correct_boundary(std::wstring_view owned, Mode mode=Mode::Smart,const Dictionary* dictionary=nullptr);
Correction correct_word_boundary(std::wstring_view owned, Mode mode=Mode::Smart,const Dictionary* dictionary=nullptr);
Correction correct_initial_boundary(std::wstring_view owned, Mode mode=Mode::Smart,const Dictionary* dictionary=nullptr);
std::wstring suggest(std::wstring_view prefix,const Dictionary* dictionary=nullptr);
bool plain_word(std::wstring_view word);
Correction correct_noninitial_boundary(std::wstring_view owned,Mode mode=Mode::Smart,const Dictionary* dictionary=nullptr);
bool technical_prefix(std::wstring_view word);
bool sentence_prose_word(std::wstring_view word,const Dictionary* dictionary=nullptr);
}
