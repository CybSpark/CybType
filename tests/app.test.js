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
