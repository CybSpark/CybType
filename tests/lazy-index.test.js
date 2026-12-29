const test=require('node:test');
const assert=require('node:assert/strict');
const vm=require('node:vm');
const fs=require('node:fs');
const path=require('node:path');
test('cold Lite and Off do not allocate large licensed-data lookup indexes',()=>{
 let largeMaps=0,largeSets=0;
 class MeasuredMap extends Map{constructor(data){super(data);if(this.size>=1500)largeMaps++}}
 class MeasuredSet extends Set{constructor(data){super(data);if(this.size>=1500)largeSets++}}
 const ctx=vm.createContext({Map:MeasuredMap,Set:MeasuredSet});
 for(const name of ['frequency-data.js','engine.js'])
   vm.runInContext(fs.readFileSync(path.join(__dirname,'../web',name),'utf8'),ctx);
 const E=ctx.CybTypeEngine;
 assert.equal(largeMaps,0);assert.equal(largeSets,0);
 for(const mode of ['lite','off']){
   for(const input of ['ghbdtn ','docment ','unde rstand ','pepole ','привет ','unknown ']){
     E.correctTail(input,{mode});E.proseWord(input.trim(),{mode});
   }
 }
 assert.equal(largeMaps,0);assert.equal(largeSets,0);
 assert.equal(E.correctTail('docment ').text,'Document ');
 assert.equal(E.correctTail('unde rstand ').text,'Understand ');
 assert.equal(E.correctTail('yjhvfkmyj ').text,'Нормально ');
 assert.equal(largeMaps,3);assert.equal(largeSets,1);
 for(let i=0;i<20;i++){E.correctTail('docment ');E.correctTail('unde rstand ');E.correctTail('yjhvfkmyj ');}
 assert.equal(largeMaps,3);assert.equal(largeSets,1);
});
