#pragma once
namespace cybtype {
// Positions and counts only. No raw key characters or document content.
// A baseline proves a prior collapsed position, never a typed character.
// Permit one cold pre-key metadata attempt until a full ordinary-document
// snapshot is independently verified again. No timing, key, or text storage.
class WordColdProbeGate {
 bool attempted_=false;
 public:
 bool claim(bool established)noexcept{
   if(established||attempted_)return false;
   attempted_=true;return true;
 }
 void reset()noexcept{attempted_=false;}
};
class WordCaretChain {
 long last_=-1, confirmed_space_=-1;
 unsigned count_=0;
 enum class IdleSeed{None,Ready,Retrying};
 IdleSeed idle_seed_=IdleSeed::None;
 public:
 void reset()noexcept{last_=-1;confirmed_space_=-1;count_=0;idle_seed_=IdleSeed::None;}
 void baseline(long pos)noexcept{last_=pos>=0?pos:-1;confirmed_space_=-1;count_=0;idle_seed_=IdleSeed::None;}
 // No character is inferred. The caller must independently verify two
 // matching metadata-only samples before the next physical key.
 bool seed_idle_baseline(long first,long second)noexcept{
   if(count_!=0||established()||first<0||first!=second||first>=2147483647L)return false;
   baseline(first);idle_seed_=IdleSeed::Ready;return true;
 }
 // One delayed observation is permitted when the first physical letter
 // had a freshly proved idle baseline but the posted sample has not moved.
 // That zero delta NEVER counts as input.
 bool begin_idle_first_retry(long pos)noexcept{
   if(idle_seed_!=IdleSeed::Ready||count_!=0||last_<0||pos!=last_)return false;
   idle_seed_=IdleSeed::Retrying;return true;
 }
 bool complete_idle_first_retry(long pos)noexcept{
   if(idle_seed_!=IdleSeed::Retrying||count_!=0||last_<0||
      last_>=2147483647L||pos!=last_+1){reset();return false;}
   idle_seed_=IdleSeed::None;return letter(pos);
 }
 bool letter(long pos)noexcept{
   if(idle_seed_==IdleSeed::Retrying){reset();return false;}
   idle_seed_=IdleSeed::None;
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
   const unsigned result=count_>=2&&last_>=0&&last_<2147483647L&&pos==last_+1?count_:0;
   baseline(pos);return result;
 }
 // Called only after an independently verified, successful native Word
 // transaction for the same fresh Space. A stale baseline or a partially
 // typed next token must never be repaired or adopted.
 bool reconcile_space(long expected,long resolved)noexcept{
   if(count_!=0||last_<0||last_!=expected||expected>=2147483647L||resolved!=expected+1)return false;
   confirmed_space_=resolved;return true;
 }
 bool idle_ready()const noexcept{return idle_seed_==IdleSeed::Ready;}
 bool idle_retrying()const noexcept{return idle_seed_==IdleSeed::Retrying;}
 unsigned count()const noexcept{return count_;}
 bool established()const noexcept{return last_>=0;}
};
}
