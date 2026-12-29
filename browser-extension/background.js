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
    await chrome.scripting.executeScript({target,files:['frequency-data.js','engine.js','settings.js','content.js']});
    // A settings failure must never block the user's explicit Stop action.
    let config={mode:'off',exceptions:[],words:[]};
    try{
      await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
      const stored=await chrome.storage.local.get('preferences');
      config=CybTypePreferences.normalize(stored.preferences)??config;
    }catch{/* refuse new activation, but toggle below can always stop */}

    const results=await chrome.scripting.executeScript({target,
      func:preferences=>globalThis.CybTypeBrowserPreview?.toggle(preferences),args:[config]});
    const result=results.length===1 ? results[0].result : null;
    const state=config.mode==='off'&&['off','paused'].includes(result)?'paused':result;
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
