#pragma once
#include <string>
#include <string_view>
#include <utility>
// Pure form helper. Builds one draft line; never reads or writes a file,
// applies a rule, or monitors input. The existing Rust parser validates the
// complete draft before the UI displays it or saves it.
namespace cybtype {
enum class DraftKind { Word, Exception, Shortcut };
inline std::wstring_view trim_form(std::wstring_view s){
 auto first=s.find_first_not_of(L" "),last=s.find_last_not_of(L" ");
 return first==std::wstring_view::npos?std::wstring_view{}:s.substr(first,last-first+1);
}
inline int form_alphabet(wchar_t c){
 if((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z'))return 1;
 if((c>=L'а'&&c<=L'я')||(c>=L'А'&&c<=L'Я')||c==L'ё'||c==L'Ё')return 2;
 return 0;
}
inline bool make_draft_line(DraftKind kind,std::wstring_view key,std::wstring_view value,std::wstring& line){
 key=trim_form(key);value=trim_form(value);const bool shortcut=kind==DraftKind::Shortcut;
 if(key.empty()||key.size()>(shortcut?32u:40u))return false;
 const int script=form_alphabet(key.front());if(!script)return false;
 for(auto c:key)if(form_alphabet(c)!=script)return false;
 if(shortcut){
   if(value.empty()||value.size()>79)return false;
   for(auto c:value)if(c==L'|'||c<0x20||(c>=0x7f&&c<=0x9f))return false;
 }else if(!value.empty())return false;
 std::wstring ready=kind==DraftKind::Word?L"слово | ":kind==DraftKind::Exception?L"запрет | ":L"сокращение | ";
 ready+=key;if(shortcut){ready+=L" | ";ready+=value;}
 line=std::move(ready);return true;
}
inline bool append_draft_line(std::wstring_view draft,std::wstring_view line,std::wstring& result){
 if(line.empty()||line.find_first_of(L"\r\n")!=std::wstring_view::npos||draft.size()>65536||line.size()>256)return false;
 std::wstring ready(draft);
 if(!ready.empty()&&ready.back()!=L'\n')ready+=L"\r\n";
 ready+=line;ready+=L"\r\n";
 if(ready.size()>65536)return false;
 result=std::move(ready);return true;
}
}
