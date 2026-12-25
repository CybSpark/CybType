/* One selected textarea, one session. No document-wide input listeners. */
(() => {
  'use strict';
  if(globalThis.CybTypeBrowserPreview) return globalThis.CybTypeBrowserPreview.toggle();
  const engine=globalThis.CybTypeEngine;
  const MAX=80, UNDO_MS=10000;
  const settings=Object.freeze({mode:'lite',rules:Object.freeze({
    layout:true,typo:true,join:true,duplicates:false,grammar:false,punctuation:false,
    yo:false,names:false,capitals:false,abbreviations:false
  })});
  const letter=/^[A-Za-zА-Яа-яЁё]$/u;
  const fragment=/^[A-Za-zА-Яа-яЁё]+(?: [A-Za-zА-Яа-яЁё]+)? ?$/u;
  const sensitive=/(?:password|passcode|passwd|secret|token|otp|pin|cvv|credit.?card|card.?number|verification|security.?code|парол|секрет|пин.?код|номер.?карт|код.?подтверж)/iu;
  let session=null;
  function eligible(el) {
    if(!(el instanceof HTMLTextAreaElement)||el.ownerDocument!==document||
       !el.isConnected||el.disabled||el.readOnly||el.inert||
       el.closest('[hidden],[inert],[aria-hidden="true"]')||
       el.getClientRects().length===0||el.type!=='textarea'||
       window!==window.top||!/^https?:$/.test(location.protocol)) return false;
    const style=getComputedStyle(el);
    if(style.visibility!=='visible'||style.display==='none'||
       style.webkitTextSecurity&&style.webkitTextSecurity!=='none'||
       el.matches('[autocomplete="one-time-code"],[autocomplete*="password"],[autocomplete^="cc-"]'))return false;
    // Inspect field descriptors only, never neighboring field values.
    for(const attr of ['id','name','autocomplete','aria-label','placeholder','data-sensitive']){
      if(attr==='data-sensitive'&&el.hasAttribute(attr))return false;
      if(sensitive.test(el.getAttribute(attr)||''))return false;
    }
    if(el.form?.querySelector('input[type="password"],input[autocomplete="one-time-code"],input[autocomplete^="cc-"]'))return false;
    return true;
  }
  function focused(s){return session===s&&document.activeElement===s.el&&document.visibilityState==='visible'&&eligible(s.el);}
  function reset(s){s.start=-1;s.buffer='';s.pending=null;s.undo=null;s.shift=null;s.lastShift=null;s.lineSafe=false;}
  function stop(notify=true){
    if(session){const s=session;session=null;s.abort.abort();reset(s);}
    if(notify){try{chrome.runtime.sendMessage({type:'cybtype-disarmed'}).catch(()=>{});}catch{}}
    return 'off';
  }
  function exact(s,start,value){
    const e=s.el, end=start+value.length;
    return focused(s)&&start>=0&&value.length<=MAX&&e.selectionStart===end&&
      e.selectionEnd===end&&e.textLength===end&&e.value.slice(start,end)===value;
  }
  function replace(s,start,before,after) {
    if(!after||after.length>MAX||!exact(s,start,before))return false;
    s.writing=true;
    try{
      s.el.setRangeText(after,start,start+before.length,'end');
      if(!exact(s,start,after))return false;
      s.el.dispatchEvent(new InputEvent('input',{bubbles:true,inputType:'insertReplacementText',data:null}));
      return exact(s,start,after);
    }catch{return false;}finally{s.writing=false;}
  }
  function before(s,event){
    if(!focused(s)){stop();return;}
    if(s.writing)return;
    const e=s.el,c=event.data,pos=e.selectionStart;
    s.pending=null;s.undo=null;s.shift=null;s.lastShift=null;
    if(!event.isTrusted||event.isComposing||pos!==e.selectionEnd||pos!==e.textLength||pos<0){reset(s);return;}
    // An unsupported edit (digits, code punctuation, paste, navigation,
    // etc.) makes the line uncertain until its next observed newline.
    if(event.inputType==='insertLineBreak'||event.inputType==='insertParagraph'){
      reset(s);s.pending={newline:true,at:pos};return;
    }
    if(event.inputType!=='insertText'||typeof c!=='string'||(!letter.test(c)&&c!==' ')){
      reset(s);return;
    }
    if(!s.lineSafe){
      if(pos!==0&&e.value.slice(pos-1,pos)!=='\n')return;
      s.lineSafe=true;
    }
    if(s.start<0||pos!==s.start+s.buffer.length||s.buffer.length>=MAX||
       (s.buffer&&e.value.slice(s.start,pos)!==s.buffer)){
      if(s.start>=0){reset(s);return;}
    }
    // Never derive a word by reading existing text. Start only at a boundary
    // and capture only trusted characters typed into this armed field.
    if(s.start<0){
      if(c===' '||pos>0&&!/\s/u.test(e.value.slice(pos-1,pos)))return;
      s.start=pos;
    }
    if(c===' '&&(!s.buffer||s.buffer.endsWith(' '))){reset(s);return;}
    if(letter.test(c)&&s.buffer.endsWith(' ')&&s.buffer.trimEnd().includes(' ')){
      const cut=s.buffer.indexOf(' ')+1;
      s.start+=cut;s.buffer=s.buffer.slice(cut);
    }
    const next=s.buffer+c;
    if(next.length>MAX||!fragment.test(next)){reset(s);return;}
    s.pending={start:s.start,next,c};
  }
  function input(s,event){
    if(s.writing)return;
    if(!focused(s)){stop();return;}
    const p=s.pending;s.pending=null;
    if(p?.newline){
      reset(s);
      if(event.isTrusted&&!event.isComposing&&['insertLineBreak','insertParagraph'].includes(event.inputType)&&exact(s,p.at,'\n'))s.lineSafe=true;
      return;
    }
    if(!p||!event.isTrusted||event.isComposing||event.inputType!=='insertText'||event.data!==p.c||
       !exact(s,p.start,p.next)){reset(s);return;}
    s.buffer=p.next;
    if(p.c!==' ')return;
    const corrected=engine.correctTail(p.next,settings);
    if(corrected.text===p.next)return;
    if(!fragment.test(corrected.text)||corrected.text.length>MAX||
       !corrected.changes.length||!corrected.changes.every(x=>['layout','typo','join'].includes(x.rule))){
      reset(s);return;
    }
    if(replace(s,p.start,p.next,corrected.text)){
      s.buffer=corrected.text;
      s.undo={start:p.start,before:p.next,after:corrected.text,until:performance.now()+UNDO_MS};
    }else reset(s);
  }
  function undo(s){
    const u=s.undo;reset(s);
    return !!u&&performance.now()<=u.until&&replace(s,u.start,u.after,u.before);
  }
  function keydown(s,e){
    if(!focused(s)){stop();return;}
    if(!e.isTrusted||e.isComposing){reset(s);return;}
    if(e.key==='Shift'){
      if(!s.undo||e.repeat||e.ctrlKey||e.altKey||e.metaKey||!['ShiftLeft','ShiftRight'].includes(e.code)||s.shift){
        s.shift=null;s.lastShift=null;return;
      }
      s.shift={code:e.code,at:performance.now()};return;
    }
    s.shift=null;s.lastShift=null;
    if(e.key==='F8'&&!e.repeat&&!e.shiftKey&&!e.ctrlKey&&!e.altKey&&!e.metaKey){
      if(undo(s))e.preventDefault();
      return;
    }
    // Other input or navigation makes the previous undo stale. beforeinput
    // separately verifies the still-owned buffer and caret.
    s.undo=null;
    if(e.key.length!==1||e.ctrlKey||e.metaKey||e.altKey||e.key==='\t')reset(s);
  }
  function keyup(s,e){
    if(!focused(s)){stop();return;}
    if(!e.isTrusted||e.isComposing||e.key!=='Shift')return;
    const now=performance.now(),press=s.shift;s.shift=null;
    if(!press||press.code!==e.code||e.ctrlKey||e.altKey||e.metaKey||e.shiftKey||
       now-press.at>250||!s.undo){s.lastShift=null;return;}
    const last=s.lastShift;
    if(last&&last.code===press.code&&press.at-last.at<=450){undo(s);return;}
    s.lastShift={code:press.code,at:now};
  }
  function toggle(){
    if(session)return stop(false);
    const el=document.activeElement;
    if(!engine||!eligible(el))return 'denied';
    const s={el,abort:new AbortController(),writing:false};session=s;reset(s);
    const on=(target,type,fn)=>target.addEventListener(type,fn,{signal:s.abort.signal,capture:true});
    on(el,'beforeinput',e=>before(s,e));on(el,'input',e=>input(s,e));
    on(el,'keydown',e=>keydown(s,e));on(el,'keyup',e=>keyup(s,e));
    on(el,'compositionstart',()=>reset(s));on(el,'compositionend',()=>reset(s));
    on(el,'pointerdown',()=>reset(s));on(el,'blur',()=>stop());
    on(document,'visibilitychange',()=>{if(document.visibilityState!=='visible')stop();});
    on(window,'pagehide',()=>stop());
    return 'on';
  }
  globalThis.CybTypeBrowserPreview=Object.freeze({toggle});
  return toggle();
})();
