const test=require("node:test");
const assert=require("node:assert/strict");
const engine=require("../web/engine.js");
const app=require("../web/app.js");
test("settings only store declared bounded user preferences",()=>{
 const value=app.sanitizeSettings({mode:"bogus",text:"private",journal:"private",exceptions:["Привет","привет","secret@example.com"],words:["Азов"],shortcuts:{здр:"Здравствуйте",badkey:"x\ny"},rules:{typo:false}});
 assert.equal(value.mode,"smart");assert.equal(value.rules.typo,false);
 assert.deepEqual(value.exceptions,["привет"]);assert.deepEqual(value.words,["азов"]);
 assert.equal(value.shortcuts.здр,"Здравствуйте");assert.equal(value.shortcuts.badkey,undefined);
 assert.ok(!JSON.stringify(value).includes("private"))
});
test("local correction preserves suffix and caret",()=>{
 const settings=app.sanitizeSettings({});
 const result=app.applyAtCaret("ghbdtn  конец",7,engine,settings);
 assert.equal(result.text,"Привет  конец");assert.equal(result.caret,7);
 assert.equal(app.applyAtCaret("ghbdtn ",7,engine,{...settings,mode:"off"}).text,"ghbdtn ");
});
test("undo reverses only exact correction and preserves appended text",()=>{
 const t=app.makeTransaction("ghbdtn ","Привет ",7);
 assert.deepEqual(app.reverseTransaction("Привет мир",10,t),{text:"ghbdtn мир",caret:10});
 assert.equal(app.reverseTransaction("Пока мир",8,t),null)
});
test("journal is opt-in and does not retain words or secrets",()=>{
 assert.equal(app.sanitizeSettings({}).logEnabled,false);
 assert.equal(app.sanitizeSettings({logEnabled:true}).logEnabled,true);
 for (const change of [{before:"x@y.com",after:"z@y.com",rule:"typo"},{before:"abc",after:"SECRET",rule:"abbreviations"},{before:"SyntheticSecret",after:"SyntheticOther",rule:"manual"},{before:"ghbdtn",after:"Привет",rule:"layout"}]){
  const pair=app.journalPair(change);assert.deepEqual(pair,{masked:true});assert.ok(!JSON.stringify(pair).includes(change.before));
 }
});
test("legacy dictionary entries persist, but are inactive and validation matches engine",()=>{
 const mixed='spс',long='я'.repeat(41),legacy='a'.repeat(80);
 const value=app.sanitizeSettings({words:[mixed,long,'проверка'],exceptions:[mixed,long,'Привет'],shortcuts:{спс:legacy,ok:'a'.repeat(79),mixed:'a\0b'}});
 assert.deepEqual(value.words,[mixed,long,'проверка']);
 assert.deepEqual(value.exceptions,[mixed,long,'привет']);
 assert.equal(value.shortcuts.спс,legacy);
 assert.equal(value.shortcuts.mixed,'a\0b');
 const restored=app.sanitizeSettings(JSON.parse(JSON.stringify(value)));
 assert.deepEqual(restored,value);
 const active=app.activePersonal(value);
 assert.deepEqual(active.words,['проверка']);assert.deepEqual(active.exceptions,['привет']);
 assert.deepEqual(Object.keys(active.shortcuts),['ok']);
 assert.equal(app.validWord('я'.repeat(40)),true);assert.equal(app.validWord(long),false);
 assert.equal(app.validWord(mixed),false);
 assert.equal(app.validShortcut('а'.repeat(32),'a'.repeat(79)),true);
 assert.equal(app.validShortcut('а'.repeat(33),'ok'),false);
 assert.equal(app.validShortcut('спс','a'.repeat(80)),false);
 assert.equal(app.applyAtCaret('спс ',4,engine,active).text,'спс ');
 assert.equal(app.applyAtCaret('ok ',3,engine,active).text,'a'.repeat(79)+' ');
});
test("caret correction avoids an incomplete token after the caret",()=>{
 const settings=app.sanitizeSettings({});
 assert.equal(app.applyAtCaret('ghbdtn world',7,engine,settings).text,'ghbdtn world');
 assert.equal(app.applyAtCaret('ghbdtn  world',7,engine,settings).text,'Привет  world');
});
test("browser dictionary interop adds compatible data, preserves independent mode/rules/legacy preferences",()=>{
 const settings=app.sanitizeSettings({mode:"lite",exceptions:["ghbdtn"],words:["свой"],shortcuts:{дбр:"Добрый день"},rules:{typo:false},logEnabled:true});
 const text=app.exportBrowserDictionary(settings);
 const prefs=globalThis.CybTypePreferences.parseBackup(text);
 assert.equal(prefs.mode,"lite");
 assert.deepEqual(prefs.shortcuts,[["дбр","Добрый день"]]);
 const incoming={mode:"off",exceptions:["hello","ghbdtn"],words:["пример"],shortcuts:[["дбр","Добрый день"],["спс","Спасибо большое"]]};
 const res=app.mergeBrowserDictionary(settings,incoming);
 assert.equal(res.added,3);
 assert.equal(res.settings.mode,"lite");
 assert.equal(res.settings.rules.typo,false);
 assert.equal(res.settings.logEnabled,true);
 assert.deepEqual(res.settings.words,["свой","пример"]);
 assert.deepEqual(res.settings.exceptions,["ghbdtn","hello"]);
 assert.equal(res.settings.shortcuts.спс,"Спасибо большое");
 assert.equal(settings.shortcuts.спс,undefined);
 assert.ok(!text.includes("logEnabled"));
 assert.ok(!text.includes("rules"));
});
test("dictionary transfer refuses conflicting or lossy export and oversized merge",()=>{
 const settings=app.sanitizeSettings({shortcuts:{дбр:"Добрый день"}});
 const incoming={mode:"smart",exceptions:[],words:[],shortcuts:[["дбр","Другое"]]};
 assert.deepEqual(app.mergeBrowserDictionary(settings,incoming),{error:"conflict"});
 assert.equal(settings.shortcuts.дбр,"Добрый день");
 assert.equal(app.exportBrowserDictionary(app.sanitizeSettings({shortcuts:{слово:"Один два три"}})),null);
 assert.equal(app.exportBrowserDictionary(app.sanitizeSettings({words:["aб"]})),null);
 const full=app.sanitizeSettings({words:Array.from({length:500},(_,i)=>i.toString(2).replaceAll("0","а").replaceAll("1","б"))});
 assert.deepEqual(app.mergeBrowserDictionary(full,{mode:"smart",words:["новое"],exceptions:[],shortcuts:[]}),{error:"limit"});
 assert.equal(full.words.length,500);
});
test("native TXT transfer matches Rust fixture, preserves punctuation and rejects conflicts or lossy export",()=>{
 const fs=require('node:fs'),path=require('node:path');
 const fixture=fs.readFileSync(path.join(__dirname,'native-transfer.txt'),'utf8');
 const state=app.sanitizeSettings({words:["cybtype"],exceptions:["ghbdtn"],shortcuts:{дбр:"Добрый день",link:"Пара слов, текст"},mode:"lite"});
 assert.equal(app.exportNativeDictionary(state),fixture);
 const parsed=app.parseNativeDictionary(fixture);
 assert.deepEqual(parsed,{words:["cybtype"],exceptions:["ghbdtn"],shortcuts:[["дбр","Добрый день"],["link","Пара слов, текст"]]});
 assert.deepEqual(app.parseNativeDictionary("\ufeff"+fixture.replaceAll("\n","\r\n")),parsed);
 assert.equal(app.parseNativeDictionary("shortcut | link | a\nshortcut | LINK | b"),null);
 assert.equal(app.parseNativeDictionary("word | aб"),null);
 assert.equal(app.parseNativeDictionary("bad | a"),null);
 assert.equal(app.parseNativeDictionary("x".repeat(65537)),null);
 assert.equal(app.exportNativeDictionary(app.sanitizeSettings({shortcuts:{дбр:"а|б"}})),null);
 assert.equal(app.exportNativeDictionary(app.sanitizeSettings({shortcuts:{дбр:"  добрый день  "}})),null);
 const merged=app.mergeNativeDictionary(app.sanitizeSettings({mode:"off",rules:{typo:false}}),fixture);
 assert.equal(merged.added,4);assert.equal(merged.settings.mode,"off");assert.equal(merged.settings.rules.typo,false);
 assert.equal(merged.settings.shortcuts.link,"Пара слов, текст");
 assert.deepEqual(app.mergeNativeDictionary(app.sanitizeSettings({shortcuts:{дбр:"Другое"}}),fixture),{error:"conflict"});
});

test("own editor corrects long ordinary lines without changing the general bounded API",()=>{
 const settings=app.sanitizeSettings({});
 const intro="обычный текст ".repeat(45);
 const cases=[
  ["ghbdtn ","привет "],["recieve ","receive "],["здра вствуйте ","здравствуйте "],
  ["я знаю где ","я знаю, где "],["это конец. hello ","это конец. Hello "],
 ];
 for(const [raw,want] of cases){
  const prefix=intro+raw;
  const input=prefix+" остаток";
  const result=app.applyAtCaret(input,prefix.length,engine,settings);
  assert.equal(result.text,intro+want+" остаток");
  assert.equal(result.caret,intro.length+want.length);
  assert.equal(engine.correctTail(prefix,settings).text,prefix);
  const tx=app.makeTransaction(input,result.text,result.caret);
  assert.equal(app.reverseTransaction(result.text,result.caret,tx).text,input);
 }
 const separated="git "+intro+"\n"+intro+"ghbdtn ";
 assert.equal(app.applyAtCaret(separated,separated.length,engine,settings).text,separated.slice(0,-7)+"привет ");
});
test("long local line reads complete technical context but only rewrites bounded complete tokens",()=>{
 const settings=app.sanitizeSettings({});
 const intro="plain words ".repeat(45);
 for(const prefix of ["git "+intro,"$ ssh "+intro,"const value = "+intro,"SELECT "+intro+" FROM x ","text { "+intro]){
  const raw=prefix+"ghbdtn ";
  assert.equal(app.applyAtCaret(raw,raw.length,engine,settings).text,raw);
 }
 const codeSuffix=intro+"ghbdtn  { }";
 assert.equal(app.applyAtCaret(codeSuffix,intro.length+7,engine,settings).text,codeSuffix);
 for(const raw of ["https://example.invalid/"+ "x".repeat(300)+"ghbdtn ","a".repeat(300)+"ghbdtn ",intro+"test@example.invalid ",intro+"abc123 ",intro+"GHBDTN ",intro+"ghbdtn world"]){
  const caret=raw.endsWith(" world")?raw.length-5:raw.length;
  assert.equal(app.applyAtCaret(raw,caret,engine,settings).text,raw);
 }
 const raw=intro+"ghbdtn ";
 assert.equal(app.applyAtCaret(raw,raw.length,engine,{...settings,mode:"off"}).text,raw);
 assert.equal(app.applyAtCaret(raw,raw.length,engine,{...settings,exceptions:["ghbdtn"]}).text,raw);
 const big="a".repeat(50001)+" ghbdtn ";
 assert.equal(app.applyAtCaret(big,big.length,engine,settings).text,big);
 assert.equal(engine.correctEditorTail(raw,1.5,settings).text,raw);
});
test("long local tail stays within its verified window on mixed synthetic text",()=>{
 let s=0x5badc0de;
 const next=()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s;};
 const terms=["hello","ghbdtn","здра вствуйте","я знаю где","world.","🙂","foo@example.invalid","превет","abc123","git","recieve","ПРивет"];
 let cases=0;
 for(let i=0;i<500;i++){
  let body="hello ";
  for(let j=0;j<90;j++)body+=terms[next()%terms.length]+" ";
  const tail=terms[next()%terms.length]+" ",suffix=" остаток\nother ghbdtn";
  const prefix=body+tail,raw=prefix+suffix,caret=prefix.length;
  for(const mode of ["smart","lite","off"]){
   const out=engine.correctEditorTail(raw,caret,{mode});
   assert.equal(out.text.slice(out.caret),suffix);
   assert.equal(out.text.slice(0,caret-240),raw.slice(0,caret-240));
   if(mode==="off")assert.equal(out.text,raw);
   const protectedRaw="git "+raw,protectedCaret=caret+4;
   assert.equal(engine.correctEditorTail(protectedRaw,protectedCaret,{mode}).text,protectedRaw);
   cases++;
  }
 }
 assert.equal(cases,1500);
});
test("local completion checks the exact whole token, current line and fresh caret",()=>{
 const settings=app.sanitizeSettings({});
 const shown=app.completionOptions("здр",3,engine,settings);
 assert.ok(shown.words.includes("здравствуйте"));
 const out=app.applyCompletion("здр",3,shown,"здравствуйте",engine,settings);
 assert.equal(out.text,"здравствуйте ");assert.equal(out.caret,out.text.length);
 for(const [text,caret] of [["здравствуйте",3],["здр@example.invalid",3],["здр/путь",3],["https://example.invalid/здр",26],["git здр",7],["const x = здр",13],["здр { }",3],["xздр",4]]){
  assert.equal(app.completionOptions(text,caret,engine,settings),null);
 }
 const separated="здр  конец",ready=app.completionOptions(separated,3,engine,settings);
 const middle=app.applyCompletion(separated,3,ready,"здравствуйте",engine,settings);
 assert.equal(middle.text,"здравствуйте  конец");
 assert.equal(middle.caret,"здравствуйте ".length);
 assert.equal(app.applyCompletion("здрabc",3,shown,"здравствуйте",engine,settings),null);
 assert.equal(app.applyCompletion("здр здр",7,shown,"здравствуйте",engine,settings),null);
 assert.equal(app.applyCompletion("здр",3,shown,"здравствуйте",engine,{...settings,mode:"off"}),null);
 assert.equal(app.applyCompletion("здр",3,shown,"здравствуйте",engine,{...settings,completion:false}),null);
 assert.equal(app.applyCompletion("здр",3,shown,"здравствуйте",engine,{...settings,exceptions:["здравствуйте"]}),null);
 const long="ordinary ".repeat(6000)+"здр";
 assert.equal(app.completionOptions(long,long.length,engine,settings),null);
});
test("Smart editor shows bounded independent lexical suggestions only by explicit selection",()=>{
 const settings=app.sanitizeSettings({});
 const smart=app.completionOptions("систем",6,engine,settings);
 const lite=app.completionOptions("систем",6,engine,{...settings,mode:"lite"});
 assert.deepEqual(lite.words,["система","системная","системный"]);
 assert.deepEqual(smart.words.slice(0,3),lite.words);
 assert.ok(smart.words.includes("систему"));
 assert.ok(smart.words.length<=6);
 assert.equal(app.applyCompletion("систем",6,smart,"систему",engine,settings).text,"систему ");
 assert.equal(engine.correctText("систем ",settings).text,"систем ");
 assert.ok(!app.completionOptions("систем",6,engine,{...settings,exceptions:["систему"]}).words.includes("систему"));
 assert.equal(app.completionOptions("систем",6,engine,{...settings,shortcuts:{"систем":"системная запись"}}),null);
 assert.deepEqual(engine.suggest("систем",settings),lite.words);
 assert.equal(app.completionOptions("git систем",10,engine,settings),null);
});
test("manual layout range refuses implicit fragments but respects explicit selection",()=>{
 assert.deepEqual(app.manualRange("hello ghbdtn  world",14,14),{start:6,end:12});
 assert.deepEqual(app.manualRange("ghbdtn",6,6),{start:0,end:6});
 for(const [text,caret] of [["ghbdtn",3],["ghbdtn@example.invalid",6],["test@example.invalid",20],["x/ghbdtn",8],["abc123",6],["ghbвtn",6],["ghbdtn.",7]])assert.equal(app.manualRange(text,caret,caret),null);
 assert.deepEqual(app.manualRange("ghbdtn",0,3),{start:0,end:3});
 assert.equal(app.manualRange("ghbdtn",-1,3),null);
});
test("every supported lexical completion is either curated or independently licensed, with exact prefix",()=>{
 const fs=require("node:fs"),path=require("node:path");
 const targets=new Set(fs.readFileSync(path.join(__dirname,"../data/frequency-layout.tsv"),"utf8").trim().split("\n").map(row=>row.split("\t")[1]));
 const prefixes=new Set();
 for(const target of targets)for(let len=3;len<Math.min(7,target.length);len++)prefixes.add(target.slice(0,len));
 let extra=0;
 for(const prefix of prefixes){
  const generic=engine.suggest(prefix,{mode:"smart"}).slice(0,6);
  const local=engine.editorSuggestions(prefix,prefix.length,{mode:"smart"});
  if(!local)continue;
  assert.ok(local.words.length<=6);
  assert.deepEqual(local.words.slice(0,generic.length),generic);
  assert.equal(new Set(local.words).size,local.words.length);
  for(const word of local.words){
   assert.ok(word!==prefix&&word.startsWith(prefix));
   if(!generic.includes(word)){assert.ok(targets.has(word));extra++;}
  }
 }
 assert.ok(prefixes.size>2000&&extra>1000);
});
test("local metrics and bounded preceding token exactly match historic Unicode semantics",()=>{
 function previous(text,caret,trim=false){
  const prefix=text.slice(0,caret),end=trim?prefix.trimEnd():prefix,m=end.match(/\S+$/u);
  return !m||m[0].length>40?null:{start:m.index,end:end.length};
 }
 function metrics(text,caret){
  const value=text.trim(),last=text.slice(0,caret).match(/[A-Za-zА-Яа-яЁё]+(?=[^A-Za-zА-Яа-яЁё]*$)/u)?.[0]||"";
  return {words:value?value.split(/\s+/u).length:0,characters:Array.from(text).length,
    layout:/^[А-Яа-яЁё]+$/u.test(last)?"ru":/^[A-Za-z]+$/.test(last)?"en":""};
 }
 for(let code=0;code<=0xFFFF;code++){
  const text="a"+String.fromCharCode(code)+"яA";
  assert.deepEqual(engine.editorMetrics(text,text.length),metrics(text,text.length));
  assert.deepEqual(engine.editorTokenRange(text,text.length),previous(text,text.length));
  assert.deepEqual(engine.editorTokenRange(text,2,true),previous(text,2,true));
 }
 let seed=0x9d1e65a3;
 const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed};
 const units=["a","Z","Я","ё","🙂","\uD800","\uDC00","\u0000","\t","\n","\r"," ","\u0085","\u2000","\uFEFF","@","/",".","3","中","é"];
 for(let i=0;i<8000;i++){
  let text="";
  for(let n=rand()%90;n>0;n--)text+=units[rand()%units.length];
  const caret=rand()%(text.length+1);
  assert.deepEqual(engine.editorMetrics(text,caret),metrics(text,caret));
  for(const trim of [false,true])assert.deepEqual(engine.editorTokenRange(text,caret,trim),previous(text,caret,trim));
 }
 assert.deepEqual(engine.editorTokenRange("a".repeat(40),40),{start:0,end:40});
 assert.equal(engine.editorTokenRange("a".repeat(41),41),null);
 assert.deepEqual(engine.editorTokenRange("a".repeat(20000)+" hello",20006),{start:20001,end:20006});
 assert.deepEqual(app.manualRange("a".repeat(20000)+" ghbdtn  ",20009,20009),{start:20001,end:20007});
 assert.equal(engine.editorTokenRange("a".repeat(50000),50000),null);
 assert.deepEqual(engine.editorMetrics("a".repeat(49994)+" hello",50000),{words:2,characters:50000,layout:"en"});
});
