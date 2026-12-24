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
    time = 1000;
    input.value = "фх"; input.fire("input");
    assert.equal(calls, 1);
    assert.equal(input.value, "фы");
    assert.equal(instance.getMetrics().attempts, 2);
    assert.equal(instance.getMetrics().errors, 1);
    assert.equal(instance.getMetrics().corrections, 1);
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
