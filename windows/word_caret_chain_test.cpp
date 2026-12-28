#include "word_caret_chain.hpp"
#include <cassert>
#include <iostream>

int main() {
 using cybtype::WordCaretChain;
 WordCaretChain chain;
 chain.baseline(10);
 assert(chain.letter(11) && chain.letter(12));
 assert(chain.space(13)==2);
 // Native Word's independent transaction confirms the one previously
 // observed Space was committed at 14, not 13.
 assert(chain.reconcile_space(13,14));
 assert(chain.letter(15) && chain.letter(16) && chain.letter(17));
 assert(chain.space(18)==3); // following token includes its first letter
 assert(!chain.reconcile_space(13,14)); // stale boundary
 assert(!chain.reconcile_space(18,20)); // arbitrary motion not accepted
 assert(!chain.reconcile_space(18,17)); // reverse motion not accepted
 assert(!chain.reconcile_space(18,18)); // no repair needed
 assert(chain.letter(19));
 assert(!chain.reconcile_space(19,20)); // never rebase mid-token
 chain.reset();
 assert(!chain.reconcile_space(0,1)); // no established position
 chain.baseline(2147483647L);
 assert(!chain.reconcile_space(2147483647L,2147483647L));
 std::cout << "PASS: exact confirmed boundary rebase; stale, mixed, reverse and wider offsets rejected.\n";
}
