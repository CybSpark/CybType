/* Same-runner synthetic local editor helper performance.
 * Compare exact historic statistics, suggestions, and implicit manual
 * selection against the new linear/bounded implementation. No real text.
 */
'use strict';
const assert=require('node:assert/strict');
const path=require('node:path');
const {performance:p}=require('node:perf_hooks');
if(!process.argv[2])throw Error('Usage: node tools/benchmark_editor_interaction.js <exact-previous-checkout>');
const root=path.resolve(process.argv[2]);
const previous=require(path.join(root,'web/engine.js'));
const previousApp=require(path.join(root,'web/app.js'));
const candidate=require('../web/engine.js');
const candidateApp=require('../web/app.js');
const settings=candidateApp.sanitizeSettings({mode:'smart'});
function oldMetrics(text,caret){
 const value=text.trim(),last=text.slice(0,caret).match(/[A-Za-zА-Яа-яЁё]+(?=[^A-Za-zА-Яа-яЁё]*$)/u)?.[0]||"";
 return {words:value?value.split(/\s+/u).length:0,characters:Array.from(text).length,
   layout:/^[А-Яа-яЁё]+$/u.test(last)?'ru':/^[A-Za-z]+$/.test(last)?'en':''};
}
const oldMethods=[
 (text,caret)=>oldMetrics(text,caret),
 (text,caret)=>previousApp.completionOptions(text,caret,previous,settings),
 (text,caret)=>previousApp.manualRange(text,caret,caret)
];
const newMethods=[
 (text,caret)=>candidate.editorMetrics(text,caret),
 (text,caret)=>candidateApp.completionOptions(text,caret,candidate,settings),
 (text,caret)=>candidateApp.manualRange(text,caret,caret)
];
const names=['stats','completion','manual-range'];
const workloads=[
 ['ordinary-49k','hello world '.repeat(4080)+'систем',7],
 ['long-token-20k','a'.repeat(20000)+' систем',5],
 ['unicode-49k','🙂 α\tВася  hello\n'.repeat(2800)+'систем',7]
];
const median=a=>a.sort((x,y)=>x-y)[Math.floor(a.length/2)];
for(const [workload,text,rounds] of workloads){
 assert.ok(text.length<=50000);
 const caret=text.length;
 for(let i=0;i<names.length;i++){
  const expected=oldMethods[i](text,caret);
  assert.deepEqual(newMethods[i](text,caret),expected);
  const timers=[[],[]],methods=[oldMethods[i],newMethods[i]];
  for(let n=0;n<rounds;n++)for(const order of n%2?[1,0]:[0,1]){
    const t=p.now(),result=methods[order](text,caret),elapsed=p.now()-t;
    assert.deepEqual(result,expected);
    timers[order].push(elapsed);
  }
  const [before,after]=timers.map(median);
  console.log(JSON.stringify({workload,helper:names[i],utf16_units:text.length,previous_ms:+before.toFixed(5),candidate_ms:+after.toFixed(5),ratio:+(before/after).toFixed(2)}));
 }
}
let seed=0x250b93e1,cases=0;const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed;};
const units=['hello','систем','ghbdtn','🙂','\uD800','\uDC00','\t','\n','\r',' ','\u0085','\u2002','\uFEFF','@','/','3','中','é'];
for(let i=0;i<4000;i++){
 let text='';for(let j=rand()%40;j>0;j--)text+=units[rand()%units.length];
 const caret=rand()%(text.length+1);
 for(let k=0;k<names.length;k++){assert.deepEqual(newMethods[k](text,caret),oldMethods[k](text,caret));cases++;}
}
console.log('Exact editor helper parity:',cases,'mixed Unicode/caret outputs plus all timed workloads.');
