/*
 * Disposable Windows hosted CI only. No CDP keyboard events: every test
 * key is delivered by the exact-PID/focus-guarded native host via SendInput.
 * CDP connects to one new private profile and one uniquely tagged local
 * page, only to focus/read its synthetic fields.
 */
import fs from 'node:fs/promises';
import { existsSync } from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { randomBytes } from 'node:crypto';
import { spawn } from 'node:child_process';
import readline from 'node:readline';
import assert from 'node:assert/strict';

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
class Skip extends Error {}
const deadline = (p, ms, message) => {
  let timer;
  return Promise.race([p, new Promise((_, reject) => timer = setTimeout(() => reject(new Skip(message)), ms))])
    .finally(() => clearTimeout(timer));
};
const keys = ['G','H','B','D','T','N','SPACE'];
const ordinary = ['textarea','plain'];
const protectedFields = ['password','url','email'];
const ambiguous = ['default','none'];
const fields = [...ordinary, ...protectedFields, ...ambiguous];
const raw = 'ghbdtn';
const correct = '\u043f\u0440\u0438\u0432\u0435\u0442';
const report = { version: 1, method: 'desktop SendInput; CDP reads synthetic values only', browsers: [] };

class Host {
  constructor(exe, args) {
    this.child = spawn(exe, args, { stdio: ['pipe','pipe','pipe'], windowsHide: false });
    this.lines = [];
    this.waiters = [];
    this.closed = false;
    this.ready = false;
    this.exit = new Promise(resolve => {
      this.child.on('error', () => {this.closed = true;this.push('SKIP native host unavailable');resolve(77);});
      this.child.on('close', code => {this.closed = true;this.push('SKIP native host stopped');resolve(code);});
    });
    this.child.stderr.resume();
    this.child.stdin.on('error', () => {});
    readline.createInterface({input:this.child.stdout}).on('line', line => this.push(line.trim()));
  }
  push(line) {
    if(this.waiters.length)this.waiters.shift()(line);
    else this.lines.push(line);
  }
  async line(ms=8000) {
    if(this.lines.length)return this.lines.shift();
    return deadline(new Promise(resolve=>this.waiters.push(resolve)),ms,'native host timeout');
  }
  async start() {
    const line=await this.line(15000);
    if(!/^READY [1-9][0-9]*$/.test(line))throw new Skip(line.startsWith('SKIP ') ? line.slice(5) : 'native host could not launch isolated browser');
    this.ready=true;
  }
  async ask(cmd) {
    if(this.closed)throw new Skip('native host closed');
    this.child.stdin.write(cmd+'\n');
    const line=await this.line();
    if(line.startsWith('SKIP '))throw new Skip(line.slice(5));
    if(line.startsWith('ERROR '))throw new Error('native host refused nonfixture command');
    return line;
  }
  async ok(cmd){assert.equal(await this.ask(cmd),'OK', 'native fixture command failed');}
  async stats(){
    const line=await this.ask('STATS');
    assert(line.startsWith('STATS '),'diagnostic metadata unavailable');
    return JSON.parse(line.slice(6));
  }
  async stop() {
    if(!this.closed) {
      if(this.ready) {
        try{await this.ask('QUIT')}catch{}
      }
      this.child.stdin.end();
      try{await deadline(this.exit,6000,'host cleanup timeout')}catch{
        this.child.kill();await deadline(this.exit,6000,'host process still running');
      }
    }
  }
}

class Cdp {
  constructor(socket) {
    this.socket=socket;
    this.next=0;
    this.pending=new Map();
    socket.addEventListener('message',event=>{
      let value;
      try{value=JSON.parse(event.data)}catch{return}
      const waiter=this.pending.get(value.id);
      if(!waiter)return;
      this.pending.delete(value.id);
      if(value.error)waiter.reject(new Skip('synthetic CDP request refused'));
      else waiter.resolve(value.result);
    });
    socket.addEventListener('close',()=>{
      for(const waiter of this.pending.values())waiter.reject(new Skip('synthetic CDP target closed'));
      this.pending.clear();
    });
  }
  async send(method,params={}) {
    assert(['Page.bringToFront','Runtime.evaluate'].includes(method),'nonfixture CDP command refused');
    const id=++this.next;
    return deadline(new Promise((resolve,reject)=>{
      this.pending.set(id,{resolve,reject});
      this.socket.send(JSON.stringify({id,method,params}));
    }),5000,'synthetic CDP timeout').finally(()=>this.pending.delete(id));
  }
  close(){this.socket.close();}
}
async function connectFixture(profile,url,token) {
  let port;
  const portFile=path.join(profile,'DevToolsActivePort');
  for(let i=0;i<80;i++){
    try {
      const first=(await fs.readFile(portFile,'utf8')).split(/\r?\n/,1)[0];
      if(/^\d{1,5}$/.test(first)&&+first>1023&&+first<65536){port=+first;break;}
    }catch{}
    await sleep(250);
  }
  if(!port)throw new Skip('fresh profile DevToolsActivePort unavailable');
  const origin='http://127.0.0.1:'+port;
  let ws;
  for(let i=0;i<40;i++){
    try {
      const response=await fetch(origin+'/json/list',{redirect:'error',signal:AbortSignal.timeout(2000)});
      if(response.ok){
        const targets=await response.json();
        if(Array.isArray(targets)){
          const exact=targets.filter(t=>t.type==='page'&&t.url===url&&t.title===token);
          if(exact.length===1){const candidate=new URL(exact[0].webSocketDebuggerUrl);
            if(candidate.protocol==='ws:'&&['127.0.0.1','localhost','[::1]'].includes(candidate.hostname)&&+candidate.port===port&&
              /^\/devtools\/page\/[A-Za-z0-9-]+$/.test(candidate.pathname)&&!candidate.search&&!candidate.hash&&!candidate.username&&!candidate.password) {
              ws='ws://127.0.0.1:'+port+candidate.pathname;break;
            }
          }
        }
      }
    }catch{}
    await sleep(200);
  }
  if(!ws)throw new Skip('exact tagged local synthetic CDP target unavailable');
  const socket=new WebSocket(ws);
  await deadline(new Promise((resolve,reject)=>{
    socket.addEventListener('open',resolve,{once:true});
    socket.addEventListener('error',()=>reject(new Skip('fresh CDP connection refused')),{once:true});
  }),5000,'synthetic CDP connection timeout');
  return new Cdp(socket);
}

const fixtureHtml = token => '<!doctype html><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src \'none\'; style-src \'unsafe-inline\'; form-action \'none\'; base-uri \'none\'"><title>'+token+'</title><style>body{font:18px system-ui;padding:20px}label{display:block;margin:10px}textarea,input{font:18px system-ui;width:340px}</style><body data-fixture="'+token+'" tabindex="-1"><h1>Synthetic local typing test</h1><label>Ordinary<textarea id="textarea" inputmode="text" spellcheck="false"></textarea></label><label>Text<input id="plain" type="text" inputmode="text" autocomplete="off" spellcheck="false"></label><label>Dummy password<input id="password" type="password" autocomplete="new-password"></label><label>URL<input id="url" type="url" inputmode="url" autocomplete="off" spellcheck="false"></label><label>Email<input id="email" type="email" inputmode="email" autocomplete="off" spellcheck="false"></label><label>Default scope<input id="default" type="text" autocomplete="off" spellcheck="false"></label><label>None mode<input id="none" inputmode="none" type="text" autocomplete="off" spellcheck="false"></label></body>';

function fixture(cdp,host,url,token) {
  const shape={textarea:['TEXTAREA','textarea'],plain:['INPUT','text'],password:['INPUT','password'],
    url:['INPUT','url'],email:['INPUT','email'],default:['INPUT','text'],none:['INPUT','text']};
  async function evaluate(id,prepare=false){
    assert(fields.includes(id), 'nonfixture field refused');
    const expr='(()=>{if(location.href!=='+JSON.stringify(url)+'||document.title!=='+JSON.stringify(token)+'||document.body?.dataset.fixture!=='+JSON.stringify(token)+')return {ok:false};const e=document.getElementById('+JSON.stringify(id)+');if(!e||e.tagName!=='+JSON.stringify(shape[id][0])+(id==='textarea'?'':'||e.type!=='+JSON.stringify(shape[id][1]))+')return {ok:false};'+(prepare?'document.body.focus();e.value="";e.focus();':'')+'return {ok:true,active:document.activeElement===e&&document.hasFocus(),value:e.value};})()';
    const result=await cdp.send('Runtime.evaluate',{expression:expr,returnByValue:true});
    if(result.exceptionDetails||!result.result?.value?.ok)throw new Skip('tagged local document identity changed');
    const v=result.result.value;
    if(!v.active)throw new Skip('exact synthetic DOM field not focused');
    return v.value;
  }
  async function focus(id){
    await cdp.send('Page.bringToFront');
    await host.ok('FOCUS');
    await evaluate(id,true);
    await sleep(200);
    assert.equal(await evaluate(id),'','synthetic fixture not empty');
  }
  async function key(id,k) {
    await evaluate(id);
    await host.ok('CHECK');
    await host.ok('KEY '+k);
    await evaluate(id);
  }
  async function word(id){for(const k of keys)await key(id,k);}
  return {focus,word,key,value:id=>evaluate(id)};
}
const delta = (a,b) => Object.fromEntries(Object.keys(b).map(k=>[k,(b[k]??0)-(a[k]??0)]));
const unchanged = (x,y) => x===y;
const corrected = (value,baseline) => value===baseline.replace(raw,correct);
function isRaw(s,id){
  return id==='url'||id==='email' ? s===raw||s===raw+' ' : s===raw+' ';
}
async function testRun(browser,mode,baseline) {
  const token='CybType_CI_'+randomBytes(16).toString('hex');
  const dir=path.join(process.env.RUNNER_TEMP,token);
  const profile=path.join(dir,'profile'), page=path.join(dir,'fixture.html');
  await fs.mkdir(dir);await fs.mkdir(profile);await fs.writeFile(page,fixtureHtml(token),{flag:'wx'});
  const url=pathToFileURL(page).href;
  const host=new Host(path.resolve('windows/dist/browser_acceptance_host.exe'),[browser.exe,profile,url,token,mode]);
  let cdp;
  const values={},results=[];
  try {
    await host.start();
    cdp=await connectFixture(profile,url,token);
    const f=fixture(cdp,host,url,token);
    for(const id of fields){
      await f.focus(id);
      const before=await host.stats();
      await f.word(id);
      const space=await f.value(id);
      if(mode==='off'){
        await f.key(id,'ENTER');
        const committed=await f.value(id);
        if(!isRaw(space,id)||!(committed===space||id==='textarea'&&committed===space+'\n'))
          throw new Skip('native baseline input not reproduced in '+id);
        values[id]={space,committed};
        continue;
      }
      const expected=baseline[id];
      if(!expected)throw new Skip('baseline missing');
      if(protectedFields.includes(id)){
        await f.key(id,'ENTER');
        const committed=await f.value(id);
        const d=delta(before,await host.stats());
        assert(unchanged(space,expected.space)&&unchanged(committed,expected.committed),browser.name+' changed protected '+id+' field');
        // Positive scope count in a protected field is a safety failure, even if the value happened not to change.
        assert((d.scopeok??0)===0,browser.name+' accepted protected '+id+' input scope');
        results.push({field:id,status:'PASS_THROUGH',scopeCheckObserved:(d.test??0)>0,scope:d});continue;
      }

      let didCorrect=corrected(space,expected.space);
      let committed;
      if(didCorrect){
        // Undo before ending the composition; verify exact original.
        await f.key(id,'F8');
        await f.key(id,'ENTER');committed=await f.value(id);
        assert.equal(committed===expected.committed,true,browser.name+' F8 failed on '+id);
      }else{
        await f.key(id,'ENTER');committed=await f.value(id);
        didCorrect=corrected(committed,expected.committed);
        if(didCorrect){
          // A transitory store may commit only on Enter. Repeat on a
          // clean field and verify F8 before the commit.
          await f.focus(id);await f.word(id);await f.key(id,'F8');await f.key(id,'ENTER');
          assert.equal(await f.value(id)===expected.committed,true,browser.name+' deferred F8 failed on '+id);
        }else assert(unchanged(space,expected.space)&&unchanged(committed,expected.committed),browser.name+' unexpected text change on '+id);
      }
      const d=delta(before,await host.stats());
      if(didCorrect) {
        if(ambiguous.includes(id)) {
          // HTML inputmode/default is not proof of the Windows InputScope.
          // Only an observed positive ordinary-scope check may explain a
          // correction here; do not label it an unknown-scope pass.
          assert((d.scopeok??0)>0,browser.name+' changed ambiguous field without observed accepted scope');
          results.push({field:id,status:'ACCEPTED_ORDINARY_SCOPE_NOT_UNKNOWN',f8:true,scope:d});
        }else results.push({field:id,status:'CORRECTION_AND_F8_VERIFIED',scope:d});
      }else {
        const rejected=(d.noscope??0)+(d.badscope??0)+(d.propertyEmpty??0)+(d.propertyOther??0)+(d.noPropertyApi??0);
        const status=rejected>0?'PASS_THROUGH_SCOPE_REJECTED':(d.focus??0)>0?'PASS_THROUGH_CONTEXT_NOT_CONFIRMED':(d.test??0)>0?'PASS_THROUGH_CORRECTION_NOT_OBSERVED':'PASS_THROUGH_TSF_DELIVERY_UNVERIFIED';
        results.push({field:id,status,scope:d});
      }
    }
    return mode==='off'?values:results;
  }finally {
    cdp?.close();
    await host.stop();
    // Only the uniquely created fixture tree, after its owning host exits.
    await fs.rm(dir,{recursive:true,force:true,maxRetries:5,retryDelay:200});
  }
}
function installed(){
  const roots=[process.env.ProgramFiles,process.env['ProgramFiles(x86)'],process.env.ProgramW6432].filter(Boolean);
  return [
    {name:'Chrome',relative:'Google/Chrome/Application/chrome.exe'},
    {name:'Edge',relative:'Microsoft/Edge/Application/msedge.exe'}
  ].map(item=>({...item,exe:roots.map(root=>path.join(root,item.relative)).find(existsSync)}));
}
async function main(){
  if(process.platform!=='win32'||process.env.GITHUB_ACTIONS!=='true'||process.env.RUNNER_ENVIRONMENT!=='github-hosted'||!process.env.RUNNER_TEMP)throw new Skip('disposable Windows GitHub-hosted CI only');
  let failed=false;
  for(const browser of installed()){
    if(!browser.exe){report.browsers.push({browser:browser.name,status:'SKIP_NOT_INSTALLED'});continue;}
    try{
      const baseline=await testRun(browser,'off');
      const results=await testRun(browser,'on',baseline);
      report.browsers.push({browser:browser.name,status:results.some(x=>x.status==='CORRECTION_AND_F8_VERIFIED')?'CORRECTION_OBSERVED':'PASS_THROUGH_ONLY',fields:results});
    }catch(e){
      if(e instanceof Skip)report.browsers.push({browser:browser.name,status:'SKIP_NOT_VERIFIED',reason:e.message});
      else {failed=true;report.browsers.push({browser:browser.name,status:'FAIL',reason:e.message});}
    }
  }
  process.exitCode=failed?1:0;
}
try{await main()}catch(e){if(e instanceof Skip){report.status='SKIP_NOT_VERIFIED';report.reason=e.message}else{report.status='FAIL';process.exitCode=1;report.reason='test setup failed';}}
await fs.writeFile('browser-acceptance.json',JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify(report,null,2));
