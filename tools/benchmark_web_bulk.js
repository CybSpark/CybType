/* Whole-text performance and exact parity, on synthetic data only.
 * Compare to a checkout of the exact prior engine. Timing is not app latency.
 */
'use strict';
const assert=require('node:assert/strict');
const path=require('node:path');
const {performance}=require('node:perf_hooks');
if(!process.argv[2])throw Error('Usage: node tools/benchmark_web_bulk.js <previous-checkout>');
const before=require(path.resolve(process.argv[2],'web/engine.js'));
const after=require('../web/engine.js');
const examples=['ghbdtn ghbdtn. я знаю что делать. здра вствуйте','git ghbdtn\nтекст ghbdtn\nhttps://example.invalid/ghbdtn','🙂 ПРивет 👋 test@example.invalid я спросила где','abc123 keybaord /путь/ghbdtn\nдействи тельно','const value = ghbdtn;\nhello ghbdtn ', 'в в магазин. он приехала '];
let n=0,s=0x65cb93c;
const next=()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s;};
const compare=(method,args)=>{
  assert.deepEqual(after[method](...args),before[method](...args),'Exact '+method+' mismatch for synthetic input');
  n++;
};
for(const text of examples)for(let i=0;i<1000;i++){
  let x=next()%(text.length+1),y=next()%(text.length+1);
  if(x>y)[x,y]=[y,x];
  for(const mode of ['smart','lite','off'])compare('correctSelection',[text,x,y,{mode}]);
}
const words=['ghbdtn','руддщ','превет','в','на','вствуйте','здра','знаю','что','я','говорил','спосибо','git','hello','abc.','ghbdtn@example.invalid','ПРивет','здра','🙂','теxt','действи','тельно','откр','ыть','recieve'];
const sep=[' ',' ',' ','. ','! ','\n','\n\n','  '];
for(let i=0;i<2000;i++){
  let text='';
  for(let j=0;j<20;j++)text+=words[next()%words.length]+sep[next()%sep.length];
  for(const mode of ['smart','lite','off'])compare('correctText',[text,{mode,exceptions:i%3===0?['привет']:[],shortcuts:{здр:'Здравствуйте'}}]);
}
assert.equal(n,24000);
console.log('Exact whole-text and selection parity:',n,'full results including ordered edits.');
const workloads={
  layout:'ghbdtn '.repeat(7000),
  joins:'здра вствуйте '.repeat(3500),
  comma:'я знаю где он живёт '.repeat(2500),
  mixed:'ghbdtn, я знаю где он. git abc\nhttps://example.invalid/ghbdtn\nздра вствуйте 🙂 '.repeat(620),
};
const med=a=>a.sort((x,y)=>x-y)[Math.floor(a.length/2)];
for(const [name,text] of Object.entries(workloads)){
  assert.ok(text.length<=50000&&text.length>=40000);
  const c={mode:'smart'},run=e=>e.correctText(text,c);
  const old=run(before),fresh=run(after);
  assert.deepEqual(fresh,old);
  const times=[[],[]],engines=[before,after];
  for(let i=0;i<7;i++)for(const j of (i%2?[1,0]:[0,1])){
    const t=performance.now(),result=run(engines[j]),elapsed=performance.now()-t;
    assert.deepEqual(result,old);
    times[j].push(elapsed);
  }
  const [a,b]=times.map(med);
  console.log(JSON.stringify({workload:name,characters:text.length,edits:old.changes.length,previous_ms:+a.toFixed(2),candidate_ms:+b.toFixed(2),ratio:+(a/b).toFixed(2)}));
}
