'use strict';
// No persistent host or tabs permission, network, or editor text messages.
importScripts("settings.js");
const labels = {
  on: ['ON', 'CybType: active in the selected field only. Click to stop.'],
  paused: ['OFF', 'CybType: disabled in local settings'],
  off: ['', 'CybType: select an eligible editor, then click to enable'],
  denied: ['!', 'CybType: only eligible text fields and fresh supported paragraphs can be enabled']
};
const pendingActions=new Map(),activeDocuments=new Map(),stopBarriers=new Map();
const disabled=()=>({mode:'off',exceptions:[],words:[],shortcuts:[]});
async function badge(tabId, state) {
  const [text,title] = labels[state] || labels.denied;
  await chrome.action.setBadgeText({tabId,text});
  await chrome.action.setTitle({tabId,title});
}
async function preferencesForGesture(){
  let restricted=false,config=disabled();
  try{
    await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
    restricted=true;
    const stored=await chrome.storage.local.get('preferences');
    config=CybTypePreferences.normalize(stored.preferences)??config;
  }catch{/* new activation denied; an existing session may still stop */}
  return {restricted,config};
}
function stillCurrent(request){
  return !request.cancelled&&pendingActions.get(request.tabId)===request;
}
function exactResult(results,documentId){
  return Array.isArray(results)&&results.length===1&&results[0].frameId===0&&results[0].documentId===documentId;
}
function forgetActive(tabId,documentId){
  if(activeDocuments.get(tabId)===documentId)activeDocuments.delete(tabId);
}
async function stopDocument(tabId,documentId,nonce=null){
  if(!documentId)return;
  try{
    await chrome.scripting.executeScript({target:{tabId,documentIds:[documentId]},args:[nonce],func:token=>{
      const proof=globalThis.CybTypeActivationProof;
      if(proof&&(token===null||proof.nonce===token))delete globalThis.CybTypeActivationProof;
      globalThis.CybTypeBrowserPreview?.toggle({mode:'off',exceptions:[],words:[],shortcuts:[]});
    }});
  }catch{/* exact old document may already be gone; never target the replacement */}
  forgetActive(tabId,documentId);
}
// A stop/badge sequence must finish before a subsequent gesture can arm
// the same document. Otherwise an older asynchronous stop may disable it.
function queueStop(tabId,documentId,nonce=null,badgeOff=false){
  const before=stopBarriers.get(tabId)??Promise.resolve();
  const task=before.then(async()=>{
    await stopDocument(tabId,documentId,nonce);
    if(badgeOff)try{await badge(tabId,'off');}catch{}
  });
  stopBarriers.set(tabId,task);
  task.finally(()=>{if(stopBarriers.get(tabId)===task)stopBarriers.delete(tabId);});
  return task;
}
async function action(tab) {
  if (!Number.isInteger(tab?.id)) return;
  const tabId=tab.id,existing=pendingActions.get(tabId);
  if(existing){
    // A second click while activation is pending is a cancellation, not
    // another activation. Stop only the already identified exact document.
    existing.cancelled=true;
    existing.stopPromise??=queueStop(tabId,existing.documentId??activeDocuments.get(tabId),existing.nonce);
    await existing.stopPromise;
    return;
  }
  if(stopBarriers.has(tabId))return; // retry after the preceding stop completes
  const request={tabId,nonce:crypto.randomUUID(),documentId:null,cancelled:false};
  pendingActions.set(tabId,request);
  let state='denied';
  try {
    if(typeof tab.url!=='string'||tab.status==='loading'||(tab.pendingUrl&&tab.pendingUrl!==tab.url))return;
    // Before any preference read, bind this user gesture to the actual
    // top-level document and exact focused element in the isolated world.
    // No field value, surrounding text, document title or listener is read/
    // installed here. The temporary reference expires and is never stored.
    const snapshot=await chrome.scripting.executeScript({target:{tabId,frameIds:[0]},args:[request.nonce,tab.url],
      func:(nonce,url)=>{
        if(location.href!==url||document.visibilityState!=='visible'||!document.activeElement)return {matched:false};
        globalThis.CybTypeActivationProof={nonce,element:document.activeElement,until:performance.now()+5000};
        setTimeout(()=>{if(globalThis.CybTypeActivationProof?.nonce===nonce)delete globalThis.CybTypeActivationProof;},5000);
        return {matched:true,present:typeof globalThis.CybTypeBrowserPreview?.toggle==='function',
          version:globalThis.CybTypeBrowserPreview?.version??null};
      }});
    if(!Array.isArray(snapshot)||snapshot.length!==1||snapshot[0].frameId!==0||
       typeof snapshot[0].documentId!=='string'||!snapshot[0].documentId||!snapshot[0].result?.matched)return;
    request.documentId=snapshot[0].documentId;
    if(!stillCurrent(request))return;
    const target={tabId,documentIds:[request.documentId]};
    // activeTab survives same-origin navigation. All subsequent operations
    // target the exact document ID, never a later occupant of frameId 0.
    const {restricted,config}=await preferencesForGesture();
    if(!stillCurrent(request))return;
    const current=snapshot[0].result;
    if(restricted&&config.mode!=='off'){
      if(current.present&&current.version!==chrome.runtime.getManifest().version){
        await stopDocument(tabId,request.documentId,request.nonce);return;
      }
      if(!current.present){
        const installed=await chrome.scripting.executeScript({target,files:['frequency-data.js','engine.js','settings.js','content.js']});
        if(!exactResult(installed,request.documentId))return;
      }
    }
    if(!stillCurrent(request))return;
    const results=await chrome.scripting.executeScript({target,args:[config,request.nonce,tab.url],
      func:(preferences,nonce,url)=>{
        const proof=globalThis.CybTypeActivationProof,api=globalThis.CybTypeBrowserPreview;
        const stop=()=>api?.toggle({mode:'off',exceptions:[],words:[],shortcuts:[]});
        if(proof?.nonce===nonce)delete globalThis.CybTypeActivationProof;
        if(preferences.mode==='off')return stop();
        if(!proof||proof.nonce!==nonce||performance.now()>proof.until||
           document.visibilityState!=='visible'||location.href!==url||document.activeElement!==proof.element){
          stop();return 'denied';
        }
        return api?.toggle(preferences);
      }});
    if(!exactResult(results,request.documentId)||!stillCurrent(request))return;
    const result=results[0].result;
    state=config.mode==='off'&&(result==null||['off','paused'].includes(result))?'paused':result;
    if(!['on','off','paused'].includes(state))state='denied';
    if(state==='on')activeDocuments.set(tabId,request.documentId);
    else forgetActive(tabId,request.documentId);
  } catch {/* failure closes the exact document session below */}
  finally {
    if(request.cancelled||state==='denied'){
      await request.stopPromise;
      await stopDocument(tabId,request.documentId??activeDocuments.get(tabId),request.nonce);
      if(request.cancelled)state='off';
    }
    try{await badge(tabId,state);}catch{}
    // A navigation or second click can arrive while setting the badge.
    if(request.cancelled&&state!=='off'){
      await request.stopPromise;
      await stopDocument(tabId,request.documentId,request.nonce);
      try{await badge(tabId,'off');}catch{}
    }
    // A second click may even arrive while the final off badge is pending.
    await request.stopPromise;
    if(pendingActions.get(tabId)===request)pendingActions.delete(tabId);
  }
}
chrome.action.onClicked.addListener(action);
chrome.runtime.onMessage.addListener((message,sender)=>{
  if(sender.id!==chrome.runtime.id||sender.frameId!==0||!Number.isInteger(sender.tab?.id)||message?.type!=='cybtype-disarmed')return;
  const tabId=sender.tab.id,known=activeDocuments.get(tabId),pending=pendingActions.get(tabId);
  if(known&&sender.documentId!==known)return;
  if(pending){
    if(pending.documentId&&pending.documentId===sender.documentId){
      pending.cancelled=true;
      forgetActive(tabId,sender.documentId);
    }
    return; // the pending gesture owns its final badge
  }
  forgetActive(tabId,sender.documentId);
  queueStop(tabId,null,null,true);
});
chrome.tabs.onUpdated.addListener((tabId,change)=>{
  if(change.status!=='loading'&&typeof change.url!=='string')return;
  const pending=pendingActions.get(tabId),documentId=activeDocuments.get(tabId);
  if(documentId)activeDocuments.delete(tabId);
  if(pending){
    pending.cancelled=true;
    const known=pending.documentId??documentId;
    if(known)pending.stopPromise??=queueStop(tabId,known,pending.nonce);
    return;
  }
  queueStop(tabId,documentId,null,true);
});
chrome.tabs.onRemoved.addListener(tabId=>{
  const pending=pendingActions.get(tabId);
  if(pending)pending.cancelled=true;
  activeDocuments.delete(tabId);
});
