#include "dictionary_draft.hpp"
#include <cassert>
#include <iostream>
using namespace cybtype;
int main(){
 std::wstring line=L"untouched";
 assert(make_draft_line(DraftKind::Word,L"  киберзащита  ",L"",line)&&line==L"слово | киберзащита");
 assert(make_draft_line(DraftKind::Exception,L"ghbdtn",L"",line)&&line==L"запрет | ghbdtn");
 assert(make_draft_line(DraftKind::Shortcut,L"дбр",L"Добрый день",line)&&line==L"сокращение | дбр | Добрый день");
 const auto saved=line;
 for(auto key:{L"",L"invalid|word",L"aб",L"123",L"test@example.org",L"hello\nworld"}){
   assert(!make_draft_line(DraftKind::Word,key,L"",line)&&line==saved);
 }
 for(auto value:{L"",L"two|words",L"two\nwords",L"two\twords"}){
   assert(!make_draft_line(DraftKind::Shortcut,L"дбр",value,line)&&line==saved);
 }
 assert(!make_draft_line(DraftKind::Exception,L"hello",L"unwanted",line));
 assert(!make_draft_line(DraftKind::Shortcut,std::wstring(33,L'a'),L"word",line));
 assert(!make_draft_line(DraftKind::Shortcut,L"abc",std::wstring(80,L'a'),line));
 std::wstring draft;
 assert(append_draft_line(L"# synthetic",saved,draft)&&draft==L"# synthetic\r\nсокращение | дбр | Добрый день\r\n");
 const auto old=draft;assert(!append_draft_line(std::wstring(65536,L'a'),saved,draft)&&draft==old);
 assert(!append_draft_line(L"",L"a\nb",draft)&&draft==old);
 std::cout<<"PASS: guided draft format, bounds and no partial change.\n";
}
