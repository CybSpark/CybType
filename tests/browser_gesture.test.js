/* Deterministic test-only extension worker and isolated-world mock.
 * Every synthetic active element rejects any value read. Actual Chromium
 * acceptance independently exercises delayed preferences/navigation/focus.
 */
'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=fs.readFileSync(path.join(__dirname,'../browser-extension/background.js'),'utf8');
function fixture(){
 const selected=()=>Object.defineProperty({},'value',{get(){throw Error('The proof must not read editor text');}});
 const url='https://synthetic.invalid/';
 let serial=0,clock=0,hold=null,stopHold=null;
 const calls=[],events={};
 const page=(documentId,href=url)=>{
  const world=vm.createContext({document:{activeElement:selected(),visibilityState:'visible'},location:{href},
    performance:{now:()=>clock},setTimeout:()=>0});
  return {documentId,href,world,active:false};
 };
 const state={page:page('doc-a'),badge:'',withoutId:false,failStorage:false};
 const event=name=>({addListener:fn=>{events[name]=fn;}});
 const chrome={
  runtime:{id:'fixture',getManifest:()=>({version:'0.2.17'}),onMessage:event('message')},
  action:{setBadgeText:async ({text})=>{state.badge=text;},setTitle:async()=>{},onClicked:event('clicked')},
  tabs:{onUpdated:event('updated'),onRemoved:event('removed')},
  storage:{local:{setAccessLevel:async()=>{if(state.failStorage)throw Error('storage restriction unavailable');},
    get:async()=>{if(hold){hold.started();await hold.gate;hold=null;}return {preferences:{mode:'smart',exceptions:[],words:[],shortcuts:[]}};}}},
  scripting:{executeScript:async ({target,args=[],func,files})=>{
   const at=state.page;
   if(stopHold&&func&&func.toString().startsWith('token=>')){
    const waiting=stopHold;stopHold=null;waiting.started();await waiting.gate;
   }
   calls.push({target:JSON.parse(JSON.stringify(target)),files:!!files});
   if(target.documentIds&&target.documentIds[0]!==at.documentId)throw Error('That document is gone');
   let result;
   if(files){
    at.world.CybTypeBrowserPreview={version:'0.2.17',toggle:pref=>{if(at.active){at.active=false;return 'off';}
      if(pref.mode==='off')return 'paused';at.active=true;return 'on';}};
   }else{
    at.world.__args=args;try{result=vm.runInContext('('+func.toString()+')(...__args)',at.world);}finally{delete at.world.__args;}
   }
   return [{frameId:0,documentId:state.withoutId?undefined:at.documentId,result}];
  }}
 };
 const context=vm.createContext({chrome,importScripts:()=>{},CybTypePreferences:{normalize:x=>x},crypto:{randomUUID:()=>String(++serial)}});
 vm.runInContext(source,context);
 const tab=()=>({id:9,url:state.page.href,status:'complete'});
 const delayed=()=>{
  let enter,release;
  const started=new Promise(resolve=>enter=resolve),gate=new Promise(resolve=>release=resolve);
  hold={started:enter,gate};return {started,release};
 };
 const delayedStop=()=>{
  let enter,release;
  const started=new Promise(resolve=>enter=resolve),gate=new Promise(resolve=>release=resolve);
  stopHold={started:enter,gate};return {started,release};
 };
 return {state,events,calls,tab,delayed,delayedStop,page,selected,setClock:n=>{clock=n;}};
}
test('gesture is bound to the exact document and focused element before storage',async()=>{
 const f=fixture(),gate=f.delayed(),run=f.events.clicked(f.tab());
 await gate.started;
 f.state.page.world.document.activeElement=f.selected();
 gate.release();await run;
 assert.equal(f.state.page.active,false);assert.equal(f.state.badge,'!');
 assert.ok(f.calls[0].target.frameIds);
 assert.ok(f.calls.slice(1).every(x=>x.target.documentIds?.[0]==='doc-a'));
 await f.events.clicked(f.tab());
 assert.equal(f.state.page.active,true);assert.equal(f.state.badge,'ON');
 await f.events.clicked(f.tab());
 assert.equal(f.state.page.active,false);assert.equal(f.state.badge,'');
});
test('same-origin new document cannot inherit pending gesture even without navigation event',async()=>{
 const f=fixture(),gate=f.delayed(),run=f.events.clicked(f.tab());
 await gate.started;
 f.state.page=f.page('doc-b'); // same URL, new document identity
 gate.release();await run;
 assert.equal(f.state.page.active,false);
 assert.notEqual(f.state.badge,'ON');
 assert.ok(f.calls.slice(1).every(x=>x.target.documentIds?.[0]==='doc-a'));
 await f.events.clicked(f.tab());assert.equal(f.state.page.active,true);
});
test('observed navigation and a rapid second click cancel a pending gesture',async()=>{
 for(const nav of [false,true]){
  const f=fixture(),gate=f.delayed(),run=f.events.clicked(f.tab());
  await gate.started;
  if(nav){f.events.updated(9,{status:'loading'});f.state.page=f.page('doc-b');}
  else await f.events.clicked(f.tab());
  gate.release();await run;
  assert.equal(f.state.page.active,false);assert.equal(f.state.badge,'');
  await f.events.clicked(f.tab());assert.equal(f.state.page.active,true);
 }
});
test('expired/missing proof and failed trusted-context restriction cannot arm a field',async()=>{
 const elapsed=fixture(),gate=elapsed.delayed(),run=elapsed.events.clicked(elapsed.tab());
 await gate.started;elapsed.setClock(6000);gate.release();await run;
 assert.equal(elapsed.state.page.active,false);assert.equal(elapsed.state.badge,'!');
 const missing=fixture();missing.state.withoutId=true;await missing.events.clicked(missing.tab());
 assert.equal(missing.state.page.active,false);assert.equal(missing.calls.filter(x=>x.files).length,0);
 const denied=fixture();denied.state.failStorage=true;await denied.events.clicked(denied.tab());
 assert.equal(denied.state.page.active,false);assert.equal(denied.state.badge,'OFF');assert.equal(denied.calls.filter(x=>x.files).length,0);
});

test('a late stop cannot disable a subsequent gesture in the same document',async()=>{
 const f=fixture(),gate=f.delayed(),run=f.events.clicked(f.tab());
 await gate.started;
 const stop=f.delayedStop(),cancel=f.events.clicked(f.tab());
 await stop.started;
 gate.release();
 await Promise.resolve();await Promise.resolve();
 const repeat=f.events.clicked(f.tab());
 stop.release();
 await Promise.all([run,cancel,repeat]);
 assert.equal(f.state.page.active,false);assert.equal(f.state.badge,'');
 await f.events.clicked(f.tab());
 assert.equal(f.state.page.active,true);assert.equal(f.state.badge,'ON');
 const navigationStop=f.delayedStop();
 f.events.updated(9,{url:f.state.page.href+'#next'});
 await navigationStop.started;
 f.state.page.href+='#next';f.state.page.world.location.href=f.state.page.href;
 await f.events.clicked(f.tab()); // blocked until the old stop has finished
 navigationStop.release();
 await new Promise(resolve=>setImmediate(resolve));
 assert.equal(f.state.page.active,false);assert.equal(f.state.badge,'');
 await f.events.clicked(f.tab());assert.equal(f.state.page.active,true);
});
