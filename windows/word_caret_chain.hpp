#pragma once
namespace cybtype {
// Positions and counts only. No raw key characters or document content.
// A baseline proves a prior collapsed position, never a typed character.
class WordCaretChain {
 long last_=-1;
 unsigned count_=0;
 public:
 void reset()noexcept{last_=-1;count_=0;}
 void baseline(long pos)noexcept{last_=pos>=0?pos:-1;count_=0;}
 bool letter(long pos)noexcept{
   if(last_<0||last_>=2147483647L||pos!=last_+1||count_>=40){baseline(pos);return false;}
   last_=pos;++count_;return true;
 }
 unsigned space(long pos)noexcept{
   const unsigned result=count_>=2&&last_>=0&&last_<2147483647L&&pos==last_+1?count_:0;
   baseline(pos);return result;
 }
 unsigned count()const noexcept{return count_;}
 bool established()const noexcept{return last_>=0;}
};
}
