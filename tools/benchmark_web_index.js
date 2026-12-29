/* Cold engine load and identical local synthetic operations, not browser/app latency.
 * node tools/benchmark_web_index.js /path/to/previous/exact/checkout
 */
'use strict';
const {spawnSync}=require('node:child_process'),path=require('node:path');
const previous=path.resolve(process.argv[2]||'');
const candidate=path.resolve(__dirname,'..');
const code=`
const {performance}=require('node:perf_hooks');
const [file,mode]=process.argv.slice(1);
global.gc();const heapBefore=process.memoryUsage().heapUsed;
const start=performance.now();const engine=require(file);
const loaded=performance.now();
for(let i=0;i<100;i++)engine.correctTail(i%2?'docment ':'ghbdtn ',{mode});
const finished=performance.now();global.gc();
console.log(JSON.stringify({loadMs:loaded-start,through100Ms:finished-start,heapKiB:(process.memoryUsage().heapUsed-heapBefore)/1024}));
`;
const median=(values)=>values.sort((a,b)=>a-b)[Math.floor(values.length/2)];
for(const mode of ['lite','smart']){
 const runs={previous:[],candidate:[]};
 for(let i=0;i<9;i++){
   for(const [label,root] of i%2?[['candidate',candidate],['previous',previous]]:[['previous',previous],['candidate',candidate]]){
     const result=spawnSync(process.execPath,['--expose-gc','-e',code,path.join(root,'web/engine.js'),mode],{encoding:'utf8',timeout:15000});
     if(result.status!==0)throw Error(result.stderr||'benchmark child failed');
     runs[label].push(JSON.parse(result.stdout));
   }
 }
 const summary={mode};
 for(const [label,values] of Object.entries(runs))summary[label]=Object.fromEntries(['loadMs','through100Ms','heapKiB'].map(k=>[k,Math.round(median(values.map(v=>v[k]))*10)/10]));
 console.log(JSON.stringify(summary));
}
