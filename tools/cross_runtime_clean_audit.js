/* Compare exact prior/candidate outputs on the pinned independent plain
 * source words and deterministic source-word pairs. No user text or
 * unlicensed data. A newly modified previously literal word/pair, or a
 * different nonliteral output, fails this narrow regression gate.
 */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {spawnSync}=require('node:child_process');
const root=path.resolve(__dirname,'..');
const baseline=path.resolve(process.argv[2]||'');
const priorRust=process.argv[3],newRust=process.argv[4],source=path.resolve(process.argv[5]||'');
if(!priorRust||!newRust||!process.argv[5])throw Error('Exact baseline, two Rust paths and pinned source needed.');
const before=require(path.join(baseline,'web/engine.js')),after=require(path.join(root,'web/engine.js'));
const hashes={en:'5351ff405b1126ef555791dd4d9798a48e3e9a501a9fc481a9da957752cfb458',ru:'6095f507cc167488ec66ada5a85ac50433503a08ad24a07c6eabdf54352c4e7f'};
const cases=[];
for(const lang of ['en','ru']){
  const bytes=fs.readFileSync(path.join(source,lang+'_50k.txt'));
  if(crypto.createHash('sha256').update(bytes).digest('hex')!==hashes[lang])throw Error('Pinned source hash mismatch.');
  const rows=bytes.toString('utf8').trimEnd().split('\n');
  if(rows.length!==50000)throw Error('Unexpected source count.');
  const words=rows.map(row=>row.slice(0,row.lastIndexOf(' '))).filter(w=>/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/.test(w)&&w.length<=40);
  for(let i=0;i<words.length;i++){
    const word=words[i]+' ',pair=words[i]+' '+words[(i*7919+113)%words.length]+' ';
    for(const mode of ['lite','smart']){
      cases.push({group:'word',mode,raw:word});
      if(pair.length<=80)cases.push({group:'pair',mode,raw:pair});
    }
  }
}
function rust(executable,input){
  const result=spawnSync(executable,[],{input,encoding:'utf8',maxBuffer:128*1024*1024});
  if(result.error||result.status!==0)throw Error('Rust comparison failed.');
  const lines=result.stdout.trimEnd().split('\n');
  if(lines.length!==cases.length)throw Error('Unexpected Rust response count.');
  return lines;
}
const input=cases.map(c=>c.mode+'\t'+c.raw+'\n').join('');
const old=rust(priorRust,input),next=rust(newRust,input),stats={};
function record(runtime,c,b,a){
  const key=runtime+':'+c.group+':'+c.mode;
  const s=stats[key]||(stats[key]={checked:0,changed:0,restored:0,newlyChanged:0,differentNonliteral:0});
  s.checked++;
  if(b===a)return;
  s.changed++;
  if(a===c.raw)s.restored++;
  else if(b===c.raw)s.newlyChanged++;
  else s.differentNonliteral++;
  if(a!==c.raw&&s.newlyChanged+s.differentNonliteral<=5)
    console.log('CLEAN_REGRESSION_FIXTURE',JSON.stringify({runtime,kind:c.group,mode:c.mode,input:c.raw,before:b,after:a}));
}
for(let i=0;i<cases.length;i++){
  const c=cases[i],settings={mode:c.mode,rules:{capitals:false}};
  record('rust',c,Buffer.from(old[i],'hex').toString('utf8'),Buffer.from(next[i],'hex').toString('utf8'));
  record('web',c,before.correctTail(c.raw,settings).text,after.correctTail(c.raw,settings).text);
}
console.log('CROSS_RUNTIME_CLEAN_CASES',cases.length);
for(const [key,value] of Object.entries(stats))console.log('CLEAN',key,JSON.stringify(value));
if(Object.values(stats).some(s=>s.newlyChanged||s.differentNonliteral))throw Error('Newly changed clean corpus input; do not promote candidate.');
