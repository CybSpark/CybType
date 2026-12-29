const test=require('node:test');
const assert=require('node:assert/strict');
require('../browser-extension/settings.js');
const {normalize,parseLines,parseShortcuts}=globalThis.CybTypePreferences;
test('browser local preferences default and normalize explicit bounded entries',()=>{
 assert.deepEqual(normalize(undefined),{mode:'smart',exceptions:[],words:[],shortcuts:[]});
 assert.deepEqual(normalize({mode:'lite',exceptions:['GHBDTN','ghbdtn'],words:['Киберзащита']}),{mode:'lite',exceptions:['ghbdtn'],words:['киберзащита'],shortcuts:[]});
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

test('browser abbreviations are explicit bounded plain phrases, no code or ambiguous duplicates',()=>{
 assert.deepEqual(parseShortcuts('СПС | Спасибо большое\nспс | Спасибо большое'),[['спс','Спасибо большое']]);
 assert.equal(parseShortcuts('спс | первый второй третий'),null);
 assert.equal(parseShortcuts('спс | <secret>'),null);
 assert.equal(parseShortcuts('спс | Спасибо\nСПС | другое'),null);
 assert.equal(parseShortcuts('constructor | data'),null);
 assert.equal(parseShortcuts('x | '+ 'x'.repeat(80)),null);
});
test('versioned backup includes only explicit normalized preferences and round trips',()=>{
 const {encodeBackup,parseBackup,BACKUP_MAX_BYTES}=globalThis.CybTypePreferences;
 const p={mode:'lite',exceptions:['GHBDTN'],words:['СЛОВО'],shortcuts:[['СПС','Спасибо большое']]};
 const text=encodeBackup({...p,history:'not exported'});
 const decoded=JSON.parse(text);
 assert.deepEqual(Object.keys(decoded),['format','version','preferences']);
 assert.deepEqual(Object.keys(decoded.preferences),['mode','exceptions','words','shortcuts']);
 assert.deepEqual(parseBackup(text),normalize(p));
 assert.equal(encodeBackup(null),null);
 assert.equal(encodeBackup(undefined),null);
 assert.equal(parseBackup('x'.repeat(BACKUP_MAX_BYTES+1)),null);
 const max={mode:'off',exceptions:Array(512).fill('а'.repeat(40)).map((w,i)=>w.slice(0,30)+i.toString(2).replaceAll('0','а').replaceAll('1','б')),
   words:Array(512).fill('в'.repeat(40)).map((w,i)=>w.slice(0,30)+i.toString(2).replaceAll('0','а').replaceAll('1','б')),
   shortcuts:Array(128).fill('г').map((w,i)=>[w+i.toString(2).replaceAll('0','а').replaceAll('1','б'),'а'.repeat(39)+' '+'б'.repeat(39)])};
 assert.deepEqual(parseBackup(encodeBackup(max)),normalize(max));
});
test('backup import rejects unknown versions, attributes and invalid rules without coercion',()=>{
 const {encodeBackup,parseBackup}=globalThis.CybTypePreferences;
 const good=JSON.parse(encodeBackup({mode:'off',exceptions:[],words:[],shortcuts:[]}));
 for(const bad of [{...good,version:2},{...good,format:'other'},{...good,history:[]},
    {...good,preferences:{...good.preferences,history:[]}},
    {...good,preferences:{...good.preferences,mode:'unknown'}},
    {...good,preferences:{...good.preferences,shortcuts:[['x','<script>']]}},
    {...good,preferences:{...good.preferences,words:Array(513).fill('a')}},
    {...good,preferences:{mode:'smart',words:[],exceptions:[]}},
    null,[],{},JSON.parse('{"__proto__":{},"version":1,"format":"CybType-browser-preferences","preferences":{}}')]){
   assert.equal(parseBackup(JSON.stringify(bad)),null);
 }
 assert.equal(parseBackup('{oops'),null);
});
