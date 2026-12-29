const test=require('node:test');
const assert=require('node:assert/strict');
require('../browser-extension/settings.js');
const {normalize,parseLines}=globalThis.CybTypePreferences;
test('browser local preferences default and normalize explicit bounded entries',()=>{
 assert.deepEqual(normalize(undefined),{mode:'smart',exceptions:[],words:[]});
 assert.deepEqual(normalize({mode:'lite',exceptions:['GHBDTN','ghbdtn'],words:['Киберзащита']}),{mode:'lite',exceptions:['ghbdtn'],words:['киберзащита']});
 assert.deepEqual(parseLines(' first\r\nСЛОВО\nfirst\n'),['first','слово']);
});
test('browser local preferences reject malformed or ambiguous state, not recover with smart mode',()=>{
 for(const bad of [null,{},[],{mode:'smart',exceptions:'ghbdtn',words:[]},{mode:'other',exceptions:[],words:[]},
   {mode:'smart',exceptions:['aб'],words:[]},{mode:'lite',exceptions:['x'.repeat(41)],words:[]},
   {mode:'off',exceptions:Array(513).fill('a'),words:[]}]){
   assert.equal(normalize(bad),null);
 }
 assert.equal(parseLines('слово!'),null);
 assert.equal(parseLines('a b'),null);
 assert.equal(parseLines('a'.repeat(22001)),null);
});
