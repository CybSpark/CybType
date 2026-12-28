#include "shift_taps.hpp"
#include <cassert>
#include <iostream>
using cybtype::ShiftTaps;
int main(){
 ShiftTaps s;
 s.press(42,100,false,false);assert(s.pressed());assert(!s.release(42,130,false));
 s.press(42,300,false,false);assert(s.release(42,330,false));assert(!s.pressed());
 s.press(42,500,false,false);assert(!s.release(42,520,false));
 s.press(42,1000,false,false);assert(!s.release(42,1020,false));
 s.reset();s.press(42,1200,false,false);assert(!s.release(42,1500,false));
 s.press(42,1600,false,false);assert(!s.release(42,1620,false));
 s.reset();s.press(42,1700,false,false);assert(!s.release(42,1730,false));
 s.press(54,1800,false,false);assert(!s.release(54,1830,false));
 s.reset();s.press(42,1900,false,false);s.press(42,1910,true,false);assert(!s.release(42,1920,false));
 s.press(42,2000,false,true);assert(!s.release(42,2020,false));
 s.press(42,2100,false,false);assert(!s.release(42,2120,true));
 s.press(42,2200,false,false);assert(!s.release(42,2220,false));s.reset();
 s.press(42,2300,false,false);assert(!s.release(42,2320,false));
 s.reset();s.press(42,2400,false,false);assert(!s.release(54,2420,false));
 s.press(42,2500,false,false);assert(!s.release(42,2490,false));
 // Invalid or stray releases, even at the beginning of a monotonic clock.
 s.reset();assert(!s.release(0,0,false));assert(!s.release(42,1,false));
 s.press(42,0,false,false);assert(!s.release(42,250,false));
 s.press(42,700,false,false);assert(s.release(42,950,false));
 s.reset();s.press(42,10,false,false);assert(!s.release(42,20,false));
 s.press(42,471,false,false);assert(!s.release(42,480,false));
 std::cout<<"Shift tap state tests passed\n";
}
