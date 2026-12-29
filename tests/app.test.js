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
