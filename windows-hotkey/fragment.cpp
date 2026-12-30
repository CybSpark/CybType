#include "fragment.hpp"
#include <vector>
namespace hotkey {
namespace {
bool space(wchar_t c){return c==L' '||c==L'\t'||c==L'\r'||c==L'\n';}
bool punctuation(wchar_t c){return c==L'.'||c==L','||c==L'?'||c==L'!'||c==L';'||c==L':';}
struct Piece {std::wstring_view token,word,tail,gap;bool plain=false;};
std::wstring shorten(std::wstring result,std::wstring_view fallback){
 if(result.empty()||result.back()!=L' ')return std::wstring(fallback);
 result.pop_back();return result;
}
std::wstring word_fix(std::wstring_view word,cybtype::Mode mode,bool sentence){
 const auto owned=std::wstring(word)+L" ";
 auto out=shorten(sentence?cybtype::correct_initial_boundary(owned,mode).text:
                  cybtype::correct_noninitial_boundary(owned,mode).text,word);
 return cybtype::plain_word(out)?out:std::wstring(word);
}
bool simple_pair(std::wstring_view value){
 const auto pos=value.find(L' ');
 if(pos==std::wstring_view::npos)return cybtype::plain_word(value);
 auto left=value.substr(0,pos);
 if(!left.empty()&&left.back()==L',')left.remove_suffix(1);
 return cybtype::plain_word(left)&&cybtype::plain_word(value.substr(pos+1));
}
bool sentence_end(std::wstring_view suffix){
 return !suffix.empty()&&(suffix.back()==L'.'||suffix.back()==L'!'||suffix.back()==L'?');
}
}
bool valid_utf16(std::wstring_view s){
 for(std::size_t i=0;i<s.size();++i){
   const auto u=static_cast<unsigned>(s[i]);
   if(u==0)return false;
   if(u>=0xd800&&u<=0xdbff){
     if(++i==s.size())return false;
     const auto low=static_cast<unsigned>(s[i]);if(low<0xdc00||low>0xdfff)return false;
   }else if(u>=0xdc00&&u<=0xdfff)return false;
 }
 return true;
}
std::wstring correct_fragment(std::wstring_view source,cybtype::Mode mode,bool sentence){
 if(source.empty()||source.size()>MaxText||!valid_utf16(source)||mode==cybtype::Mode::Off)return std::wstring(source);
 std::size_t pos=0;
 while(pos<source.size()&&space(source[pos]))++pos;
 std::wstring result(source.substr(0,pos));
 std::vector<Piece> pieces;
 while(pos<source.size()){
   const auto begin=pos;
   while(pos<source.size()&&!space(source[pos]))++pos;
   const auto end=pos;
   while(pos<source.size()&&space(source[pos]))++pos;
   const auto token=source.substr(begin,end-begin);
   std::size_t n=token.size();
   while(n&&punctuation(token[n-1]))--n;
   const auto word=token.substr(0,n);
   pieces.push_back({token,word,token.substr(n),source.substr(end,pos-end),
       n>0&&n<=39&&cybtype::plain_word(word)});
 }
 bool technical_line=false;
 bool line_start=true;
 for(std::size_t i=0;i<pieces.size();++i){
   const auto& a=pieces[i];
   // Explicit code prefixes protect the remainder of that line. Never
   // turn URLs, mixed numbers, paths, identifiers or unsupported scripts
   // into prose. Unknown tokens also do not establish sentence context.
   if(line_start&&a.plain&&cybtype::technical_prefix(a.word))technical_line=true;
   if(!a.plain||technical_line){
     result.append(a.token);result.append(a.gap);
     if(a.gap.find_first_of(L"\r\n")!=std::wstring_view::npos){technical_line=false;line_start=true;}
     else line_start=false;
     sentence=false;continue;
   }
   const auto one=word_fix(a.word,mode,sentence);
   bool joined=false;
   if(i+1<pieces.size()&&a.gap==L" "&&a.tail.empty()&&
      !cybtype::technical_prefix(a.word)){
     const auto& b=pieces[i+1];
     if(b.plain&&a.word.size()+b.word.size()+2<=80){
       const auto raw=std::wstring(a.word)+L" "+std::wstring(b.word);
       auto candidate=shorten(sentence?cybtype::correct_initial_boundary(raw+L" ",mode).text:
                                        cybtype::correct_noninitial_boundary(raw+L" ",mode).text,raw);
       // A two-word change may leave the left token intact. Merge its
       // independently justified repair only when that exact token remains;
       // never combine an isolated repair with an unrelated split.
       if(candidate!=raw&&one!=a.word){
         if(candidate.compare(0,a.word.size()+1,std::wstring(a.word)+L" ")==0||
            candidate.compare(0,a.word.size()+2,std::wstring(a.word)+L", ")==0)
           candidate.replace(0,a.word.size(),one);
         else candidate=raw;
       }
       if(candidate!=raw&&simple_pair(candidate)){
         result.append(candidate);result.append(b.tail);result.append(b.gap);
         sentence=sentence_end(b.tail)&&!b.gap.empty();
         line_start=b.gap.find_first_of(L"\r\n")!=std::wstring_view::npos;
         ++i;joined=true;
       }
     }
   }
   if(!joined){
     result.append(one);result.append(a.tail);result.append(a.gap);
     sentence=sentence_end(a.tail)&&!a.gap.empty();
     line_start=a.gap.find_first_of(L"\r\n")!=std::wstring_view::npos;
   }
   if(result.size()>MaxText*2)return std::wstring(source);
 }
 return result;
}
}
