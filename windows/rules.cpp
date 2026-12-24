// Thin native ABI adapter. All correction logic and dictionary are Rust-owned.
#include "rules.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <type_traits>
extern "C" std::int32_t cybtype_correct_utf16(
    const std::uint16_t* input, std::uint32_t input_len,
    std::uint16_t* output, std::uint32_t output_capacity,
    std::uint32_t mode, std::uint32_t* flags);
namespace cybtype {
namespace {
constexpr std::size_t MaxOwned=80;
int alphabet(wchar_t c){
 if((c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z'))return 1;
 if((c>=L'А'&&c<=L'Я')||(c>=L'а'&&c<=L'я')||c==L'Ё'||c==L'ё')return 2;
 return 0;
}
}
bool plain_word(std::wstring_view word){
 if(word.empty())return false;
 const int a=alphabet(word.front());
 if(!a)return false;
 for(auto c:word)if(alphabet(c)!=a)return false;
 return true;
}
Correction correct_boundary(std::wstring_view owned, Mode mode){
 Correction unchanged{std::wstring(owned),false};
 if(owned.size()>MaxOwned||mode==Mode::Off)return unchanged;
 std::array<std::uint16_t,MaxOwned> input{},output{};
 // Windows wchar_t is UTF-16. The Linux parity harness uses UCS-4;
 // supplementary characters pass through rather than being truncated.
 for(std::size_t i=0;i<owned.size();++i){
   const auto c=static_cast<std::make_unsigned_t<wchar_t>>(owned[i]);
   if constexpr(sizeof(wchar_t)>sizeof(std::uint16_t)){
     if(c>std::numeric_limits<std::uint16_t>::max())return unchanged;
   }
   input[i]=static_cast<std::uint16_t>(c);
 }
 std::uint32_t flags=0;
 const auto n=cybtype_correct_utf16(input.data(),static_cast<std::uint32_t>(owned.size()),
                                  output.data(),static_cast<std::uint32_t>(output.size()),
                                  static_cast<std::uint32_t>(mode),&flags);
 if(n<0||static_cast<std::size_t>(n)>output.size()||(flags&~3u))return unchanged;
 Correction result;
 result.text.reserve(static_cast<std::size_t>(n));
 for(std::int32_t i=0;i<n;++i)result.text.push_back(static_cast<wchar_t>(output[static_cast<std::size_t>(i)]));
 result.layout_changed=(flags&1u)!=0;
 return result;
}
}
