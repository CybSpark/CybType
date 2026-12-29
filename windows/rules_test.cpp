#include "rules.hpp"
#include <cassert>
#include <iostream>
using cybtype::correct_boundary;
int main(){
 assert(correct_boundary(L"ghbdtn ").text==L"привет ");
 assert(correct_boundary(L"ghbdtn ").layout_changed);
 assert(correct_boundary(L"руддщ ").text==L"hello ");
 assert(correct_boundary(L"здра вствуйте ").text==L"здравствуйте ");
 assert(correct_boundary(L"ПРивет ").text==L"Привет ");
 assert(correct_boundary(L"спосибо ").text==L"спасибо ");
 assert(correct_boundary(L"знаю что ").text==L"знаю, что ");
 assert(correct_boundary(L"он приехала ").text==L"он приехал ");
 assert(correct_boundary(L"зеленый ").text==L"зелёный ");
 assert(correct_boundary(L"в в ").text==L"в ");
 assert(correct_boundary(L"в москве ").text==L"в Москве ");
 assert(correct_boundary(L"test@example.com ").text==L"test@example.com ");
 assert(correct_boundary(L"ghbdtn42 ").text==L"ghbdtn42 ");
 assert(correct_boundary(L"GHBDTN ").text==L"GHBDTN ");
 assert(correct_boundary(L"руenglish ").text==L"руenglish ");
 assert(correct_boundary(L"ghbdtn").text==L"ghbdtn");
 assert(correct_boundary(L" ghbdtn ").text==L" ghbdtn ");
 assert(!correct_boundary(L" ghbdtn ").layout_changed);
 assert(correct_boundary(L" руддщ ",cybtype::Mode::Lite).text==L" руддщ ");
 assert(correct_boundary(std::wstring(81,L'a')+L" ").text==std::wstring(81,L'a')+L" ");
 assert(correct_boundary(L"а неизвестно ").text==L"а неизвестно ");
 assert(correct_boundary(L"знаю что ",cybtype::Mode::Lite).text==L"знаю что ");
 assert(correct_boundary(L"ghbdtn ",cybtype::Mode::Lite).text==L"привет ");
 assert(correct_boundary(L"ghbdtn ",cybtype::Mode::Off).text==L"ghbdtn ");
 cybtype::Dictionary personal;std::uint32_t err=0;
 assert(personal.assign(u8"word|киберзащита\nexception|ghbdtn\nshortcut|дбр|Добрый день\n",err));
 assert(correct_boundary(L"ghbdtn ",cybtype::Mode::Smart,&personal).text==L"ghbdtn ");
 assert(correct_boundary(L"дбр ",cybtype::Mode::Smart,&personal).text==L"Добрый день ");
 assert(cybtype::suggest(L"киберз",&personal)==L"киберзащита");
 assert(!personal.assign("word|ok\nbad|invalid",err)&&err==2);
 assert(correct_boundary(L"дбр ",cybtype::Mode::Smart,&personal).text==L"Добрый день ");
 personal.clear();
 assert(correct_boundary(L"ghbdtn ",cybtype::Mode::Smart,&personal).text==L"привет ");
 using cybtype::correct_word_boundary;
 assert(correct_word_boundary(L"ghbdtn ").layout_changed);
 assert(correct_word_boundary(L"превет ").text==L"привет ");
 assert(!correct_word_boundary(L"превет ").layout_changed);
 assert(correct_word_boundary(L"recieve ").text==L"receive ");
 assert(correct_word_boundary(L"зеленый ").text==L"зелёный ");
 assert(correct_word_boundary(L"ПРивет ").text==L"Привет ");
 assert(correct_word_boundary(L"helllo ").text==L"helllo ");
 assert(correct_word_boundary(L"здра вствуйте ").text==L"здра вствуйте ");
 assert(correct_word_boundary(L"teh ",cybtype::Mode::Off).text==L"teh ");
 assert(personal.assign(u8"exception|привет\nshortcut|teh|fox\n",err));
 assert(correct_word_boundary(L"превет ",cybtype::Mode::Smart,&personal).text==L"превет ");
 assert(correct_word_boundary(L"teh ",cybtype::Mode::Smart,&personal).text==L"teh ");
 assert(cybtype::correct_initial_boundary(L"hello ").text==L"Hello ");
 assert(cybtype::correct_initial_boundary(L"привет ").text==L"Привет ");
 assert(cybtype::correct_initial_boundary(L"ghbdtn ").text==L"привет ");
 assert(cybtype::correct_initial_boundary(L"const ").text==L"const ");
 assert(cybtype::correct_initial_boundary(L"hello ",cybtype::Mode::Lite).text==L"hello ");
 std::cout<<"Native rules, initial capitals and Word equal-length policy passed\n";
}
