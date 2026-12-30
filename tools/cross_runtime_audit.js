/* Compare the same repository-owned/licensed bounded plain-word corpus in
 * the actual Rust and JavaScript engines. Capitals disabled in web because
 * native correct_boundary does not infer a sentence start. No user text.
 * This audit distinguishes evidence from compatibility: differences are
 * reported, not automatically treated as one implementation being correct.
 */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {spawnSync}=require('node:child_process');
const root=path.resolve(__dirname,'..'),engine=require(path.join(root,'web/engine.js'));
const executable=process.argv[2];if(!executable)throw Error('Exact built Rust probe path needed.');
const cases=[];
const add=(group,mode,raw,expectLiteral=false)=>{
  if(raw.length>80||raw.includes('\n')||raw.includes('\t')) throw Error('Invalid bounded fixture');
  cases.push({group,mode,raw,expectLiteral});
};
for(const name of ['layout','transpositions','repeats','splits','missing','insertions']){
  const rows=fs.readFileSync(path.join(root,'data','frequency-'+name+'.tsv'),'utf8').trimEnd().split('\n');
  for(const [index,row] of rows.entries()){
    const parts=row.split('\t'),raw=parts.slice(0,-1).join(' '),target=parts.at(-1);
    if(!/^[A-Za-zА-Яа-яЁё]+(?: [A-Za-zА-Яа-яЁё]+)?$/u.test(raw)||!/^[A-Za-zА-Яа-яЁё]+$/u.test(target))
      throw Error('Unexpected plain lexical fixture: '+name);
    for(const mode of ['smart','lite','off']){
      add(name+'-raw',mode,raw+' ',mode==='off');
      add(name+'-target',mode,target+' ',mode==='off');
    }
    add(name+'-title','smart',raw[0].toUpperCase()+raw.slice(1)+' ');
    add(name+'-uppercase','smart',raw.toUpperCase()+' ',true);
    if(index<50){
      add(name+'-technical','smart','git '+raw+' ',true);
      if(!raw.includes(' '))add(name+'-email','smart',raw+'@example.invalid ',true);
    }
  }
}
for(const raw of ['ghbdtn ','руддщ ','превет ','спосибо ','зеленый ','москва ','знаю что ','я спросила ','в в ','git ghbdtn ','hello42 ','x@y.invalid ','GHBDTN '])
  for(const mode of ['smart','lite','off'])add('curated',mode,raw,mode==='off'||/^git |[0-9@]|^GHBDTN/.test(raw));

const input=cases.map(c=>c.mode+'\t'+c.raw+'\n').join('');
const proc=spawnSync(executable,[],{input,encoding:'utf8',maxBuffer:64*1024*1024});
if(proc.error||proc.status!==0)throw Error('Rust probe failed; no parity result.');
const lines=proc.stdout.trimEnd().split('\n');if(lines.length!==cases.length)throw Error('Wrong Rust response count.');
const stats=new Map(),sample=[],hash=crypto.createHash('sha256');let mismatch=0,literalFailure=0;
for(let i=0;i<cases.length;i++){
  const c=cases[i],line=lines[i];
  if(!/^(?:[0-9a-f]{2})+$/.test(line))throw Error('Invalid Rust response encoding.');
  const native=Buffer.from(line,'hex').toString('utf8');
  const web=engine.correctTail(c.raw,{mode:c.mode,rules:{capitals:false}}).text;
  if(c.expectLiteral&&(native!==c.raw||web!==c.raw))literalFailure++;
  const key=c.group+':'+c.mode;
  const item=stats.get(key)||{cases:0,differences:0};
  item.cases++;
  if(native!==web){
    item.differences++;mismatch++;
    if(sample.length<24)sample.push({group:c.group,mode:c.mode,raw:c.raw,rust:native,web});
  }
  stats.set(key,item);hash.update(JSON.stringify([c.group,c.mode,c.raw,native,web])+'\n');
}
console.log('CROSS_RUNTIME_CASES',cases.length);
console.log('CROSS_RUNTIME_DIFFERENCES',mismatch);
console.log('CROSS_RUNTIME_SHARED_LITERAL_FAILURES',literalFailure);
console.log('CROSS_RUNTIME_DIGEST',hash.digest('hex'));
for(const [group,counts] of stats)if(counts.differences)console.log(group,JSON.stringify(counts));
for(const s of sample)console.log('SYNTHETIC_DIFFERENCE',JSON.stringify(s));
if(literalFailure)throw Error('Shared literal guard regression; production review required.');
if(mismatch)throw Error('Bounded cross-runtime lexical parity regression.');

// Separate contextual production route audit, preserving the historic
// bounded corpus digest above. Only the six ambiguous greetings differ.
const contextual=[];
const pairs=fs.readFileSync(path.join(root,'tests/punctuation-new.tsv'),'utf8').trimEnd().split('\n');
for(const row of pairs){
  const [a,b]=row.split('\t'),raw=a+' '+b+' ';
  const greeting=['привет','здравствуйте'].includes(a);
  for(const mode of ['smart','lite','off'])for(const initial of [true,false]){
    const expected=mode==='smart'&&(!greeting||initial)?a+', '+b+' ':raw;
    contextual.push({mode,initial,raw,expected});
  }
}
const contextInput=contextual.map(c=>c.mode+(c.initial?'':'-noninitial')+'\t'+c.raw+'\n').join('');
const contextProc=spawnSync(executable,[],{input:contextInput,encoding:'utf8',maxBuffer:4*1024*1024});
if(contextProc.error||contextProc.status!==0)throw Error('Contextual Rust probe failed.');
const contextLines=contextProc.stdout.trimEnd().split('\n');
if(contextLines.length!==contextual.length)throw Error('Wrong contextual response count.');
let greetingVetoes=0;
for(let i=0;i<contextual.length;i++){
  const c=contextual[i];
  const rust=Buffer.from(contextLines[i],'hex').toString('utf8');
  const web=engine.correctContextualTail(c.raw,{mode:c.mode,rules:{capitals:false}},c.initial).text;
  if(rust!==c.expected||web!==c.expected)throw Error('Contextual proof mismatch '+JSON.stringify(c));
  if(!c.initial&&c.mode==='smart'&&c.expected===c.raw)greetingVetoes++;
}
if(contextual.length!==1500||greetingVetoes!==6)throw Error('Unexpected contextual corpus coverage.');
console.log('CONTEXTUAL_PUNCTUATION_CASES',contextual.length);
console.log('CONTEXTUAL_PUNCTUATION_VETOES',greetingVetoes);
console.log('CONTEXTUAL_PUNCTUATION_DIFFERENCES',0);
