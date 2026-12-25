#pragma once
#include <cstdint>
namespace cybtype {
// A pair of independently released short presses of the same Shift key.
// Stores only modifier timing; never characters or application content.
class ShiftTaps {
 unsigned pressed_=0,previous_=0;
 std::uint64_t down_=0,up_=0;
 public:
 static constexpr std::uint64_t MaxHold=250,MaxGap=450;
 void reset(){pressed_=previous_=0;down_=up_=0;}
 bool pressed()const{return pressed_!=0;}
 void press(unsigned physical,std::uint64_t now,bool repeat,bool modified){
   if(!physical||repeat||modified||pressed_){reset();return;}
   if(previous_&&(previous_!=physical||now<up_||now-up_>MaxGap)){reset();}
   pressed_=physical;down_=now;
 }
 bool release(unsigned physical,std::uint64_t now,bool modified){
   if(!physical||modified||pressed_!=physical||now<down_||now-down_>MaxHold){reset();return false;}
   const bool pair=previous_==physical&&down_>=up_&&down_-up_<=MaxGap;
   pressed_=0;down_=0;
   if(pair){reset();return true;}
   previous_=physical;up_=now;return false;
 }
};
}
