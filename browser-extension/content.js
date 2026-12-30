/* One selected editor and bounded typing range. No document-wide input listeners. */
(() => {
  'use strict';
  if(globalThis.CybTypeBrowserPreview) return 'ready';
  const engine=globalThis.CybTypeEngine;
  const MAX=80, UNDO_MS=10000;
  const settings=Object.freeze({mode:'lite',rules:Object.freeze({
    layout:true,typo:true,join:true,duplicates:false,grammar:false,punctuation:false,
    yo:false,names:false,capitals:false,abbreviations:false
  })});
  // The explicitly armed multiline editor is prose-only. Curated smart
  // rules operate on the same freshly typed two-word fragment, never a
  // neighboring/pre-existing word. Single-line/search stays minimal.
  const proseSettings=Object.freeze({mode:'smart',rules:Object.freeze({
    ...settings.rules,duplicates:true,grammar:true,punctuation:true,yo:true
  })});

  const letter=/^[A-Za-zА-Яа-яЁё]$/u;
  const fragment=/^[A-Za-zА-Яа-яЁё]+(?: [A-Za-zА-Яа-яЁё]+)? ?$/u;
  const commaFragment=/^[A-Za-zА-Яа-яЁё]+, [A-Za-zА-Яа-яЁё]+ $/u;
  const expansionFragment=/^[A-Za-zА-Яа-яЁё]+(?: [A-Za-zА-Яа-яЁё]+){0,2} $/u;
  const sensitive=/(?:password|passcode|passwd|secret|token|otp|pin|cvv|credit.?card|card.?number|verification|security.?code|one[\s_-]*time[\s_-]*code|парол|секрет|пин.?код|номер.?карт|код.?подтверж)/iu;
  // HTML autocomplete is a case-insensitive list of space-delimited tokens,
  // not a single field type; section/billing prefixes are routine.
  const personalAutocomplete=new Set(['username','name','given-name','additional-name','family-name',
    'nickname','email','impp','sex','bday','street-address','postal-code','country','country-name']);
  const sensitiveAutocomplete=value=>value.length>512||value.toLowerCase().trim().split(/\s+/u).some(t=>
    t==='one-time-code'||t==='current-password'||t==='new-password'||t.startsWith('cc-')||
    t.startsWith('transaction-')||personalAutocomplete.has(t)||t==='tel'||t.startsWith('tel-')||
    t.startsWith('address-')||t.startsWith('bday-')||t.startsWith('honorific-'));
  // Identifier and medical-record descriptors apply to every eligible text
  // surface, including textarea and contenteditable. Check attributes only:
  // do not search page text, neighboring input values or existing documents.
  const personalDescriptor=/(?:patient|medical[\s_-]*(?:record|note)|clinical[\s_-]*(?:record|note)|user[\s_-]*name|login|account[\s_-]*number|e[\s_-]*mail|phone|mobile|address|iban|passport|birth[\s_-]*date|пациент|медицинск[а-яё]*[\s_-]*(?:карт|запис)|клиническ[а-яё]*[\s_-]*запис|логин|почт[а-яё]*|телефон|адрес|паспорт|дата[\s_-]*рожд)/iu;
  const personalIdentifier=/(?:^|[\s_:.\/-])(?:фио|инн|снилс|ssn|tin|dob)(?=$|[\s_:.\/-])/iu;
  // Accessible labels can be the only indication that an otherwise generic
  // textarea is a personal/medical field. Inspect only the field's explicitly
  // associated label or aria-labelledby descriptor. Do not query arbitrary
  // page text, use innerText/textContent, follow further references, or read
  // another control's value. Unknown structure, large or unresolved labels
  // are refused, not treated as ordinary prose.
  const labelPersonal=/(?:full[\s_-]*name|first[\s_-]*name|last[\s_-]*name|given[\s_-]*name|family[\s_-]*name|surname|date[\s_-]*of[\s_-]*birth|personal[\s_-]*data|health[\s_-]*record|diagnosis|(?:^|[^\p{L}\p{N}])ф[.\s]*и[.\s]*о[.]?(?=$|[^\p{L}\p{N}])|фамили[яию]|отчеств|персональн[а-яё]*[\s_-]*данн|диагноз)/iu;
  // Technical editor surfaces are never prose, even if a model uses an
  // otherwise eligible hidden textarea to receive physical input.
  const technicalDescriptor=/(?:^|[\s_:.\/-])(?:code[\s_-]*editor|source[\s_-]*code|terminal|console|sql[\s_-]*query|редактор[\s_-]*кода|исходный[\s_-]*код|терминал|консоль)(?=$|[\s_:.\/-])/iu;
  const unsafeDescriptor=value=>value.length>512||sensitive.test(value)||personalDescriptor.test(value)||personalIdentifier.test(value)||labelPersonal.test(value)||technicalDescriptor.test(value);
  const inlineLabelTags=new Set(['SPAN','B','STRONG','I','EM','SMALL','ABBR','SUP','SUB','BR']);
  const rootLabelTags=new Set(['LABEL','LEGEND','SPAN','DIV','P','H1','H2','H3','H4','H5','H6','STRONG','B','EM','SMALL']);
  function labelDescriptor(root,selected){
    if(!(root instanceof HTMLElement)||root===selected||!rootLabelTags.has(root.tagName)||
       (root.contains(selected)&&root.tagName!=='LABEL'))return null;
    let budget=64,descriptor='';
    const stack=[root];
    while(stack.length){
      if(--budget<0)return null;
      const node=stack.pop();
      if(node===selected)continue; // a wrapping <label> may contain the selected control
      if(node.nodeType===Node.COMMENT_NODE)continue;
      if(node.nodeType===Node.TEXT_NODE){
        if(node.length+descriptor.length>512)return null;
        descriptor+=node.data;
        continue;
      }
      if(!(node instanceof HTMLElement)||node.isContentEditable||node.hasAttribute('contenteditable')||
         node.hasAttribute('aria-labelledby')||node.hasAttribute('aria-describedby')||node.hasAttribute('data-sensitive')||
         (node!==root&&!inlineLabelTags.has(node.tagName)))return null;
      for(const attr of ['id','name','aria-label','aria-description','title'])
        if(unsafeDescriptor(node.getAttribute(attr)||''))return null;
      if(node.tagName==='BR')descriptor+=' ';
      if(node.childNodes.length>budget||descriptor.length>512)return null;
      for(let i=node.childNodes.length-1;i>=0;i--)stack.push(node.childNodes[i]);
    }
    const normalized=descriptor.replace(/\s+/gu,' ').trim();
    const combined=[normalized,root.getAttribute('aria-label')?.trim(),root.getAttribute('aria-description')?.trim()].filter(Boolean).join(' ');
    return combined&&!unsafeDescriptor(combined)?combined:null;
  }
  function ordinaryAccessibleLabels(el){
    try{
      // Aggregate only explicit associated descriptors, with one shared
      // bound. A sensitive phrase may be split across label and description.
      let combined='';
      function append(descriptor){
        if(descriptor===null)return false;
        if(!descriptor)return true;
        combined+=(combined?' ':'')+descriptor;
        return !unsafeDescriptor(combined);
      }
      // The DOM labels collection resolves both for= and wrapping labels.
      if(el instanceof HTMLInputElement||el instanceof HTMLTextAreaElement){
        const labels=el.labels;
        if(!labels||labels.length>8)return false;
        for(const label of labels)
          if(!append(labelDescriptor(label,el)))return false;
      }
      // Explicit accessible descriptions can be the only indication of a
      // sensitive field. Only inspect the same bounded static descriptors,
      // never arbitrary page text, nested references or other control values.
      let depth=0,refs=0;
      for(let node=el;node&&node!==document.body;node=node.parentElement){
        if(++depth>48)return false;
        for(const name of ['aria-label','aria-description'])
          if(!append(node.getAttribute(name)?.trim()||''))return false;
        for(const name of ['aria-labelledby','aria-describedby']){
          if(!node.hasAttribute(name))continue;
          const value=node.getAttribute(name);
          if(!value||value.length>512)return false;
          const ids=value.trim().split(/\s+/u);
          if(!ids[0]||(refs+=ids.length)>8)return false;
          for(const id of ids){
            if(unsafeDescriptor(id)||!append(labelDescriptor(document.getElementById(id),el)))return false;
          }
        }
      }
      return true;
    }catch{return false;}
  }
  function sensitiveForm(form){
    if(!form)return false;
    if(!(form instanceof HTMLFormElement))return true;
    // Use the prototype getter: named controls can shadow form.elements.
    // This collection also covers controls associated via a form attribute.
    // Inspect descriptors only, never neighboring values or form content.
    try{
      const controls=Object.getOwnPropertyDescriptor(HTMLFormElement.prototype,'elements').get.call(form);
      if(!controls||controls.length>512)return true;
      for(const field of controls){
        if(field instanceof HTMLInputElement&&field.type==='password')return true;
        if(sensitiveAutocomplete(field.getAttribute('autocomplete')||''))return true;
      }
      return false;
    }catch{return true;}
  }
  // Explicit single-line opt-in. Unlike textarea, generic one-line fields
  // are common in authentication forms. Only explicit text/search types with
  // ordinary selectors and no autofill/combobox semantics are supported.
  const singleSensitive=/(?:user.?name|login|account|e.?mail|phone|mobile|address|iban|ssn|passport|birth|логин|почт|телефон|адрес|паспорт|снилс|инн|дата.?рожд)/iu;
  function singleline(el){
    if(!(el instanceof HTMLInputElement)||!['text','search'].includes(el.getAttribute('type')?.toLowerCase())||
       !['text','search'].includes(el.type))return false;
    const mode=(el.getAttribute('inputmode')||'').trim().toLowerCase();
    const auto=(el.getAttribute('autocomplete')||'').trim().toLowerCase();
    const role=(el.getAttribute('role')||'').trim().toLowerCase();
    if(!['','text','search'].includes(mode)||!['','off'].includes(auto)||
       !['','textbox','searchbox'].includes(role)||el.hasAttribute('list')||
       !['','none'].includes((el.getAttribute('aria-autocomplete')||'').toLowerCase()))return false;
    // A one-line text field in a form may be a login even if its own
    // descriptors are generic. Search forms need a positive search role.
    if(el.form&&(el.type!=='search'||el.form.getAttribute('role')!=='search'))return false;
    for(let a=el;a&&a!==document.body;a=a.parentElement){
      for(const attr of ['id','name','aria-label','placeholder','autocomplete'])
        if(singleSensitive.test(a.getAttribute(attr)||''))return false;
    }
    return true;
  }
  const valueField=el=>el instanceof HTMLTextAreaElement||singleline(el);
  let session=null;
  function plain(el){
    return el instanceof HTMLElement&&el.getAttribute('contenteditable')==='plaintext-only'&&el.isContentEditable&&
      !el.parentElement?.closest('[contenteditable]:not([contenteditable="false"])')&&
      el.childNodes.length<=1&&(!el.firstChild||el.firstChild.nodeType===Node.TEXT_NODE);
  }
  // Experimental Quill-compatible top-frame adapter: one explicitly selected,
  // initially blank ordinary paragraph, no formatted runs, links, lists or tables.
  function quillHost(el){
    return el instanceof HTMLDivElement&&el.classList.contains('ql-editor')&&
      el.parentElement?.classList.contains('ql-container')&&
      el.getAttribute('contenteditable')==='true'&&el.isContentEditable&&
      !el.parentElement?.closest('[contenteditable]:not([contenteditable="false"])');
  }
  // A deliberately narrow model-based composer, not generic contenteditable.
  // An ordinary multiline descriptor or known composer id is required in
  // addition to the editor class, explicit selected field and all other guards.
  function proseMirrorHost(el){
    return el instanceof HTMLDivElement&&el.classList.contains('ProseMirror')&&
      el.getAttribute('contenteditable')==='true'&&el.isContentEditable&&
      el.getAttribute('translate')==='no'&&
      ((el.id==='prompt-textarea'&&['','textbox'].includes(el.getAttribute('role')||''))||
       (el.getAttribute('role')==='textbox'&&el.getAttribute('aria-multiline')==='true'))&&
      !el.parentElement?.closest('[contenteditable]:not([contenteditable="false"])');
  }
  function hostType(el){return quillHost(el)?'quill':proseMirrorHost(el)?'prosemirror':null;}
  function richBlock(el,block){
    const kind=hostType(el);
    if(!kind||!(block instanceof HTMLParagraphElement)||block.parentElement!==el||
       block.attributes.length||block.childNodes.length>1)return false;
    const child=block.firstChild, style=getComputedStyle(block);
    return style.visibility==='visible'&&style.display!=='none'&&
      (!style.webkitTextSecurity||style.webkitTextSecurity==='none')&&
      (!child||child.nodeType===Node.TEXT_NODE||(child instanceof HTMLBRElement&&
        (kind==='quill'||(child.className==='ProseMirror-trailingBreak'&&child.attributes.length===1))));
  }
  function richStart(el){
    const sel=document.getSelection(),block=sel?.anchorNode;
    return sel?.rangeCount===1&&sel.isCollapsed&&sel.anchorOffset===0&&
      richBlock(el,block)&&(!block.firstChild||block.firstChild instanceof HTMLBRElement)?block:null;
  }
  function eligible(el) {
    if(!valueField(el)&&!plain(el)&&!hostType(el))return false;
    if(el.ownerDocument!==document||
       !el.isConnected||el.disabled||el.readOnly||el.inert||
       el.closest('[hidden],[inert],[aria-hidden="true"],[aria-disabled="true"],[aria-readonly="true"],[data-sensitive]')||
       el.getClientRects().length===0||
       window!==window.top||!/^https?:$/.test(location.protocol)) return false;
    if(el.closest('.CodeMirror,.cm-editor,.monaco-editor,.ace_editor,[role="code"]'))return false;
    const rect=el.getBoundingClientRect();
    // An invisible or tiny native input belonging to a model is not a
    // selected visible editor. No reading its current value or surrounding text.
    if(rect.width<8||rect.height<8)return false;
    const style=getComputedStyle(el);
    const inputMode=(el.getAttribute('inputmode')||'').trim().toLowerCase();
    if(!['','text','search'].includes(inputMode)||style.visibility!=='visible'||style.display==='none'||style.opacity==='0'||
       style.webkitTextSecurity&&style.webkitTextSecurity!=='none')return false;
    // Inspect descriptors of the field and its containers, not neighboring values.
    for(let ancestor=el;ancestor&&ancestor!==document.body;ancestor=ancestor.parentElement){
      if(sensitiveAutocomplete(ancestor.getAttribute('autocomplete')||''))return false;
      for(const attr of ['id','name','autocomplete','aria-label','aria-description','placeholder','title']){
        const descriptor=ancestor.getAttribute(attr)||'';
        if(unsafeDescriptor(descriptor))return false;
      }
    }
    if(!ordinaryAccessibleLabels(el)||sensitiveForm(el.form||el.closest('form')))return false;
    return true;
  }
  function focused(s){return session===s&&location.href===s.pageUrl&&document.activeElement===s.el&&document.visibilityState==='visible'&&eligible(s.el)&&(!s.block||(hostType(s.el)===s.adapter&&richBlock(s.el,s.block)));}
  function reset(s){s.start=-1;s.buffer='';s.pending=null;s.undo=null;s.shift=null;s.lastShift=null;s.lineSafe=false;s.advance=null;s.initial=false;s.punct=null;s.rebound=false;}
  function stop(notify=true){
    if(session){const s=session;session=null;s.abort.abort();reset(s);}
    if(notify){try{chrome.runtime.sendMessage({type:'cybtype-disarmed'}).catch(()=>{});}catch{}}
    return 'off';
  }
  // A supported edit surface must consist of one direct text node or be empty.
  // In Quill, the surface is one initially blank paragraph, not the document.
  function view(s){
    const e=s.el;
    if(valueField(e)){
      return {start:e.selectionStart,end:e.selectionEnd,length:e.value.length,
        raw:(a,b)=>e.value.slice(a,b),slice:(a,b)=>e.value.slice(a,b)};
    }
    const root=s.block||e;
    if(s.block?!richBlock(e,root):!plain(e))return null;
    const node=root.firstChild?.nodeType===Node.TEXT_NODE?root.firstChild:null,sel=document.getSelection();
    if(s.node&&node!==s.node)return null;
    if(!sel||sel.rangeCount!==1||!sel.isCollapsed)return null;
    let pos;
    if(sel.anchorNode===node&&node&&sel.focusNode===node)pos=sel.anchorOffset;
    else if(sel.anchorNode===root&&sel.focusNode===root)pos=sel.anchorOffset===0?0:node?.length;
    else return null;
    if(pos===undefined||pos<0||pos>(node?.length||0))return null;
    // Chromium uses NBSP for a visual trailing space in editing hosts.
    const raw=(a,b)=>node?node.substringData(a,b-a):'';
    return {start:pos,end:pos,length:node?.length||0,node,raw,
      slice:(a,b)=>raw(a,b).replace(/\u00a0/g,' ')};
  }
  function exact(s,start,value){
    if(!focused(s)||start<0||value.length>MAX)return false;
    const v=view(s),end=start+value.length;
    return !!v&&v.start===end&&v.end===end&&v.length===end&&v.slice(start,end)===value;
  }
  function replace(s,start,before,after,rawAfter=null) {
    if(!after||after.length>MAX||!exact(s,start,before))return false;
    s.writing=true;
    try{
      const v=view(s);
      if(valueField(s.el)){
        if(s.el.maxLength>=0&&v.length-before.length+after.length>s.el.maxLength)return false;
        s.el.setRangeText(after,start,start+before.length,'end');
      }
      else{
        if(!v.node)return false;
        // Quill uses pre-wrap and its Delta retains NBSP as a different character.
        const output=s.block?after:(rawAfter??after.replace(/ $/,'\u00a0'));
        if(output.length!==after.length||output.replace(/\u00a0/g,' ')!==after)return false;
        // Edit only the owned text node; the tested editor's mutation
        // observer updates its document model. Never touch markup, other blocks or formatted runs.
        v.node.replaceData(start,before.length,output);
        document.getSelection().collapse(v.node,start+output.length);
      }
      if(!exact(s,start,after))return false;
      s.el.dispatchEvent(new InputEvent('input',{bubbles:true,inputType:'insertReplacementText',data:null,composed:true}));
      return exact(s,start,after);
    }catch{return false;}finally{s.writing=false;}
  }
  function adoptRichAdvance(s){
    const a=s.advance;
    if(!a||performance.now()>a.until||session!==s||document.activeElement!==s.el||
       document.visibilityState!=='visible'||!eligible(s.el)||hostType(s.el)!==s.adapter||
       !richBlock(s.el,a.previous))return false;
    const block=richStart(s.el);
    if(!block||block===a.previous||block.previousElementSibling!==a.previous)return false;
    reset(s);s.block=block;s.node=null;
    return true;
  }
  function adoptFirstModelNode(s,event){
    if(s.adapter!=='prosemirror'||s.rebound||s.start!==0||s.buffer.length!==1||
       !s.initial||s.pending||s.undo||!s.node||!event.isTrusted||event.isComposing||
       event.inputType!=='insertText'||(!letter.test(event.data||'')&&event.data!==' '))return;
    if(!focused(s))return;
    const node=s.block.firstChild,sel=document.getSelection();
    // ProseMirror can replace its initial text node while adopting the
    // FIRST trusted character into its model, including a one-letter word
    // followed by a physical Space. Never rebind an edited word,
    // a prior correction, a populated paragraph, or an undo transaction.
    if(!node||node===s.node||node.nodeType!==Node.TEXT_NODE||
       s.block.childNodes.length!==1||node.data!==s.buffer||
       !sel||sel.rangeCount!==1||!sel.isCollapsed)return;
    const end=(sel.anchorNode===node&&sel.focusNode===node&&sel.anchorOffset===1)||
      (sel.anchorNode===s.block&&sel.focusNode===s.block&&sel.anchorOffset===1);
    if(!end)return;
    s.node=node;s.rebound=true;
  }
  function before(s,event){
    if(s.advance){
      if(event.isTrusted&&!event.isComposing&&['insertLineBreak','insertParagraph'].includes(event.inputType))return;
      if(!adoptRichAdvance(s)){stop();return;}
    }
    if(!focused(s)){stop();return;}
    if(s.writing)return;
    adoptFirstModelNode(s,event);
    const v=view(s),c=event.data,pos=v?.start;
    s.pending=null;s.undo=null;s.shift=null;s.lastShift=null;
    if(!v||!event.isTrusted||event.isComposing||pos!==v.end||pos!==v.length||pos<0){reset(s);return;}
    // Recognize a sentence break only from trusted characters appended to
    // this same bounded, verified prose buffer. The punctuation and its space
    // are not rewritten. A period without Space (domain/abbreviation) fails
    // closed; search and single-line controls never get sentence behavior.
    const prose=!(s.el instanceof HTMLInputElement);
    if(s.punct){
      if(prose&&event.isTrusted&&event.inputType==='insertText'&&c===' '&&exact(s,s.punct.start,s.punct.text)){
        s.pending={sentence:true,start:s.punct.start,next:s.punct.text+' ',c};return;
      }
      reset(s);return;
    }
    if(prose&&s.lineSafe&&event.inputType==='insertText'&&typeof c==='string'&&/^[.!?]$/.test(c)
       &&s.start>=0&&s.buffer&&!s.buffer.endsWith(' ')&&s.buffer.length<MAX-1&&exact(s,s.start,s.buffer)){
      const last=s.buffer.split(' ').pop();
      if(last.length>=3&&engine.proseWord(last,s.activeSettings)){
        s.pending={punct:true,start:s.start,next:s.buffer+c,c};return;
      }
    }
    // An unsupported edit (digits, code punctuation, paste, navigation,
    // etc.) makes the line uncertain until its next observed newline.
    if(event.inputType==='insertLineBreak'||event.inputType==='insertParagraph'){
      reset(s);if(s.el instanceof HTMLTextAreaElement)s.pending={newline:true,at:pos};else stop();return;
    }
    if(event.inputType!=='insertText'||typeof c!=='string'||(!letter.test(c)&&c!==' ')){
      reset(s);return;
    }
    if(!s.lineSafe){
      if(pos!==0&&v.slice(pos-1,pos)!=='\n')return;
      s.lineSafe=true;s.initial=prose;
    }
    if(s.start<0||pos!==s.start+s.buffer.length||s.buffer.length>=MAX||
       (s.buffer&&v.slice(s.start,pos)!==s.buffer)){
      if(s.start>=0){reset(s);return;}
    }
    // Never derive a word by reading existing text. Start only at a boundary
    // and capture only trusted characters typed into this armed field.
    if(s.start<0){
      if(c===' '||pos>0&&!/\s/u.test(v.slice(pos-1,pos)))return;
      s.start=pos;
    }
    if(c===' '&&(!s.buffer||s.buffer.endsWith(' '))){reset(s);return;}
    if(letter.test(c)&&s.buffer.endsWith(' ')&&s.buffer.trimEnd().includes(' ')){
      const cut=s.buffer.indexOf(' ')+1;
      s.start+=cut;s.buffer=s.buffer.slice(cut);s.initial=false;
    }
    const next=s.buffer+c;
    if(next.length>MAX||!fragment.test(next)){reset(s);return;}
    s.pending={start:s.start,next,c};
  }
  function input(s,event){
    if(s.writing)return;
    if(s.advance){
      if(event.isTrusted&&!event.isComposing&&['insertLineBreak','insertParagraph'].includes(event.inputType)){
        adoptRichAdvance(s);return;
      }
      stop();return;
    }
    if(!focused(s)){stop();return;}
    const p=s.pending;s.pending=null;
    if(p?.newline){
      reset(s);
      if(event.isTrusted&&!event.isComposing&&['insertLineBreak','insertParagraph'].includes(event.inputType)&&exact(s,p.at,'\n')){s.lineSafe=true;s.initial=true;}
      return;
    }
    if(!p||!event.isTrusted||event.isComposing||event.inputType!=='insertText'||event.data!==p.c||
       !exact(s,p.start,p.next)){reset(s);return;}
    if(p.punct){s.punct={start:p.start,text:p.next};return;}
    if(p.sentence){
      // A one-word sentence has no earlier Space at which to capitalize.
      // Only after the observed punctuation + Space is the prose boundary
      // confirmed. Preserve the punctuation byte-for-byte and own exact undo.
      const m=s.initial?p.next.match(/^([A-Za-zА-Яа-яЁё]+)([.!?] )$/u):null;
      let u=null;
      if(m&&engine.proseWord(m[1],s.activeSettings)){
        const cap=m[1][0].toUpperCase()+m[1].slice(1)+m[2];
        const rawBefore=view(s)?.raw(p.start,p.start+p.next.length);
        if(cap!==p.next&&replace(s,p.start,p.next,cap))
          u={start:p.start,before:p.next,after:cap,rawBefore,until:performance.now()+UNDO_MS};
      }
      reset(s);s.lineSafe=true;s.initial=true;s.undo=u;return;
    }
    if(!valueField(s.el)&&!s.node)s.node=view(s)?.node;
    s.buffer=p.next;
    if(p.c!==' ')return;
    // Once an explicit technical first token is observed in fresh prose,
    // retire the whole line until a new observed newline/activation.
    // No command or argument is logged or reconstructed.
    if(s.initial&&engine.technicalPrefix(p.next.trimEnd())){reset(s);return;}
    // Do not treat a shifted two-word buffer as the start of a sentence.
    // Avoid capitalizing ambiguous code keywords on the first Space.
    const prose=!(s.el instanceof HTMLInputElement);
    const activeSettings=s.activeSettings;
    const greetingStart=s.initial&&prose;
    const ordinary=engine.correctContextualTail(p.next,activeSettings,greetingStart);
    const candidate=ordinary.text.trim().split(' ')[0];
    const allowCaps=s.initial&&prose&&engine.proseWord(candidate,activeSettings);
    const corrected=allowCaps?engine.correctContextualTail(p.next,s.capitalsSettings,greetingStart):ordinary;
    if(corrected.text===p.next)return;
    const comma=prose&&commaFragment.test(corrected.text)&&
      corrected.changes.filter(x=>x.rule==='punctuation').length===1;
    const expanded=prose&&expansionFragment.test(corrected.text)&&
      corrected.changes.length===1&&corrected.changes[0].rule==='abbreviations';
    const allowed=prose?(activeSettings.mode==='smart'?['layout','typo','join','capitals','duplicates','grammar','yo','punctuation','abbreviations']:['layout','typo','join','capitals','abbreviations']):['layout','typo','join'];
    if((!fragment.test(corrected.text)&&!comma&&!expanded)||corrected.text.length>MAX||
       !corrected.changes.length||!corrected.changes.every(x=>allowed.includes(x.rule))||
       (corrected.changes.some(x=>x.rule==='punctuation')&&!comma)||
       (corrected.changes.some(x=>x.rule==='abbreviations')&&!expanded)){
      reset(s);return;
    }
    const rawBefore=view(s)?.raw(p.start,p.start+p.next.length);
    if(replace(s,p.start,p.next,corrected.text)){
      s.buffer=corrected.text;
      // Retire the verified comma and left word from the active fragment.
      // Keep exactly the prior owned transaction for immediate undo. Future
      // typing may extend only the right word, never scan behind the comma.
      if(comma){
        const cut=corrected.text.indexOf(', ')+2;
        s.start=p.start+cut;s.buffer=corrected.text.slice(cut);s.initial=false;
      }
      // A user-defined expansion is not a physically observed sequence.
      // Retire it completely from the active proof; the next physical word
      // starts at the confirmed caret. Immediate undo still owns exact text.
      if(expanded){s.start=-1;s.buffer='';s.initial=false;s.lineSafe=true;}
      s.undo={start:p.start,before:p.next,after:corrected.text,rawBefore,until:performance.now()+UNDO_MS};
    }else reset(s);
  }
  function undo(s){
    const u=s.undo;reset(s);
    return !!u&&performance.now()<=u.until&&replace(s,u.start,u.after,u.before,u.rawBefore);
  }
  function keydown(s,e){
    if(s.advance&&!adoptRichAdvance(s)){stop();return;}
    if(!focused(s)){stop();return;}
    if(!e.isTrusted||e.isComposing){reset(s);return;}
    if(s.block&&e.key==='Enter'&&!e.repeat&&!e.ctrlKey&&!e.metaKey&&!e.altKey&&!e.shiftKey){
      const v=view(s),previous=s.block;
      if(!v||v.start!==v.end||v.end!==v.length){stop();return;}
      // A model-based editor can handle Enter in its own keyboard binding, before a DOM
      // beforeinput/input event occurs. No mutation by CybType here; the
      // following trusted edit must prove the new adjacent blank block.
      reset(s);s.advance={previous,until:performance.now()+10000};return;
    }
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
    if(s.advance)return;
    if(!focused(s)){stop();return;}
    if(!e.isTrusted||e.isComposing||e.key!=='Shift')return;
    const now=performance.now(),press=s.shift;s.shift=null;
    if(!press||press.code!==e.code||e.ctrlKey||e.altKey||e.metaKey||e.shiftKey||
       now-press.at>250||!s.undo){s.lastShift=null;return;}
    const last=s.lastShift;
    if(last&&last.code===press.code&&press.at-last.at<=450){undo(s);return;}
    s.lastShift={code:press.code,at:now};
  }
  function toggle(preferences){
    if(session)return stop(false);
    const config=preferences===undefined?null:globalThis.CybTypePreferences?.normalize(preferences);
    if(!config||config.mode==='off')return 'paused';
    const el=document.activeElement;
    if(!engine||!eligible(el))return 'denied';
    const adapter=hostType(el),block=adapter?richStart(el):null;
    if(adapter&&!block)return 'denied';
    const prose=!(el instanceof HTMLInputElement),base=prose&&config.mode==='smart'?proseSettings:settings;
    const activeSettings={...base,words:config.words,exceptions:config.exceptions,
      shortcuts:prose?Object.fromEntries(config.shortcuts):{},
      rules:{...base.rules,abbreviations:prose}};
    const capitalsSettings={...activeSettings,rules:{...activeSettings.rules,capitals:true}};
    const s={el,block,adapter,pageUrl:location.href,abort:new AbortController(),writing:false,
      activeSettings,capitalsSettings,node:valueField(el)||block?null:el.firstChild};session=s;reset(s);
    const on=(target,type,fn)=>target.addEventListener(type,fn,{signal:s.abort.signal,capture:true});
    on(el,'beforeinput',e=>before(s,e));on(el,'input',e=>input(s,e));
    on(el,'keydown',e=>keydown(s,e));on(el,'keyup',e=>keyup(s,e));
    on(el,'compositionstart',()=>reset(s));on(el,'compositionend',()=>reset(s));
    on(el,'pointerdown',()=>reset(s));on(el,'blur',()=>stop());
    on(document,'visibilitychange',()=>{if(document.visibilityState!=='visible')stop();});
    on(window,'pagehide',()=>stop());
    on(window,'popstate',()=>{if(location.href!==s.pageUrl)stop();});
    on(window,'hashchange',()=>{if(location.href!==s.pageUrl)stop();});
    return 'on';
  }
  globalThis.CybTypeBrowserPreview=Object.freeze({version:chrome.runtime.getManifest().version,toggle});
  return 'ready';
})();
