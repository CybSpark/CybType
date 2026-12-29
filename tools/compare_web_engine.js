/* Exact differential check for storage-only frequency index changes.
 * All inputs are repository-owned synthetic examples or independently
 * licensed lexical pairs. No real user input, filesystem search or network.
 */
'use strict';
const fs=require('node:fs'),path=require('node:path');
const previous=path.resolve(process.argv[2]||'');
const candidate=path.resolve(__dirname,'..');
const before=require(path.join(previous,'web/engine.js'));
const after=require(path.join(candidate,'web/engine.js'));
let compared=0;
function compare(method,input,settings){
  const original=JSON.stringify(before[method](input,settings));
  const next=JSON.stringify(after[method](input,settings));
  if(original!==next)throw Error(`Unexpected ${method} difference for synthetic input ${JSON.stringify(input)} mode=${settings.mode}`);
  compared++;
}
for(const name of ['layout','transpositions','repeats','splits','missing','insertions']){
  const filename=path.join('data','frequency-'+name+'.tsv');
  const data=fs.readFileSync(path.join(candidate,filename),'utf8');
  if(data!==fs.readFileSync(path.join(previous,filename),'utf8'))throw Error('Pure representation change modified source data: '+filename);
  for(const row of data.trimEnd().split('\n')){
    const parts=row.split('\t'),raw=parts.slice(0,-1).join(' '),target=parts.at(-1);
    for(const mode of ['smart','lite','off']){
      const settings={mode};
      for(const input of [raw+' ',target+' ',raw.toUpperCase()+' ','hello '+raw+' ',raw+'@example.invalid '])
        compare('correctTail',input,settings);
      compare('correctText','hello '+raw+' world. '+target+' ',settings);
      compare('proseWord',target,settings);
      compare('correctTail',raw+' ',{mode,exceptions:[raw],words:[target],shortcuts:{abc:'sample text'}});
    }
  }
}
for(const input of ['hello','pro','doc','пров','при','unknown','xyz']) {
  compare('suggest',input,{mode:'smart'});
  compare('suggest',input,{mode:'lite',words:['hello','привет'],exceptions:['hello']});
}
console.log(`Exact web parity: ${compared} outputs, no changes; all six independent TSV sources unchanged.`);
