(function(root){
"use strict";
const RULES=[
["layout","Автоматическое исправление раскладки","ghbdtn → привет; только при совпадении с небольшим словарём"],
["typo","Опечатки","превет → привет; ограниченный список надёжных замен"],
["join","Лишние пробелы","здра вствуйте → здравствуйте, если результат известен словарю"],
["capitals","Начало предложения и две заглавные","ПРивет → Привет; заглавная в начале предложения"],
["names","Имена и города","саша → Саша, в москве → в Москве (ограниченный список)"],
["punctuation","Запятые","я знаю что → я знаю, что; только явные контексты"],
["grammar","Грамматические шаблоны","он приехала → он приехал; ихний → их"],
["yo","Буква ё","еще → ещё, зеленый → зелёный"],
["duplicates","Повтор служебных слов","в в магазин → в магазин"],
["abbreviations","Сокращения","Ваши собственные фразы и замены"]
];
const RULE_LABEL=Object.fromEntries(RULES.map(r=>[r[0],r[1]]));
RULE_LABEL.manual="Ручная смена раскладки";RULE_LABEL.completion="Дополнение слова";
const ONLY_WORD=/^[A-Za-zА-Яа-яЁё]+$/u;
const STORAGE="cybtype-settings-v1";
// Browser and offline editor use one identical bounded JSON format. Node
// unit tests load the same pure module; it has no storage or browser access.
if(typeof module==="object"&&module.exports&&!root.CybTypePreferences)require("./browser-preferences.js");
const portable=root.CybTypePreferences;
const editorEngine=typeof module==="object"&&module.exports?require("./engine.js"):root.CybTypeEngine;

function legacyWord(x){return typeof x==="string"&&x.length>0&&x.length<=60&&ONLY_WORD.test(x)}
function validWord(x){return typeof x==="string"&&x.length<=40&&(/^[A-Za-z]+$/.test(x)||/^[А-Яа-яЁё]+$/u.test(x))}
function validShortcut(k,v){return validWord(k)&&k.length<=32&&typeof v==="string"&&v.trim().length>0&&v.length<=79&&!/[\x00-\x1f\x7f-\x9f]/.test(v)&&!["constructor","prototype"].includes(k.toLowerCase())}
function activePersonal(settings) {
 return {...settings,
  exceptions:settings.exceptions.filter(validWord),
  words:settings.words.filter(validWord),
  shortcuts:Object.fromEntries(Object.entries(settings.shortcuts).filter(([k,v])=>validShortcut(k,v)))
 }
}
function sanitizeSettings(value){
 const raw=value&&typeof value==="object"?value:{},r=raw.rules||{};
 const rules=Object.fromEntries(RULES.map(([key])=>[key,r[key]!==false]));
 function list(v){return [...new Set((Array.isArray(v)?v:[]).filter(legacyWord).slice(0,500).map(x=>x.toLowerCase()))]}
 let shortcuts=Object.create(null);
 if(raw.shortcuts&&typeof raw.shortcuts==="object"&&!Array.isArray(raw.shortcuts)){
  for(const [k,v] of Object.entries(raw.shortcuts).slice(0,300))if(legacyWord(k)&&k.length<=32&&typeof v==="string"&&v.trim()&&v.length<=120&&!/[\r\n]/.test(v)&&k!=="constructor"&&k!=="prototype"){shortcuts[k.toLowerCase()]=v}
 }
 return {mode:["smart","lite","off"].includes(raw.mode)?raw.mode:"smart",rules,exceptions:list(raw.exceptions),words:list(raw.words),shortcuts,completion:raw.completion!==false,logEnabled:raw.logEnabled===true}
}
function exportBrowserDictionary(settings){
 if(!portable)return null;
 return portable.encodeBackup({mode:settings.mode,exceptions:settings.exceptions,words:settings.words,shortcuts:Object.entries(settings.shortcuts)});
}
const NATIVE_BACKUP_BYTES=64*1024;
function parseNativeDictionary(text){
 if(typeof text!=="string"||text.length>NATIVE_BACKUP_BYTES||new TextEncoder().encode(text).length>NATIVE_BACKUP_BYTES)return null;
 const words=new Set(),exceptions=new Set(),shortcuts=new Map();
 for(const raw of text.replace(/^\ufeff/u,"").split(/\n/u)){
  const line=raw.trim();
  if(!line||line.startsWith("#"))continue;
  if(line.length>256||/[\x00-\x1f\x7f-\x9f]/u.test(line))return null;
  const fields=line.split("|").map(p=>p.trim()),tag=fields[0];
  if((tag==="word"||tag==="слово"||tag==="exception"||tag==="запрет")&&fields.length===2){
   if(!validWord(fields[1]))return null;
   const target=tag==="word"||tag==="слово"?words:exceptions;
   target.add(fields[1].toLowerCase());if(target.size>512)return null;
  }else if((tag==="shortcut"||tag==="сокращение")&&fields.length===3){
   const key=fields[1].toLowerCase(),value=fields[2];
   if(!validShortcut(key,value)||shortcuts.has(key)&&shortcuts.get(key)!==value)return null;
   shortcuts.set(key,value);if(shortcuts.size>512)return null;
  }else return null;
 }
 return {words:[...words],exceptions:[...exceptions],shortcuts:[...shortcuts]};
}
function exportNativeDictionary(settings){
 if(settings.words.length>512||settings.exceptions.length>512||Object.keys(settings.shortcuts).length>512||
    !settings.words.every(validWord)||!settings.exceptions.every(validWord)||
    !Object.entries(settings.shortcuts).every(([key,value])=>validShortcut(key,value)&&!value.includes("|")))return null;
 const rows=["# CybType explicit personal dictionary",
  ...settings.words.map(word=>"word | "+word),...settings.exceptions.map(word=>"exception | "+word),
  ...Object.entries(settings.shortcuts).map(([key,value])=>"shortcut | "+key+" | "+value)];
 const text=rows.join("\n")+"\n";
 const parsed=parseNativeDictionary(text);
 return parsed&&JSON.stringify(parsed.words)===JSON.stringify(settings.words)&&
     JSON.stringify(parsed.exceptions)===JSON.stringify(settings.exceptions)&&
     JSON.stringify(parsed.shortcuts)===JSON.stringify(Object.entries(settings.shortcuts))?text:null;
}
function mergeValidatedDictionary(settings,incoming){
 if(!incoming)return {error:"format"};
 const exceptions=[...new Set([...settings.exceptions,...incoming.exceptions])];
 const words=[...new Set([...settings.words,...incoming.words])];
 const shortcuts=Object.assign(Object.create(null),settings.shortcuts);
 for(const [key,value] of incoming.shortcuts){
  if(Object.hasOwn(shortcuts,key)&&shortcuts[key]!==value)return {error:"conflict"};
  shortcuts[key]=value;
 }
 if(exceptions.length>500||words.length>500||Object.keys(shortcuts).length>300)return {error:"limit"};
 return {settings:{...settings,exceptions,words,shortcuts},
  added:exceptions.length-settings.exceptions.length+words.length-settings.words.length+Object.keys(shortcuts).length-Object.keys(settings.shortcuts).length};
}
function mergeBrowserDictionary(settings,prefs){return mergeValidatedDictionary(settings,portable&&prefs?portable.normalize(prefs):null)}
function mergeNativeDictionary(settings,text){return mergeValidatedDictionary(settings,parseNativeDictionary(text))}
function makeTransaction(before,after,caret){
 let left=0,right=0;while(left<before.length&&left<after.length&&before[left]===after[left])left++;
 while(right<before.length-left&&right<after.length-left&&before[before.length-1-right]===after[after.length-1-right])right++;
 return {left:before.slice(0,left),right:before.slice(before.length-right),from:before.slice(left,before.length-right),to:after.slice(left,after.length-right),caret}
}
function reverseTransaction(current,caret,tx){
 if(!tx||!current.startsWith(tx.left+tx.to+tx.right))return null;
 const start=tx.left.length,stop=start+tx.to.length,after=tx.left+tx.from+current.slice(stop);
 let newCaret=caret;
 if(caret>=stop)newCaret=caret+tx.from.length-tx.to.length;
 else if(caret>start)newCaret=start+tx.from.length;
 return {text:after,caret:Math.max(0,Math.min(after.length,newCaret))}
}
function applyAtCaret(text,caret,engine,settings){
 if(caret<0||caret>text.length||settings?.mode==="off"||/^[A-Za-zА-Яа-яЁё0-9_]/u.test(text.slice(caret)))return {text,caret,changes:[]};
 // The own editor may verify the entire local line, unlike a generic adapter.
 return engine.correctEditorTail(text,caret,settings);
}
function completionOptions(text,caret,engine,settings){
 const context=engine.editorSuggestions(text,caret,settings);
 if(!context)return null;
 const words=context.words.filter(validWord).slice(0,6);
 return words.length?{...context,words}:null;
}
function applyCompletion(text,caret,shown,word,engine,settings){
 if(!shown||!shown.words.includes(word))return null;
 const current=completionOptions(text,caret,engine,settings);
 if(!current||current.caret!==shown.caret||current.start!==shown.start||
    current.prefix!==shown.prefix||!current.words.includes(word))return null;
 const delimiter=caret===text.length?" ":"";
 const next=text.slice(0,current.start)+word+delimiter+text.slice(caret);
 if(next.length>50000)return null;
 const advance=delimiter.length||(text[caret]===" "?1:0);
 return {text:next,caret:current.start+word.length+advance,
   changes:[{before:current.prefix,after:word,rule:"completion"}]};
}
function manualRange(text,start,end){
 if(!Number.isInteger(start)||!Number.isInteger(end)||start<0||end<start||end>text.length||text.length>50000)return null;
 // An explicit selection is intentional, including punctuation. Without a
 // selection, accept only an entire same-alphabet word and never a token's
 // URL/email/path/syntax suffix or an unfinished word under the caret.
 if(start!==end)return {start,end};
 const range=editorEngine?.editorTokenRange?.(text,start,true);
 if(!range||!validWord(text.slice(range.start,range.end))||(range.end===start&&start<text.length&&!/\s/u.test(text[start])))return null;
 return range;
}
function journalPair(change){
 // Metadata only: no heuristic can identify every secret in ordinary letters.
 // Before/after strings are intentionally excluded even from explicit exports.
 return {masked:true}
}
const api={sanitizeSettings,validWord,validShortcut,activePersonal,exportBrowserDictionary,mergeBrowserDictionary,exportNativeDictionary,parseNativeDictionary,mergeNativeDictionary,makeTransaction,reverseTransaction,applyAtCaret,completionOptions,applyCompletion,manualRange,journalPair};
if(typeof module==="object"&&module.exports)module.exports=api;
root.CybTypeApp=api;
if(!root.document)return;
const doc=root.document,$=id=>doc.getElementById(id),engine=editorEngine;
const E=(tag,cls,text)=>{const n=doc.createElement(tag);if(cls)n.className=cls;if(text!==undefined)n.textContent=text;return n};
// Appearance is a separate, enum-only local setting; it never includes typed text.
const THEME_STORAGE="cybtype-theme-v1",themeValues=["light","dark","system"];
const systemTheme=typeof root.matchMedia==="function"?root.matchMedia("(prefers-color-scheme: dark)"):null;
let appearance="system";
try{const saved=root.localStorage.getItem(THEME_STORAGE);if(themeValues.includes(saved))appearance=saved}catch{}
function applyAppearance(){
 const dark=appearance==="dark"||(appearance==="system"&&systemTheme?.matches);
 doc.documentElement.dataset.theme=dark?"dark":"light";
 doc.documentElement.dataset.themePreference=appearance;
 doc.querySelectorAll("[data-theme-pref]").forEach(b=>b.setAttribute("aria-pressed",String(b.dataset.themePref===appearance)));
}
doc.querySelectorAll("[data-theme-pref]").forEach(b=>b.addEventListener("click",()=>{
 if(!themeValues.includes(b.dataset.themePref))return;
 appearance=b.dataset.themePref;
 try{root.localStorage.setItem(THEME_STORAGE,appearance)}catch{}
 applyAppearance();
}));
if(systemTheme?.addEventListener)systemTheme.addEventListener("change",()=>{if(appearance==="system")applyAppearance()});
else if(systemTheme?.addListener)systemTheme.addListener(()=>{if(appearance==="system")applyAppearance()});
applyAppearance();

let settings=sanitizeSettings({});
try{settings=sanitizeSettings(JSON.parse(root.localStorage.getItem(STORAGE)||"{}"))}catch{}
let paused=false,transaction=null,journal=[],suggestions=[],shownCompletion=null,composing=false,shiftStart=null,shiftSolo=false,lastShift=0,skipOnce=null;
let trainer=null;
const ed=$("editor");
function effective(){return activePersonal({...settings,mode:paused?"off":settings.mode})}
function save(){try{root.localStorage.setItem(STORAGE,JSON.stringify(settings))}catch{}}
function feedback(s){$("editor-feedback").textContent=s}
function markMode(){
 const m=effective().mode, name={smart:"Умный режим",lite:"Экономичный",off:"Выключен"}[m];
 $("mode-pill").textContent=(m==="off"?"○ ":"● ")+name;
 $("mode-pill").dataset.mode=m;
 $("pause").textContent=paused?"Возобновить":"Пауза";$("pause").setAttribute("aria-pressed",String(paused));
 doc.querySelectorAll('input[name="mode"]').forEach(n=>n.checked=n.value===settings.mode);
 doc.body.classList.toggle("lite-mode",m==="lite");
 syncSelectionButton();
}
function syncSelectionButton(){
 $("check-selection").disabled=effective().mode==="off"||composing||ed.selectionStart===ed.selectionEnd;
}
function stats(){
 syncSelectionButton();
 const metrics=engine?.editorMetrics?.(ed.value,ed.selectionStart);
 if(!metrics){$("text-stats").textContent="—";$("layout-indicator").textContent="RU / EN";return;}
 $("text-stats").textContent=metrics.words+" слов · "+metrics.characters+" символов";
 $("layout-indicator").textContent=metrics.layout==="ru"?"RU • текст":metrics.layout==="en"?"EN • текст":"RU / EN";
}
function updateSuggestions(){
 suggestions=[];shownCompletion=null;const box=$("suggestions");box.replaceChildren();
 if(!settings.completion||effective().mode==="off"||!engine||ed.selectionStart!==ed.selectionEnd||composing)return;
 shownCompletion=completionOptions(ed.value,ed.selectionStart,engine,effective());
 if(!shownCompletion)return;
 suggestions=shownCompletion.words;
 for(const word of suggestions){
  const btn=E("button","suggest",word);btn.type="button";btn.addEventListener("mousedown",e=>e.preventDefault());btn.addEventListener("click",()=>completeWord(word));box.append(btn)
 }
}
function record(changes){
 if(!settings.logEnabled||paused||!Array.isArray(changes))return;
 for(const ch of changes.slice(-100)){
  const rule=Object.hasOwn(RULE_LABEL,ch.rule)?ch.rule:"unknown";
  const item={rule,time:new Date().toISOString()};
  journal.unshift(item);
 }
 journal=journal.slice(0,100);renderJournal();
}
function setCorrected(before,result,caret,oldCaret){
 if(!result||typeof result.text!=="string"||result.text===before||result.text.length>50000)return false;
 transaction=makeTransaction(before,result.text,oldCaret);
 ed.value=result.text;ed.setSelectionRange(Math.min(caret,result.text.length),Math.min(caret,result.text.length));
 $("undo").disabled=false;
 record(result.changes);
 const last=result.changes?.at(-1);
 $("last-preview").replaceChildren(E("small","muted",RULE_LABEL[last?.rule]||"Исправление"),E("div","","Изменение выполнено (текст скрыт)"));
 feedback("Исправлено: "+(result.changes?.length||1));stats();updateSuggestions();
 return true
}
function undo(){
 const r=reverseTransaction(ed.value,ed.selectionStart,transaction);
 if(!r){feedback("Последний фрагмент уже изменён. Отмена недоступна.");transaction=null;$("undo").disabled=true;return}
 // Suppress immediately repeating the same undo on the same restored prefix.
 skipOnce=r.text.slice(0,r.caret);
 ed.value=r.text;ed.setSelectionRange(r.caret,r.caret);transaction=null;$("undo").disabled=true;
 $("last-preview").textContent="Последняя правка отменена";
 feedback("Последнее исправление отменено");stats();updateSuggestions();ed.focus();
}
function completeWord(word){
 if(!settings.completion||composing||ed.selectionStart!==ed.selectionEnd)return false;
 const before=ed.value,c=ed.selectionStart;
 const result=applyCompletion(before,c,shownCompletion,word,engine,effective());
 if(!result||!setCorrected(before,result,result.caret,c))return false;
 ed.focus();return true;
}
function doInput(e){
 if(!engine||composing||e?.isComposing){stats();return}
 const value=ed.value,c=ed.selectionStart;
 // Never automatically rewrite pasted/dropped text, selected text or IME composition.
 if(e?.inputType==="insertText"&&typeof e.data==="string"&&/[\s!?.,;:»”")']$/u.test(e.data)&&ed.selectionStart===ed.selectionEnd){
  if(skipOnce&&value.slice(0,c).startsWith(skipOnce)&&/^[\s!?.,;:»”"')]*$/u.test(value.slice(skipOnce.length,c))){skipOnce=null;stats();updateSuggestions();return}
  skipOnce=null;
  try{const r=applyAtCaret(value,c,engine,effective());if(setCorrected(value,r,r.caret,c))return}catch{feedback("Помощник недоступен. Текст сохранён в поле.")}
 }else if(e?.inputType!=="insertText"){skipOnce=null}
 stats();updateSuggestions()
}
function checkAll(){
 if(effective().mode==="off"){feedback("Включите помощник для проверки.");return}
 try{const before=ed.value,r=engine.correctText(before,effective());if(!setCorrected(before,r,r.text.length,ed.selectionStart))feedback("Поддерживаемые правила не нашли изменений.")}catch{feedback("Не удалось проверить текст.")}
 ed.focus()
}
function checkSelection(){
 if(effective().mode==="off"||composing){feedback("Включите помощник для проверки выделения.");return}
 const before=ed.value,start=ed.selectionStart,end=ed.selectionEnd;
 if(start===end){feedback("Выделите фрагмент для проверки.");return}
 try{
  const result=engine.correctSelection(before,start,end,effective());
  // Guard the explicit range again before applying the same local transaction.
  if(ed.value!==before||ed.selectionStart!==start||ed.selectionEnd!==end)return;
  const newEnd=end+result.text.length-before.length;
  if(setCorrected(before,result,newEnd,start)){
   ed.focus();ed.setSelectionRange(start,newEnd);stats();updateSuggestions();
  }else feedback("В выделении нет поддерживаемых изменений.");
 }catch{feedback("Не удалось проверить выделенный текст.")}
}
function manual(target){
 if(composing)return;
 const v=ed.value,old=ed.selectionStart,selected=old!==ed.selectionEnd;
 const range=manualRange(v,old,ed.selectionEnd);
 if(!range){feedback("Выделите фрагмент или целое слово перед курсором.");return}
 const {start,end}=range,from=v.slice(start,end),to=engine.convertLayout(from,target);
 if(from!==to)setCorrected(v,{text:v.slice(0,start)+to+v.slice(end),changes:[{before:from,after:to,rule:"manual"}]},selected?start+to.length:old+to.length-from.length,old);else feedback("Раскладка уже совпадает.");ed.focus()
}
function download(name,content,type){
 const url=URL.createObjectURL(new Blob([content],{type})),a=E("a");a.href=url;a.download=name;doc.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1200)
}
function renderJournal(){
 const box=$("journal-list");box.replaceChildren();
 $("export-log").disabled=!journal.length;$("clear-log").disabled=!journal.length;
 if(!journal.length){box.append(E("p","muted","Журнал пуст."));return}
 for(const item of journal){
  const row=E("div","journal-row"),content=E("div");
  content.append(E("small","",new Date(item.time).toLocaleTimeString("ru-RU")+" · "+(RULE_LABEL[item.rule]||"Исправление")));
  content.append(E("span","","Только категория; текст не записан"));
  row.append(content);
  box.append(row)
 }
}
function renderRules(){
 const list=$("rule-list");list.replaceChildren();
 for(const [key,title,desc] of RULES){
  const label=E("label","setting-row"),body=E("span"),input=E("input","switch");input.type="checkbox";input.checked=settings.rules[key];input.dataset.rule=key;
  body.append(E("b","",title),E("small","",desc));label.append(body,input);list.append(label);
  input.addEventListener("change",()=>{settings.rules[key]=input.checked;save();updateSuggestions()})
 }
 $("completion").checked=settings.completion;
 $("log-enabled").checked=settings.logEnabled;
}
function renderDictionary(){
 function tokens(id,arr,key){
  const box=$(id);box.replaceChildren();
  if(!arr.length)box.append(E("span","muted","Пока пусто"));
  for(const val of arr){const p=E("span","token",val+(validWord(val)?"":" (неактивно: добавьте заново)")),b=E("button","","×");b.type="button";b.setAttribute("aria-label","Удалить "+val);b.addEventListener("click",()=>{settings[key]=settings[key].filter(x=>x!==val);save();renderDictionary();updateSuggestions()});p.append(b);box.append(p)}
 }
 tokens("exceptions-list",settings.exceptions,"exceptions");tokens("words-list",settings.words,"words");
 const box=$("shortcut-list");box.replaceChildren();
 if(!Object.keys(settings.shortcuts).length)box.append(E("p","muted","Пока нет сокращений."));
 for(const [k,v] of Object.entries(settings.shortcuts)){
  const row=E("div","shortcut-row"),inner=E("div");inner.append(E("b","",k),E("small","",v));if(!validShortcut(k,v))inner.append(E("small","muted","Неактивно: сохраните заново с допустимой длиной и символами."));
  const b=E("button","delete-entry","Удалить");b.type="button";b.setAttribute("aria-label","Удалить сокращение "+k);b.addEventListener("click",()=>{delete settings.shortcuts[k];save();renderDictionary()});row.append(inner,b);box.append(row)
 }
}
function addWord(input,key){
 const val=$(input).value.trim().toLowerCase();
 if(!validWord(val)||settings[key].length>=500&&!settings[key].includes(val)){$("dict-feedback").textContent="Введите одно слово из букв одного алфавита (до 40 символов).";return}
 if(!settings[key].includes(val))settings[key].push(val);
 $(input).value="";save();renderDictionary();updateSuggestions();$("dict-feedback").textContent="Слово добавлено."
}
function addShortcut(){
 const k=$("shortcut-input").value.trim().toLowerCase(),v=$("expansion-input").value.trim();
 if(!validShortcut(k,v)||Object.keys(settings.shortcuts).length>=300&&!Object.prototype.hasOwnProperty.call(settings.shortcuts,k)){
  $("dict-feedback").textContent="Сокращение — буквы одного алфавита (до 32), фраза — до 79 символов без управляющих символов.";return
 }
 settings.shortcuts[k]=v;$("shortcut-input").value="";$("expansion-input").value="";save();renderDictionary();$("dict-feedback").textContent="Сокращение добавлено."
}
function showTab(tab){
 const names={editor:"Редактор",rules:"Правила",dictionary:"Словарь и сокращения",journal:"Журнал",trainer:"Слепая печать"};
 if(!names[tab])return;
 doc.querySelectorAll(".tab").forEach(n=>n.hidden=n.id!=="tab-"+tab);
 doc.querySelectorAll(".nav[data-tab]").forEach(n=>{const active=n.dataset.tab===tab;n.classList.toggle("active",active);if(active)n.setAttribute("aria-current","page");else n.removeAttribute("aria-current")});
 $("crumb").textContent=names[tab];
 if(tab==="trainer"&&!trainer&&root.CybTypeTrainer)trainer=root.CybTypeTrainer.mount($("trainer-root"),{getSettings:effective});
}
ed.addEventListener("input",doInput);
ed.addEventListener("compositionstart",()=>{composing=true;syncSelectionButton();updateSuggestions()});
ed.addEventListener("compositionend",()=>{composing=false;stats();updateSuggestions()});
ed.addEventListener("click",()=>{stats();updateSuggestions()});
ed.addEventListener("select",()=>{syncSelectionButton();updateSuggestions()});
ed.addEventListener("keyup",e=>{
 if(e.key==="Shift"){
  const now=Date.now();
  if(shiftSolo&&shiftStart!==null&&now-shiftStart<500){if(lastShift&&now-lastShift<550){lastShift=0;undo()}else lastShift=now}
  shiftStart=null;shiftSolo=false;
 }else if(["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","Home","End"].includes(e.key)){stats();updateSuggestions()}
});
ed.addEventListener("keydown",e=>{
 if(e.key==="Shift"&&!e.repeat&&!e.altKey&&!e.ctrlKey&&!e.metaKey){shiftSolo=shiftStart===null;shiftStart=Date.now();return}
 shiftSolo=false;shiftStart=null;lastShift=0;
 if(e.ctrlKey&&e.altKey&&e.key.toLowerCase()==="z"){e.preventDefault();undo()}
 if(e.key==="Tab"&&!e.shiftKey&&!e.ctrlKey&&!e.altKey&&!e.metaKey&&!e.repeat&&!e.isComposing&&suggestions.length&&completeWord(suggestions[0]))e.preventDefault();
});
ed.addEventListener("blur",()=>{shiftSolo=false;shiftStart=null;lastShift=0});
$("check-text").addEventListener("click",checkAll);
$("check-selection").addEventListener("mousedown",e=>e.preventDefault());
$("check-selection").addEventListener("click",checkSelection);$("manual-ru").addEventListener("click",()=>manual("ru"));$("manual-en").addEventListener("click",()=>manual("en"));$("undo").addEventListener("click",undo);
$("copy-text").addEventListener("click",async()=>{try{await root.navigator.clipboard.writeText(ed.value);feedback("Текст скопирован.")}catch{ed.focus();ed.select();feedback("Текст выделен. Нажмите Ctrl+C / ⌘C.")}});
$("export-text").addEventListener("click",()=>download("CybType-text.txt",ed.value,"text/plain;charset=utf-8"));
$("pause").addEventListener("click",()=>{paused=!paused;markMode();updateSuggestions();feedback(paused?"Помощник на паузе.":"Помощник снова включён.")});
doc.querySelectorAll('input[name="mode"]').forEach(n=>n.addEventListener("change",()=>{if(n.checked){settings.mode=n.value;paused=false;save();markMode();updateSuggestions()}}));
doc.querySelectorAll(".nav[data-tab]").forEach(n=>n.addEventListener("click",()=>showTab(n.dataset.tab)));
doc.querySelectorAll("[data-sample]").forEach(n=>n.addEventListener("click",()=>{
 if(ed.value&&!root.confirm("Заменить текущий текст примером?"))return;
 ed.value=n.dataset.sample+" ";ed.setSelectionRange(ed.value.length,ed.value.length);transaction=null;$("undo").disabled=true;ed.focus();stats();updateSuggestions();feedback("Пример загружен. Нажмите «Проверить текст».")
}));
$("completion").addEventListener("change",()=>{settings.completion=$("completion").checked;save();updateSuggestions()});
$("log-enabled").addEventListener("change",()=>{settings.logEnabled=$("log-enabled").checked;save();if(!settings.logEnabled){journal=[];renderJournal()}});
$("add-exception").addEventListener("click",()=>addWord("exception-input","exceptions"));
$("add-word").addEventListener("click",()=>addWord("word-input","words"));
$("add-shortcut").addEventListener("click",addShortcut);
for(const id of ["exception-input","word-input","shortcut-input","expansion-input"])$(id).addEventListener("keydown",e=>{if(e.key==="Enter"){e.preventDefault();if(id==="exception-input")addWord(id,"exceptions");else if(id==="word-input")addWord(id,"words");else addShortcut()}});
const dictFile=$("dict-file"),dictChoose=$("dict-choose"),dictApply=$("dict-apply"),dictExport=$("dict-export"),nativeChoose=$("native-choose"),nativeExport=$("native-export"),dictTransfer=$("dict-transfer-feedback");
let imported=null,transferBusy=false,importKind="browser";
const transferState=busy=>{transferBusy=busy;dictChoose.disabled=busy;dictFile.disabled=busy;dictExport.disabled=busy;nativeExport.disabled=busy;nativeChoose.disabled=busy;dictApply.disabled=busy||!imported;};
dictExport.addEventListener("click",()=>{
 if(transferBusy)return;
 const text=exportBrowserDictionary(settings);
 if(!text){dictTransfer.textContent="Словарь не полностью совместим с браузером: до 512 слов в каждом списке и 128 простых сокращений из одного или двух слов. Файл не создан, ничего не потеряно.";return;}
 download("CybType-settings.json",text,"application/json;charset=utf-8");
 dictTransfer.textContent="Словарь экспортирован. Файл содержит ваши явно заданные слова и сокращения; храните его локально.";
});
nativeExport.addEventListener("click",()=>{
 if(transferBusy)return;
 const text=exportNativeDictionary(settings);
 if(!text){dictTransfer.textContent="Словарь не полностью совместим с нативной панелью или превышает 64 КиБ. Файл не создан, ничего не потеряно.";return;}
 download("CybType-native-draft.txt",text,"text/plain;charset=utf-8");
 dictTransfer.textContent="TXT готов. Скопируйте его правила в черновик нативной панели и сохраните после проверки.";
});
const chooseTransfer=kind=>{if(transferBusy)return;importKind=kind;dictFile.accept=kind==="native"?".txt,text/plain":".json,application/json";dictFile.click();};
dictChoose.addEventListener("click",()=>chooseTransfer("browser"));
nativeChoose.addEventListener("click",()=>chooseTransfer("native"));
dictFile.addEventListener("change",async()=>{
 if(transferBusy)return;
 imported=null;const file=dictFile.files?.[0];transferState(true);
 try{
  const limit=importKind==="native"?NATIVE_BACKUP_BYTES:portable?.BACKUP_MAX_BYTES;
  if(!file||!limit||file.size>limit){dictTransfer.textContent="Файл не выбран или превышает "+(limit/1024)+" КиБ.";return;}
  const bytes=await file.arrayBuffer();
  if(bytes.byteLength>limit){dictTransfer.textContent="Файл превышает "+(limit/1024)+" КиБ.";return;}
  const text=new TextDecoder("utf-8",{fatal:true}).decode(bytes);
  const prefs=importKind==="native"?parseNativeDictionary(text):portable.parseBackup(text);
  if(!prefs){dictTransfer.textContent="Некорректный файл словаря.";return;}
  const preview=mergeValidatedDictionary(settings,prefs);
  if(preview.error){dictTransfer.textContent=preview.error==="conflict"?"Найдено сокращение с другим значением. Словарь не изменён.":"Достигнут лимит словаря. Словарь не изменён.";return;}
  imported=prefs;dictTransfer.textContent="Файл проверен. Новых записей: "+preview.added+". Для применения нажмите «Добавить к словарю».";
 }catch{dictTransfer.textContent="Не удалось прочитать файл словаря."}
 finally{dictFile.value="";transferState(false);}
});
dictApply.addEventListener("click",()=>{
 if(transferBusy||!imported)return;
 const preview=mergeValidatedDictionary(settings,imported);
 if(preview.error){imported=null;transferState(false);dictTransfer.textContent="Словарь изменился или найден конфликт. Ничего не добавлено; проверьте файл заново.";return;}
 try{
  // Preserve another tab's detectable settings changes; no atomic localStorage CAS.
  const snapshot=value=>JSON.stringify(value,(_,item)=>item&&typeof item==="object"&&!Array.isArray(item)?Object.fromEntries(Object.keys(item).sort().map(key=>[key,item[key]])):item);
  const stored=sanitizeSettings(JSON.parse(root.localStorage.getItem(STORAGE)||"{}"));
  if(snapshot(stored)!==snapshot(settings)){dictTransfer.textContent="Настройки изменились в другой вкладке. Словарь не изменён.";return;}
  root.localStorage.setItem(STORAGE,JSON.stringify(preview.settings));
  settings=preview.settings;imported=null;transferState(false);renderDictionary();updateSuggestions();
  dictTransfer.textContent="Словарь сохранён. Добавлено записей: "+preview.added+". Режим и текст не изменены.";
 }catch{dictTransfer.textContent="Не удалось сохранить словарь. Ничего не добавлено."}
});
$("clear-log").addEventListener("click",()=>{journal=[];renderJournal()});
$("export-log").addEventListener("click",()=>download("CybType-session-corrections.json",JSON.stringify({warning:"Session correction metadata only; review timing and categories before sharing.",entries:journal},null,2),"application/json"));
markMode();renderRules();renderDictionary();renderJournal();stats();showTab("editor");
})(typeof globalThis!=="undefined"?globalThis:this);
