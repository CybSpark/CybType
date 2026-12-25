#pragma once
#include <string_view>
namespace cybtype {
enum class Alphabet { None, English, Russian };
inline Alphabet word_alphabet(std::wstring_view word) {
 if(word.empty())return Alphabet::None;
 Alphabet result=Alphabet::None;
 for(wchar_t c:word){
   Alphabet a=(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')?Alphabet::English:
     (c>=L'А'&&c<=L'Я')||(c>=L'а'&&c<=L'я')||c==L'Ё'||c==L'ё'?Alphabet::Russian:Alphabet::None;
   if(a==Alphabet::None||(result!=Alphabet::None&&result!=a))return Alphabet::None;
   result=a;
 }
 return result;
}
struct LayoutTransition { Alphabet source=Alphabet::None,target=Alphabet::None; };
inline LayoutTransition layout_transition(std::wstring_view before,std::wstring_view after){
 if(before.empty()||after.empty()||before.back()!=L' '||after.back()!=L' ')return {};
 before.remove_suffix(1);after.remove_suffix(1);
 // At most one unchanged ordinary prefix word can be retained. Do not
 // infer a switch from punctuation, different prefixes, or mixed scripts.
 const auto bs=before.find(L' '),as=after.find(L' ');
 if(bs!=as)return {};
 if(bs!=std::wstring_view::npos){
   const auto prefix=before.substr(0,bs);
   if(word_alphabet(prefix)==Alphabet::None||prefix!=after.substr(0,as))return {};
   before.remove_prefix(bs+1);after.remove_prefix(as+1);
 }
 auto source=word_alphabet(before),target=word_alphabet(after);
 if(source==Alphabet::None||target==Alphabet::None||source==target)return {};
 return {source,target};
}
}
