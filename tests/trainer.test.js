"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const trainer = require("../web/trainer.js");

test("contains progressive original RU and EN lessons", () => {
  for (const language of ["ru", "en"]) {
    assert.equal(trainer.lessons[language].length, 6);
    assert.ok(trainer.lessons[language].every(lesson => lesson.text && lesson.title));
  }
});
test("character differences account for deletion, replacement and unicode", () => {
  assert.deepEqual(trainer.diffInsert("аб😀г", "абвг"), { start: 2, removed: "😀", inserted: "в" });
  assert.deepEqual(trainer.diffInsert("abc", "ac"), { start: 1, removed: "b", inserted: "" });
  assert.equal(trainer.commonPrefix("😀ok", "😀oops"), 2);
});
test("raw typing counts mistakes once, including retries, but not deletion or auto-fixes", () => {
  let stats = { attempts: 0, errors: 0 };
  stats = trainer.recordInput(stats, "", "a", "abc");
  stats = trainer.recordInput(stats, "a", "ax", "abc");
  assert.deepEqual(stats, { attempts: 2, errors: 1 });
  // Engine changed ax -> ab; its generated character is not an input attempt.
  stats = trainer.recordInput(stats, "ab", "abc", "abc");
  const result = trainer.metrics(stats, 60000, "abc", "abc");
  assert.equal(result.complete, true);
  assert.equal(result.progress, 100);
  assert.equal(result.attempts, 3);
  assert.equal(result.errors, 1);
  assert.equal(result.accuracy, 66.7);
  stats = trainer.recordInput(stats, "abc", "ab", "abc");
  assert.deepEqual(stats, { attempts: 3, errors: 1 });
});
test("speed uses raw input and completion requires exact text", () => {
  const stats = { attempts: 50, errors: 5 };
  assert.deepEqual(trainer.metrics(stats, 30000, "Hi!", "Hi!"), {
    seconds: 30, cpm: 100, wpm: 20, accuracy: 90, errors: 5,
    attempts: 50, correct: 45, prefix: 3, progress: 100, complete: true
  });
  assert.equal(trainer.metrics(stats, 1, "Hi!!", "Hi!").complete, false);
  assert.equal(trainer.metrics(stats, 0, "", "Hi!").cpm, 0);
});

class Element {
  constructor(tag, ownerDocument) {
    this.tagName = tag;
    this.ownerDocument = ownerDocument;
    this.children = [];
    this.listeners = {};
    this.style = {};
    this.attributes = {};
    this.value = "";
  }
  set textContent(value) { this._text = value; this.children = []; }
  get textContent() { return this._text || this.children.map(element => element.textContent).join(""); }
  append(...items) { this.children.push(...items); for (const item of items) item.parent = this; }
  addEventListener(name, fn) { this.listeners[name] = fn; }
  setAttribute(name, value) { this.attributes[name] = value; }
  fire(name, extra = {}) { this.listeners[name]?.({ target: this, preventDefault() {}, ...extra }); }
  focus() {}
  remove() { if (this.parent) this.parent.children = this.parent.children.filter(item => item !== this); }
  find(predicate) {
    if (predicate(this)) return this;
    for (const child of this.children) {
      const match = child.find(predicate);
      if (match) return match;
    }
  }
}

test("mounted trainer toggles local engine, records corrections, pauses time, advances/reset", () => {
  const doc = { createElement: tag => new Element(tag, doc) };
  const host = doc.createElement("main");
  let time = 0, calls = 0;
  let previous = globalThis.CybTypeEngine;
  globalThis.CybTypeEngine = {
    correctTail(text) {
      calls++;
      return text === "фх" ? { text: "фы", changes: [{}] } : { text, changes: [] };
    }
  };
  const instance = trainer.mount(host, { getSettings: () => ({ mode: "lite" }), now: () => time });
  try {
    const input = host.find(element => element.tagName === "textarea");
    const assistant = host.find(element => element.tagName === "label" && element.textContent === "С помощником").children[1];
    const pause = host.find(element => element.tagName === "button" && element.textContent === "Пауза");
    const reset = host.find(element => element.tagName === "button" && element.textContent === "Сначала");
    const next = host.find(element => element.tagName === "button" && element.textContent === "Следующий урок");
    input.value = "ф"; input.fire("input");
    assert.equal(calls, 0);
    assistant.checked = true; assistant.fire("change");
    assert.equal(instance.getMetrics().attempts, 0);
    input.value = "ф"; input.fire("input");
    time = 1000;
    input.value = "фх"; input.fire("input");
    assert.equal(calls, 1);
    assert.equal(input.value, "фы");
    assert.equal(instance.getMetrics().attempts, 2);
    assert.equal(instance.getMetrics().errors, 1);
    assert.equal(instance.getMetrics().corrections, 1);
    assert.deepEqual(instance.getWeakKeys(),[{key:"ы",errors:1}]);
    assert.ok(!JSON.stringify(instance.getWeakKeys()).includes("х"));
    pause.fire("click");
    time = 21000;
    assert.equal(instance.getMetrics().seconds, 1);
    assert.equal(input.disabled, true);
    pause.fire("click");
    time = 23000;
    input.value = trainer.lessons.ru[0].text; input.fire("input");
    assert.equal(instance.getMetrics().seconds, 3);
    assert.equal(instance.getMetrics().complete, true);
    assert.equal(next.disabled, false);
    assert.equal(instance.getMetrics().attempts, Array.from(trainer.lessons.ru[0].text).length);
    next.fire("click");
    assert.equal(instance.getMetrics().attempts, 0);
    assert.deepEqual(instance.getWeakKeys(),[]);
    assert.equal(input.disabled, false);
    input.value = "й"; input.fire("input");
    assert.equal(instance.getMetrics().attempts, 1);
    reset.fire("click");
    assert.equal(instance.getMetrics().attempts, 0);
    let rejected = false;
    input.fire("paste", { preventDefault() { rejected = true; } });
    assert.ok(rejected);
  } finally { instance.destroy(); globalThis.CybTypeEngine = previous; }
});

test("aggregates are bounded, numeric, isolated by lesson and assistant mode", () => {
  let records = trainer.sanitizeAggregates({"ru:0:raw": {sessions:1, attempts:10, errors:2, ms:6000, fixes:0, private:"NEVER_SAVE"}, "x:0:raw": {sessions:2}, "ru:9:raw": {}, "en:0:assist": {sessions: 1, attempts:-2, errors:0, ms:10, fixes:0}});
  assert.deepEqual(Object.keys(records), ["ru:0:raw"]);
  assert.deepEqual(records["ru:0:raw"], {sessions:1, attempts:10, errors:2, ms:6000, fixes:0});
  records = trainer.addResult(records, "ru:0:assist", { attempts:8, errors:1, ms:5000, fixes:2 });
  assert.equal(records["ru:0:raw"].sessions, 1);
  assert.equal(records["ru:0:assist"].fixes, 2);
  assert.deepEqual(trainer.aggregateMetrics(records["ru:0:raw"]), { sessions:1, cpm:100, accuracy:80, fixes:0 });
  assert.equal(trainer.sanitizeAggregates({"ru:0:raw":{sessions:1, attempts:4, errors:5, ms:100, fixes:0}})["ru:0:raw"], undefined);
  assert.equal(trainer.sanitizeAggregates({"ru:0:raw":{sessions:10001, attempts:4, errors:0, ms:100, fixes:0}})["ru:0:raw"], undefined);
});
test("key guide maps physical home positions, space and shift", () => {
  assert.match(trainer.keyHint("ф","ru"), /левый мизинец/i);
  assert.match(trainer.keyHint("J","en"), /правый указательный/i);
  assert.match(trainer.keyHint("J","en"), /Shift/);
  assert.match(trainer.keyHint(" ","en"), /большой палец/i);
});

test("storage is opt-in and holds only completed numeric aggregates; clear removes results", () => {
  const values = new Map(), storage = {
    getItem: key => values.get(key),
    setItem: (key, value) => values.set(key, value),
    removeItem: key => values.delete(key)
  };
  const doc = { createElement: tag => new Element(tag, doc) }, host = doc.createElement("main");
  let time=0;
  let instance = trainer.mount(host, { storage, now:() => time, getSettings:() => ({mode:"lite"}) });
  function getLabel(label) { return host.find(element => element.tagName === "label" && element.textContent === label).children[1]; }
  let input=host.find(element => element.tagName === "textarea");
  input.value="ф"; input.fire("input");
  input.value="фx"; input.fire("input");
  assert.deepEqual(instance.getWeakKeys(),[{key:"ы",errors:1}]);
  time=2000;
  input.value=trainer.lessons.ru[0].text; input.fire("input");
  assert.equal(values.size,0);
  let remember=getLabel("Хранить итоги на этом устройстве");
  remember.checked=true; remember.fire("change");
  const saved=JSON.parse([...values.values()][0]);
  assert.equal(saved["ru:0:raw"].sessions,1);
  assert.deepEqual(Object.keys(saved["ru:0:raw"]),["sessions","attempts","errors","ms","fixes"]);
  assert.ok(!JSON.stringify(saved).includes("фыва"));
  assert.ok(!JSON.stringify(saved).includes("ы"));
  assert.ok(!JSON.stringify(saved).includes("key"));
  instance.destroy();
  instance=trainer.mount(host,{storage,now:()=>time});
  remember=getLabel("Хранить итоги на этом устройстве");
  assert.equal(remember.checked,true);
  remember.checked=false; remember.fire("change");
  assert.equal(values.size,0);
  host.find(element => element.tagName==="button" && element.textContent==="Очистить результаты").fire("click");
  remember.checked=true; remember.fire("change");
  assert.deepEqual(JSON.parse([...values.values()][0]),{});
  instance.destroy();
});

test("global helper pause vetoes assisted correction and avoids mixed statistics", () => {
  const values = new Map(), storage = {
    getItem: key => values.get(key),
    setItem: (key, value) => values.set(key, value),
    removeItem: key => values.delete(key)
  };
  const doc = { createElement: tag => new Element(tag, doc) }, host = doc.createElement("main");
  let time=0, mode="off", calls=0;
  let previous=globalThis.CybTypeEngine;
  globalThis.CybTypeEngine={correctTail(text){calls++;return {text:"фы",changes:[{}]};}};
  const instance=trainer.mount(host,{storage,now:()=>time,getSettings:()=>({mode})});
  try {
    const input=host.find(el=>el.tagName==="textarea");
    const assistant=host.find(el=>el.tagName==="label"&&el.textContent==="С помощником").children[1];
    const remember=host.find(el=>el.tagName==="label"&&el.textContent==="Хранить итоги на этом устройстве").children[1];
    assistant.checked=true; assistant.fire("change");
    remember.checked=true; remember.fire("change");
    input.value="фх"; input.fire("input");
    assert.equal(input.value,"фх");
    assert.equal(calls,0);
    mode="smart"; time=1000;
    input.value="фхы"; input.fire("input");
    assert.equal(calls,1);
    assert.equal(instance.getMetrics().mixedMode,true);
    time=2000;
    input.value=trainer.lessons.ru[0].text; input.fire("input");
    assert.deepEqual(JSON.parse([...values.values()][0]),{});
    instance.reset();
    mode="off";
    input.value="ф"; input.fire("input");
    time=4000;
    input.value=trainer.lessons.ru[0].text; input.fire("input");
    assert.equal(JSON.parse([...values.values()][0])["ru:0:raw"].sessions,1);
  } finally { instance.destroy(); globalThis.CybTypeEngine=previous; }
});

test("adaptive drill uses only predefined target-key counts and is never aggregated",()=>{
 const values=new Map(),storage={getItem:k=>values.get(k),setItem:(k,v)=>values.set(k,v),removeItem:k=>values.delete(k)};
 const doc={createElement:tag=>new Element(tag,doc)},host=doc.createElement("main");
 let time=0;
 const instance=trainer.mount(host,{storage,now:()=>time,getSettings:()=>({mode:"off"})});
 try{
   const input=host.find(el=>el.tagName==="textarea");
   const remember=host.find(el=>el.tagName==="label"&&el.textContent==="Хранить итоги на этом устройстве").children[1];
   const drill=host.find(el=>el.tagName==="button"&&el.textContent==="Тренировать сложные клавиши");
   assert.equal(drill.disabled,true);remember.checked=true;remember.fire("change");
   input.value="фx";input.fire("input");
   assert.deepEqual(instance.getWeakKeys(),[{key:"ы",errors:1}]);
   time=2000;input.value=trainer.lessons.ru[0].text;input.fire("input");
   assert.equal(instance.getMetrics().complete,true);assert.equal(drill.disabled,false);
   const saved=[...values.values()][0];
   assert.equal(JSON.parse(saved)["ru:0:raw"].sessions,1);
   drill.fire("click");assert.equal(instance.isPractice(),true);
   assert.deepEqual(instance.getWeakKeys(),[]);
   const target=host.find(el=>el.className==="ct-trainer-prompt").textContent;
   assert.equal(target,trainer.practiceText([{key:"ы",errors:1}],"ru"));
   assert.ok(target.includes("ы")&&!target.includes("x"));
   input.value=target[0];input.fire("input");time=4000;
   input.value=target;input.fire("input");
   assert.equal(instance.getMetrics().complete,true);
   assert.equal([...values.values()][0],saved);
   const back=host.find(el=>el.tagName==="button"&&el.textContent==="Вернуться к уроку");
   back.fire("click");assert.equal(instance.isPractice(),false);
   assert.equal(host.find(el=>el.className==="ct-trainer-prompt").textContent,trainer.lessons.ru[0].text);
 }finally{instance.destroy();}
});
