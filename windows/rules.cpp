// Thin native ABI adapter. All correction logic and dictionary are Rust-owned.
#include "rules.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <type_traits>
extern "C" std::int32_t cybtype_correct_personal_utf16(
    const std::uint16_t* input, std::uint32_t input_len,
    std::uint16_t* output, std::uint32_t output_capacity,
    std::uint32_t mode, std::uint32_t* flags,const void* personal);
extern "C" std::int32_t cybtype_correct_word_utf16(
    const std::uint16_t* input, std::uint32_t input_len,
    std::uint16_t* output, std::uint32_t output_capacity,
    std::uint32_t mode, std::uint32_t* flags,const void* personal);
extern "C" std::int32_t cybtype_correct_initial_utf16(
    const std::uint16_t* input, std::uint32_t input_len,
    std::uint16_t* output, std::uint32_t output_capacity,
    std::uint32_t mode, std::uint32_t* flags,const void* personal);
extern "C" std::int32_t cybtype_correct_noninitial_utf16(
    const std::uint16_t* input, std::uint32_t input_len,
    std::uint16_t* output, std::uint32_t output_capacity,
    std::uint32_t mode, std::uint32_t* flags,const void* personal);
extern "C" std::int32_t cybtype_technical_prefix_utf16(const std::uint16_t* input,std::uint32_t input_len);
extern "C" std::int32_t cybtype_sentence_prose_utf16(const std::uint16_t* input,std::uint32_t input_len,const void* personal);
extern "C" std::int32_t cybtype_suggest_utf16(
    const std::uint16_t* input,std::uint32_t input_len,
    std::uint16_t* output,std::uint32_t output_capacity,const void* personal);
extern "C" void* cybtype_personal_parse(const std::uint8_t*,std::uint32_t,std::uint32_t*);
extern "C" void cybtype_personal_free(void*);
namespace cybtype {
namespace {
constexpr std::size_t MaxOwned=80,MaxConfig=64*1024;
int alphabet(wchar_t c){
 if((c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z'))return 1;
 if((c>=L'А'&&c<=L'Я')||(c>=L'а'&&c<=L'я')||c==L'Ё'||c==L'ё')return 2;
 return 0;
}
using Buffer=std::array<std::uint16_t,MaxOwned>;
bool encode(std::wstring_view owned,Buffer& input){
 if(owned.size()>input.size())return false;
 for(std::size_t i=0;i<owned.size();++i){
   const auto c=static_cast<std::make_unsigned_t<wchar_t>>(owned[i]);
   if constexpr(sizeof(wchar_t)>sizeof(std::uint16_t)){
     if(c>std::numeric_limits<std::uint16_t>::max())return false;
   }
   input[i]=static_cast<std::uint16_t>(c);
 }
 return true;
}
std::wstring decode(const Buffer& out,std::int32_t n){
 if(n<0||static_cast<std::size_t>(n)>out.size())return {};
 std::wstring result;result.reserve(static_cast<std::size_t>(n));
 for(std::int32_t i=0;i<n;++i)result.push_back(static_cast<wchar_t>(out[static_cast<std::size_t>(i)]));
 return result;
}
}
Dictionary::~Dictionary(){clear();}
void Dictionary::clear(){cybtype_personal_free(handle_);handle_=nullptr;}
bool Dictionary::assign(std::string_view utf8,std::uint32_t& error_line){
 error_line=0;
 if(utf8.size()>MaxConfig)return false;
 const std::uint8_t dummy=0;
 auto* bytes=utf8.empty()?&dummy:reinterpret_cast<const std::uint8_t*>(utf8.data());
 auto* replacement=cybtype_personal_parse(bytes,static_cast<std::uint32_t>(utf8.size()),&error_line);
 if(!replacement)return false;
 clear();handle_=replacement;return true;
}
bool plain_word(std::wstring_view word){
 if(word.empty())return false;
 const int a=alphabet(word.front());
 if(!a)return false;
 for(auto c:word)if(alphabet(c)!=a)return false;
 return true;
}
static Correction correct_impl(std::wstring_view owned,Mode mode,const Dictionary* dictionary,unsigned policy){
 Correction unchanged{std::wstring(owned),false};
 if(owned.size()>MaxOwned||mode==Mode::Off)return unchanged;
 Buffer input{},output{};if(!encode(owned,input))return unchanged;
 std::uint32_t flags=0;
 const auto repair=policy==3?cybtype_correct_noninitial_utf16:policy==2?cybtype_correct_initial_utf16:policy==1?cybtype_correct_word_utf16:cybtype_correct_personal_utf16;
 const auto n=repair(input.data(),static_cast<std::uint32_t>(owned.size()),
                                  output.data(),static_cast<std::uint32_t>(output.size()),
                                  static_cast<std::uint32_t>(mode),&flags,dictionary?dictionary->handle():nullptr);
 if(n<0||static_cast<std::size_t>(n)>output.size()||(flags&~3u))return unchanged;
 return {decode(output,n),(flags&1u)!=0};
}
Correction correct_boundary(std::wstring_view owned,Mode mode,const Dictionary* dictionary){return correct_impl(owned,mode,dictionary,0);}
Correction correct_word_boundary(std::wstring_view owned,Mode mode,const Dictionary* dictionary){return correct_impl(owned,mode,dictionary,1);}
Correction correct_initial_boundary(std::wstring_view owned,Mode mode,const Dictionary* dictionary){return correct_impl(owned,mode,dictionary,2);}
Correction correct_noninitial_boundary(std::wstring_view owned,Mode mode,const Dictionary* dictionary){return correct_impl(owned,mode,dictionary,3);}
bool technical_prefix(std::wstring_view word){
 if(word.empty()||word.size()>40)return false;
 Buffer input{};if(!encode(word,input))return false;
 return cybtype_technical_prefix_utf16(input.data(),static_cast<std::uint32_t>(word.size()))==1;
}
bool sentence_prose_word(std::wstring_view word,const Dictionary* dictionary){
 if(word.empty()||word.size()>40)return false;
 Buffer input{};if(!encode(word,input))return false;
 return cybtype_sentence_prose_utf16(input.data(),static_cast<std::uint32_t>(word.size()),dictionary?dictionary->handle():nullptr)==1;
}
std::wstring suggest(std::wstring_view prefix,const Dictionary* dictionary){
 Buffer input{},output{};if(!encode(prefix,input))return {};
 const auto n=cybtype_suggest_utf16(input.data(),static_cast<std::uint32_t>(prefix.size()),output.data(),
                                 static_cast<std::uint32_t>(output.size()),dictionary?dictionary->handle():nullptr);
 if(n<=0||static_cast<std::size_t>(n)>output.size())return {};
 return decode(output,n);
}
}
