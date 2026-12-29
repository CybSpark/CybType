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
 // Regression from real Word x86: its per-key samples can remain one
 // position behind even after the native replacement confirms +1.
 chain.baseline(20);
 assert(chain.letter(21)&&chain.letter(22)&&chain.space(23)==2);
 assert(chain.reconcile_space(23,24));
 assert(chain.letter(24)&&chain.letter(25)&&chain.letter(26));
 assert(chain.space(27)==3);
 // The alternative can be chosen only once; it is not permission
 // to skip a position later inside the token.
 chain.baseline(30);
 assert(chain.letter(31)&&chain.letter(32)&&chain.space(33)==2);
 assert(chain.reconcile_space(33,34));
 assert(!chain.letter(36)); // unexpected jump: neither confirmed baseline
 assert(chain.count()==0&&chain.space(37)==0);
 chain.baseline(40);
 assert(chain.letter(41)&&chain.letter(42)&&chain.space(43)==2);
 assert(chain.reconcile_space(43,44));
 assert(chain.letter(44));
 assert(!chain.letter(46)); // mid-token catch-up is still rejected
 assert(chain.count()==0&&chain.space(47)==0);
 chain.reset();
 chain.baseline(50);
 assert(chain.letter(51)&&chain.letter(52)&&chain.space(53)==2);
 assert(chain.reconcile_space(53,54));
 chain.reset();
 assert(!chain.letter(55)); // invalidation erases both baselines
 assert(chain.count()==0);
 // Cold document entry: two independent ordinary-document position
 // samples establish an empty baseline before first physical input.
 chain.reset();
 assert(chain.seed_idle_baseline(100,100));
 assert(chain.letter(101)&&chain.letter(102)&&chain.letter(103));
 assert(chain.space(104)==3);
 chain.reset();
 assert(!chain.seed_idle_baseline(100,101));
 assert(!chain.established());
 assert(!chain.seed_idle_baseline(-1,-1));
 assert(chain.seed_idle_baseline(100,100));
 assert(chain.letter(101));
 assert(!chain.seed_idle_baseline(101,101)); // never replace an active token
 assert(chain.count()==1);
 // In cold Word, the first posted sample may still show the exact
 // pre-key position. It is not a character until a later fresh +1.
 chain.reset();
 assert(chain.seed_idle_baseline(60,60));
 assert(chain.idle_ready()&&!chain.idle_retrying());
 assert(chain.begin_idle_first_retry(60));
 assert(!chain.idle_ready()&&chain.idle_retrying()&&chain.count()==0);
 assert(chain.complete_idle_first_retry(61)&&chain.count()==1);
 assert(!chain.idle_ready()&&!chain.idle_retrying());
 assert(chain.letter(62)&&chain.space(63)==2);
 chain.reset();
 assert(chain.seed_idle_baseline(60,60));
 assert(chain.begin_idle_first_retry(60));
 assert(!chain.complete_idle_first_retry(60)&&chain.count()==0);
 chain.reset();
 assert(chain.seed_idle_baseline(60,60));
 assert(chain.begin_idle_first_retry(60));
 assert(!chain.complete_idle_first_retry(62)&&chain.count()==0);
 chain.reset();
 assert(chain.seed_idle_baseline(60,60));
 assert(chain.begin_idle_first_retry(60));
 chain.reset();
 assert(!chain.idle_ready()&&!chain.idle_retrying());
 assert(!chain.complete_idle_first_retry(61)&&chain.count()==0);
 chain.baseline(60);
 assert(!chain.begin_idle_first_retry(60)); // no pre-input idle proof
 // Sweep all small first/second-position combinations and cancel paths.
 // This does not model Word's event timing; it verifies the numeric chain
 // cannot count a zero, repeated or skipped observation as fresh input.
 unsigned cases=0;
 for(long first=58;first<=63;++first){
   for(long second=58;second<=64;++second){
     for(bool invalidate:{false,true}){
       chain.reset();assert(chain.seed_idle_baseline(60,60));
       if(chain.begin_idle_first_retry(first)){
         if(invalidate)chain.reset();
         const bool confirmed=chain.complete_idle_first_retry(second);
         assert(confirmed==(!invalidate&&second==61));
         assert(chain.count()==(confirmed?1u:0u));
       }else{
         assert(chain.letter(first)==(first==61));
         if(invalidate)chain.reset();
         const bool confirmed=chain.letter(second);
         assert(confirmed==(!invalidate&&first>=0&&second==first+1));
         assert(chain.count()<=2);
         if(invalidate)assert(chain.count()==0);
         if(first!=61)assert(chain.count()<=1);
       }
       ++cases;
     }
   }
 }
 assert(cases==84);
 // No cancellation path may re-use a previously confirmed space.
 for(long pos=68;pos<=75;++pos){
   chain.baseline(68);
   assert(chain.letter(69)&&chain.letter(70)&&chain.space(71)==2);
   assert(chain.reconcile_space(71,72));
   chain.reset();
   assert(!chain.letter(pos));
   assert(chain.space(pos+1)==0);
 }
 // Cold pre-key probes are one-shot until an independently confirmed full
 // ordinary-document snapshot or exact context reset; a denied host never
 // triggers another synchronous probe on each successive letter.
 cybtype::WordColdProbeGate gate;
 assert(!gate.claim(true));
 assert(gate.claim(false));
 assert(!gate.claim(false)&&!gate.claim(true));
 gate.reset(); assert(gate.claim(false));
 gate.reset(); assert(!gate.claim(true)&&gate.claim(false));
 // A new cold baseline may start after an idle/expired chain, but it does
 // not infer the first letter. It must observe an exact subsequent +1.
 chain.baseline(120);assert(chain.letter(121));
 chain.reset();assert(chain.seed_idle_baseline(121,121));
 assert(!chain.letter(123));assert(chain.count()==0);
 chain.reset();assert(chain.seed_idle_baseline(121,121));
 assert(chain.letter(122)&&chain.letter(123)&&chain.space(124)==2);
 // Cold chain after a correct first-letter retry: Word may again report
 // the prior position on the *next* key. Old code letter(101) erased the
 // first confirmed count, yielding a partial candidate on Space.
 chain.reset();assert(chain.seed_idle_baseline(100,100));
 assert(chain.begin_idle_first_retry(100)&&chain.complete_idle_first_retry(101));
 assert(!chain.letter(101)&&chain.count()==0); // reproduces old caller's loss
 chain.reset();assert(chain.seed_idle_baseline(100,100));
 assert(chain.begin_idle_first_retry(100)&&chain.complete_idle_first_retry(101));
 assert(chain.count()==1);
 assert(chain.begin_zero_retry(101,false)&&chain.retrying()&&chain.count()==1);
 assert(!chain.begin_zero_retry(101,false)); // no nested/repeated retry
 assert(chain.complete_zero_letter(102)&&chain.count()==2);
 for(long n=102;n<106;++n){
   assert(chain.begin_zero_retry(n,false));
   assert(chain.complete_zero_letter(n+1));
 }
 assert(chain.count()==6);
 assert(chain.begin_zero_retry(106,true)&&chain.count()==6);
 assert(chain.complete_zero_space(107)==6&&!chain.retrying());
 // The confirmed boundary is a new baseline, never a permission to count
 // a zero on the first letter without an independently proved idle seed.
 assert(!chain.begin_zero_retry(107,false));
 assert(chain.letter(108));
 assert(chain.begin_zero_retry(108,false));
 assert(!chain.complete_zero_letter(110)&&chain.count()==0); // +2 rejected
 chain.reset();assert(chain.seed_idle_baseline(200,200)&&chain.letter(201));
 assert(chain.begin_zero_retry(201,false));
 assert(!chain.complete_zero_letter(201)&&chain.count()==0); // zero rejected
 chain.baseline(300);assert(chain.letter(301)&&chain.letter(302));
 assert(chain.begin_zero_retry(302,true));
 chain.reset();assert(chain.complete_zero_space(303)==0); // cancellation
 chain.baseline(400);assert(chain.letter(401)&&chain.letter(402));
 assert(chain.begin_zero_retry(402,true));
 assert(!chain.complete_zero_letter(403)); // wrong intent
 chain.baseline(500);assert(chain.letter(501));
 assert(!chain.begin_zero_retry(501,true)); // too short
 // Live v12 Word: a neutral first word was not corrected, then the
 // first letter of the next word observed zero native movement. The old
 // empty-boundary path rejected this sample and subsequent letters made
 // a partial token, correctly refused by the lexical-left-boundary gate.
 chain.baseline(100);assert(chain.letter(101)&&chain.letter(102)&&chain.space(103)==2);
 assert(!chain.begin_zero_retry(103,false)); // no independent TSF proof yet
 assert(!chain.verify_observed_space(102)&&!chain.verify_observed_space(104));
 assert(chain.verify_observed_space(103)&&!chain.verify_observed_space(103));
 assert(chain.begin_zero_retry(103,false));
 assert(!chain.verify_observed_space(103)); // cannot change an active retry
 assert(chain.complete_zero_letter(104)&&chain.count()==1);
 for(long n=105;n<=109;++n)assert(chain.letter(n));
 assert(chain.space(110)==6); // complete next word, not partial suffix
 assert(!chain.begin_zero_retry(110,false)); // requires its own independent proof
 // Unknown, stale, generic, cancelled, too-short, or wrong-generation
 // work must never manufacture a verified boundary from an empty position.
 chain.baseline(200);assert(!chain.verify_observed_space(200));
 assert(chain.letter(201)&&chain.space(202)==0);
 assert(!chain.verify_observed_space(202)&&!chain.begin_zero_retry(202,false));
 chain.baseline(200);assert(chain.letter(201)&&chain.letter(202)&&chain.space(203)==2);
 assert(chain.verify_observed_space(203));chain.reset();
 assert(!chain.verify_observed_space(203)&&!chain.begin_zero_retry(203,false));
 for(long delta:{-1L,0L,2L,3L}){
   chain.baseline(200);assert(chain.letter(201)&&chain.letter(202)&&chain.space(203)==2);
   assert(chain.verify_observed_space(203)&&chain.begin_zero_retry(203,false));
   assert(!chain.complete_zero_letter(203+delta)&&chain.count()==0);
   assert(!chain.verify_observed_space(203)&&!chain.begin_zero_retry(203,false));
 }
 chain.baseline(200);assert(chain.letter(201)&&chain.letter(202)&&chain.space(203)==2);
 assert(chain.verify_observed_space(203)&&chain.letter(204));
 assert(!chain.verify_observed_space(203)&&chain.count()==1);
 // The same proof supports delayed Space observation, but never a second
 // Space that was not itself delivered and independently verified.
 chain.baseline(200);assert(chain.letter(201)&&chain.letter(202));
 assert(chain.begin_zero_retry(202,true)&&chain.complete_zero_space(203)==2);
 assert(chain.verify_observed_space(203)&&!chain.begin_zero_retry(203,true));
 assert(chain.begin_zero_retry(203,false)&&chain.complete_zero_letter(204));
 // Enter may have been observed before Word commits its paragraph break.
 // Even a positive asynchronous preflight must not consume this one-shot
 // requirement; the next physical letter requires a fresh pre-key proof.
 gate.detach();assert(!gate.paragraph_refresh_pending());
 gate.after_enter();assert(gate.paragraph_refresh_pending());
 gate.reset();assert(gate.paragraph_refresh_pending());
 assert(gate.take_paragraph_refresh()&&!gate.take_paragraph_refresh());
 gate.after_enter();gate.detach();assert(!gate.take_paragraph_refresh());
 // Model a stale pre-Enter seed. After invalidation, only two fresh equal
 // pre-key samples establish the new collapsed baseline.
 chain.reset();assert(chain.seed_idle_baseline(100,100));
 gate.after_enter();assert(gate.take_paragraph_refresh());chain.reset();
 assert(!chain.seed_idle_baseline(100,101));assert(!chain.established());
 assert(chain.seed_idle_baseline(101,101));
 assert(chain.begin_zero_retry(101,false)&&chain.complete_zero_letter(102));
 assert(chain.letter(103)&&chain.space(104)==2);
 // Exhaust all valid immediate/delayed observation patterns for 2–12
 // letters plus Space. Invalid retry deltas must never yield a word.
 unsigned valid_patterns=0,invalid_deltas=0;
 for(unsigned len=2;len<=12;++len){
   for(unsigned pattern=0;pattern<(1u<<(len+1));++pattern){
     chain.reset();long pos=100;assert(chain.seed_idle_baseline(pos,pos));
     for(unsigned i=0;i<len;++i){
       if((pattern>>i)&1u){assert(chain.begin_zero_retry(pos,false));assert(chain.complete_zero_letter(++pos));}
       else assert(chain.letter(++pos));
     }
     unsigned n=0;
     if((pattern>>len)&1u){assert(chain.begin_zero_retry(pos,true));n=chain.complete_zero_space(++pos);}
     else n=chain.space(++pos);
     assert(n==len);++valid_patterns;
   }
   for(unsigned bad=0;bad<len;++bad){for(long delta:{-1L,0L,2L,3L}){
     chain.reset();long pos=100;assert(chain.seed_idle_baseline(pos,pos));
     for(unsigned i=0;i<bad;++i)assert(chain.letter(++pos));
     assert(chain.begin_zero_retry(pos,false));assert(!chain.complete_zero_letter(pos+delta));
     assert(chain.count()==0&&chain.space(pos+delta+1)==0);++invalid_deltas;
   }}
 }
 assert(valid_patterns==16376&&invalid_deltas==308);
 std::cout << "PASS: lagged and settled first-letter samples; later jumps, stale and invalidated boundaries rejected.\n";
}
