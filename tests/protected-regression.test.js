const test=require("node:test");
const assert=require("node:assert/strict");
const {correctText,correctTail}=require("../web/engine.js");

test("deterministic protected token and known command corpus stays literal in all modes",()=>{
 const tokens=["ghbdtn","руддщ","превет","docment","accdess","pepole","computerr","автроматически"];
 const protectedForms=[
  w=>w+"99",w=>"99"+w,w=>"https://example.invalid/"+w,
  w=>w+"@example.invalid",w=>"/synthetic/"+w,w=>"C:\\synthetic\\"+w,
  w=>"item_"+w,w=>w+"_item",w=>"0x"+w,w=>"aб"+w,
  w=>w+"\u0301",w=>"\u202e"+w,w=>"🙂"+w
 ];
 let checked=0;
 for(const mode of ["smart","lite","off"]){
  for(const word of tokens){
   for(const form of protectedForms){
    const text=form(word)+" ";
    assert.equal(correctText(text,{mode}).text,text);
    assert.equal(correctTail(text,{mode}).text,text);
    checked+=2;
   }
   for(const prefix of ["git","ssh","sudo","npm","docker","SELECT","UPDATE"]){
    const text=prefix+" "+word+" ";
    assert.equal(correctText(text,{mode}).text,text);
    assert.equal(correctTail(text,{mode}).text,text);
    checked+=2;
   }
  }
 }
 assert.equal(checked,960);
});
test("bounded tail keeps the unexamined prefix and mode off is exact under deterministic mixed Unicode",()=>{
 let s=0x5298f183;
 const random=()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return s>>>0};
 const alphabet=["a","я","A","Я","ё","🙂","\u0301","\u202e","\u00a0","\0"," ","\n","/","@","9","_"];
 for(let i=0;i<2000;i++){
  const t=Array.from({length:random()%90},()=>alphabet[random()%alphabet.length]).join("");
  assert.equal(correctText(t,{mode:"off"}).text,t);
  assert.equal(correctTail(t,{mode:"off"}).text,t);
  const old="synthetic prior line\n".repeat(160)+t+"\n";
  const changed=correctTail(old+"ghbdtn ");
  assert.equal(changed.text.slice(0,old.length),old);
  assert(changed.changes.every(r=>r.before.length<=160&&r.after.length<=160));
 }
});
