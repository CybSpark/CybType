'use strict';
// No persistent host or tabs permission, network, or editor text messages.
importScripts("settings.js");
const labels = {
  on: ['ON', 'CybType: active in the selected field only. Click to stop.'],
  paused: ['OFF', 'CybType: disabled in local settings'],
  off: ['', 'CybType: select an eligible editor, then click to enable'],
  denied: ['!', 'CybType: only eligible text fields and fresh supported paragraphs can be enabled']
};
async function badge(tabId, state) {
  const [text,title] = labels[state] || labels.denied;
  await chrome.action.setBadgeText({tabId,text});
  await chrome.action.setTitle({tabId,title});
}
async function action(tab) {
  if (!Number.isInteger(tab?.id)) return;
  const tabId=tab.id;
  try {
    const target={tabId,frameIds:[0]};
    // Restrict local preference access before injecting into the selected
    // isolated world. A failed restriction never creates a new content
    // listener; an already-running session can still receive explicit Stop.
    let restricted=false,config={mode:'off',exceptions:[],words:[]};
    try{
      await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
      restricted=true;
      const stored=await chrome.storage.local.get('preferences');
      config=CybTypePreferences.normalize(stored.preferences)??config;
    }catch{/* new activation denied; existing toggle may stop */}
    if(restricted&&config.mode!=='off'){
      // Reusing the isolated content world avoids parsing the bundled arrays
      // again on every toolbar toggle. Navigation creates a fresh world.
      const existing=await chrome.scripting.executeScript({target,
        func:()=>({present:typeof globalThis.CybTypeBrowserPreview?.toggle==='function',
          version:globalThis.CybTypeBrowserPreview?.version??null})});
      if(existing.length!==1)throw Error('isolated world not unique');
      const current=existing[0].result;
      if(current?.present&&current.version!==chrome.runtime.getManifest().version){
        // A tab surviving an extension update may still own an older session.
        // Stop it, refuse reactivation until the user reloads the tab, and
        // never stack a second input observer over a stale one.
        await chrome.scripting.executeScript({target,func:()=>globalThis.CybTypeBrowserPreview?.toggle(
          {mode:'off',exceptions:[],words:[],shortcuts:[]})});
        await badge(tabId,'denied');return;
      }
      if(!current?.present)
        await chrome.scripting.executeScript({target,files:['frequency-data.js','engine.js','settings.js','content.js']});
    }

    const results=await chrome.scripting.executeScript({target,
      func:preferences=>globalThis.CybTypeBrowserPreview?.toggle(preferences),args:[config]});
    const result=results.length===1 ? results[0].result : null;
    const state=config.mode==='off'&&(result==null||['off','paused'].includes(result))?'paused':result;
    await badge(tabId,['on','off','paused'].includes(state)?state:'denied');
  } catch { try { await badge(tabId,'denied'); } catch {} }
}
chrome.action.onClicked.addListener(action);
chrome.runtime.onMessage.addListener((message,sender)=>{
  if(sender.id===chrome.runtime.id && sender.frameId===0 &&
     Number.isInteger(sender.tab?.id) && message?.type==='cybtype-disarmed')
    badge(sender.tab.id,'off').catch(()=>{});
});
chrome.tabs.onUpdated.addListener((tabId,change)=>{
  if(change.status==='loading') badge(tabId,'off').catch(()=>{});
});
