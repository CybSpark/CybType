#pragma once
namespace cybtype {
// Positions and counts only. No raw key characters or document content.
// A baseline proves a prior collapsed position, never a typed character.
// Permit one cold pre-key metadata attempt until a full ordinary-document
// snapshot is independently verified again. No timing, key, or text storage.
class WordColdProbeGate {
 bool attempted_=false,paragraph_refresh_=false;
 public:
 bool claim(bool established)noexcept{
   if(established||attempted_)return false;
   attempted_=true;return true;
 }
 // Reset the throttle only, not a pending paragraph-entry refresh.
 void reset()noexcept{attempted_=false;}
 void detach()noexcept{attempted_=false;paragraph_refresh_=false;}
 void after_enter()noexcept{paragraph_refresh_=true;}
 bool paragraph_refresh_pending()const noexcept{return paragraph_refresh_;}
 bool take_paragraph_refresh()noexcept{
   const bool needed=paragraph_refresh_;paragraph_refresh_=false;return needed;
 }
};
class WordCaretChain {
 long last_=-1, confirmed_space_=-1;
 unsigned count_=0;
 bool space_observed_=false,space_verified_=false;
 enum class IdleSeed{None,Ready};
 IdleSeed idle_seed_=IdleSeed::None;
 enum class Retry{None,Letter,Space};
 Retry retry_=Retry::None;
 public:
 void reset()noexcept{last_=-1;confirmed_space_=-1;count_=0;space_observed_=space_verified_=false;idle_seed_=IdleSeed::None;retry_=Retry::None;}
 void baseline(long pos)noexcept{last_=pos>=0?pos:-1;confirmed_space_=-1;count_=0;space_observed_=space_verified_=false;idle_seed_=IdleSeed::None;retry_=Retry::None;}
 // No character is inferred. The caller must independently verify two
 // matching metadata-only samples before the next physical key.
 bool seed_idle_baseline(long first,long second)noexcept{
   if(count_!=0||established()||first<0||first!=second||first>=2147483647L)return false;
   baseline(first);idle_seed_=IdleSeed::Ready;return true;
 }
 // A zero delta may mean Word's position sample was taken before it
 // finished the current key. Re-observe only a known fresh chain (or a
 // verified idle or Space seed), exactly once; a zero never counts as a letter.
 bool begin_zero_retry(long pos,bool boundary)noexcept{
   if(retry_!=Retry::None||last_<0||last_>=2147483647L||pos!=last_)return false;
   if(boundary){if(count_<2)return false;retry_=Retry::Space;}
   else {
     if(count_>=40||(count_==0&&idle_seed_!=IdleSeed::Ready&&!space_verified_))return false;
     retry_=Retry::Letter;
   }
   return true;
 }
 bool complete_zero_letter(long pos)noexcept{
   if(retry_!=Retry::Letter||last_<0||last_>=2147483647L||pos!=last_+1){reset();return false;}
   retry_=Retry::None;idle_seed_=IdleSeed::None;return letter(pos);
 }
 unsigned complete_zero_space(long pos)noexcept{
   if(retry_!=Retry::Space||last_<0||last_>=2147483647L||pos!=last_+1){reset();return 0;}
   retry_=Retry::None;return space(pos);
 }
 // Dedicated first-letter wrappers retained for prior regression cases.
 bool begin_idle_first_retry(long pos)noexcept{
   return idle_ready()&&count_==0&&begin_zero_retry(pos,false);
 }
 bool complete_idle_first_retry(long pos)noexcept{
   if(!idle_retrying()){reset();return false;}
   return complete_zero_letter(pos);
 }
 bool letter(long pos)noexcept{
   if(retry_!=Retry::None){reset();return false;}
   idle_seed_=IdleSeed::None;
   space_observed_=space_verified_=false;
   // Native Word's per-key metadata can still be one position late after
   // the independently confirmed Space. Choose only between the two
   // previously proved baselines on the very next letter. All later
   // positions must be exactly consecutive; never skip or recover text.
   if(count_==0&&confirmed_space_>=0&&confirmed_space_<2147483647L&&
      pos==confirmed_space_+1)last_=confirmed_space_;
   confirmed_space_=-1;
   if(last_<0||last_>=2147483647L||pos!=last_+1||count_>=40){baseline(pos);return false;}
   last_=pos;++count_;return true;
 }
 unsigned space(long pos)noexcept{
   if(retry_!=Retry::None){reset();return 0;}
   const unsigned result=count_>=2&&last_>=0&&last_<2147483647L&&pos==last_+1?count_:0;
   baseline(pos);space_observed_=result!=0;return result;
 }
 // Called only by the fresh asynchronous TSF read after independently
 // proving an exact complete token, ASCII Space and lexical left boundary.
 // A neutral word needs no edit, but its confirmed empty baseline permits
 // one deferred +1 observation of the next physical letter. No zero is
 // counted, no earlier token is recovered, and a generic baseline is not proof.
 bool verify_observed_space(long pos)noexcept{
   if(!space_observed_||space_verified_||retry_!=Retry::None||count_!=0||
      last_<0||last_!=pos||last_>=2147483647L)return false;
   space_verified_=true;return true;
 }
 // Called only after an independently verified, successful native Word
 // transaction for the same fresh Space. A stale baseline or a partially
 // typed next token must never be repaired or adopted.
 bool reconcile_space(long expected,long resolved)noexcept{
   if(retry_!=Retry::None||count_!=0||last_<0||last_!=expected||expected>=2147483647L||resolved!=expected+1)return false;
   confirmed_space_=resolved;return true;
 }
 bool idle_ready()const noexcept{return idle_seed_==IdleSeed::Ready&&retry_==Retry::None;}
 bool idle_retrying()const noexcept{return idle_seed_==IdleSeed::Ready&&retry_==Retry::Letter;}
 bool retrying()const noexcept{return retry_!=Retry::None;}
 unsigned count()const noexcept{return count_;}
 bool established()const noexcept{return last_>=0;}
};
}
