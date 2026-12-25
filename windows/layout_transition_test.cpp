#include "layout_transition.hpp"
#include <cassert>
#include <iostream>
using cybtype::Alphabet;using cybtype::layout_transition;
int main(){
 auto check=[](std::wstring_view b,std::wstring_view a,Alphabet target){assert(layout_transition(b,a).target==target);};
 check(L"ghbdtn ",L"привет ",Alphabet::Russian);
 check(L"руддщ ",L"hello ",Alphabet::English);
 check(L"hello ghbdtn ",L"hello привет ",Alphabet::Russian);
 assert(layout_transition(L"hello ghbdtn ",L"hello привет ").source==Alphabet::English);
 assert(layout_transition(L"привет руддщ ",L"привет hello ").source==Alphabet::Russian);
 check(L"привет руддщ ",L"привет hello ",Alphabet::English);
 check(L"hello ghbdtn ",L"other привет ",Alphabet::None);
 check(L"hello ghbdtn ",L"hello, привет ",Alphabet::None);
 check(L"hello ghbdtn ",L"hello привет",Alphabet::None);
 check(L"hello ghbdtn ",L"hello another ",Alphabet::None);
 check(L"hello mixedЯ ",L"hello привет ",Alphabet::None);
 check(L"hello ghbdtn ",L"hello прив3т ",Alphabet::None);
 check(L"hello ghbdtn ",L"hello ",Alphabet::None);
 check(L"hello ghbdtn ",L"hello  привет ",Alphabet::None);
 check(L"one two ghbdtn ",L"one two привет ",Alphabet::None);
 check(L" ghbdtn ",L" привет ",Alphabet::None);
 check(L"hello  ghbdtn ",L"hello  привет ",Alphabet::None);
 std::wcout<<L"17 layout transition assertions passed\n";
}
