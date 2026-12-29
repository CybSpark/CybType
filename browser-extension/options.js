'use strict';
const form=document.querySelector('#preferences'),mode=document.querySelector('#mode');
const exceptions=document.querySelector('#exceptions'),words=document.querySelector('#words'),shortcuts=document.querySelector('#shortcuts');
const status=document.querySelector('#status'),save=document.querySelector('#save'),reset=document.querySelector('#reset');
const api=globalThis.CybTypePreferences;
const KEY='preferences';
const exportButton=document.querySelector('#export'),chooseImport=document.querySelector('#choose-import'),importFile=document.querySelector('#import-file'),importApply=document.querySelector('#import-apply'),backupStatus=document.querySelector('#backup-status');
let staged=null,working=false,loaded=false,snapshot;
function show(value){mode.value=value.mode;exceptions.value=value.exceptions.join('\n');words.value=value.words.join('\n');shortcuts.value=value.shortcuts.map(pair=>pair.join(' | ')).join('\n');}
function busy(value){working=value;save.disabled=value;reset.disabled=value;exportButton.disabled=value;chooseImport.disabled=value;importFile.disabled=value;importApply.disabled=value||!staged;}
function draft(){
  const a=api.parseLines(exceptions.value),b=api.parseLines(words.value),c=api.parseShortcuts(shortcuts.value);
  return a&&b&&c&&api.normalize({mode:mode.value,exceptions:a,words:b,shortcuts:c});
}
// The storage API may materialize object members in a different order.
const snapshotKey=value=>JSON.stringify(value,(_,item)=>item&&typeof item==='object'&&!Array.isArray(item)?
  Object.fromEntries(Object.keys(item).sort().map(key=>[key,item[key]])):item);
async function currentUnchanged(){
  if(!loaded)return false;
  await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
  const values=await chrome.storage.local.get(KEY);
  return snapshotKey(values[KEY])===snapshot;
}
function conflict(){status.textContent='Настройки были изменены или не загружены. Экспортируйте черновик при необходимости и откройте настройки заново.';}
async function load(){
  busy(true);
  try{
    await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
    const values=await chrome.storage.local.get(KEY);
    snapshot=snapshotKey(values[KEY]);loaded=true;
    const value=api.normalize(values[KEY]);
    if(value)show(value);
    else {show({mode:'off',exceptions:[],words:[],shortcuts:[]});status.textContent='Некорректные настройки. Помощник выключен до сохранения или сброса.';}
  }catch{status.textContent='Не удалось загрузить локальные настройки. Помощник не должен включаться.';}
  finally{busy(false);}
}
form.addEventListener('submit',async e=>{
  e.preventDefault();
  if(working)return;
  const value=draft();
  if(!value){status.textContent='Допустимы только русские или английские буквы, одно слово на строку (до 512 слов); сокращения в формате «слово | фраза».';return;}
  busy(true);
  try{if(!await currentUnchanged()){conflict();return;}await chrome.storage.local.set({[KEY]:value});snapshot=snapshotKey(value);show(value);staged=null;backupStatus.textContent='';status.textContent='Сохранено.';}
  catch{status.textContent='Не удалось сохранить настройки.';}finally{busy(false);}
});
reset.addEventListener('click',async ()=>{
  if(working)return;
  busy(true);
  try{if(!await currentUnchanged()){conflict();return;}await chrome.storage.local.remove(KEY);snapshot=undefined;show(api.normalize(undefined));staged=null;backupStatus.textContent='';status.textContent='Настройки сброшены.';}
  catch{status.textContent='Не удалось сбросить настройки.';}finally{busy(false);}
});
exportButton.addEventListener('click',()=>{
  if(working)return;
  const text=api.encodeBackup(draft());
  if(text===null){backupStatus.textContent='Исправьте черновик перед экспортом.';return;}
  const url=URL.createObjectURL(new Blob([text],{type:'application/json;charset=utf-8'}));
  const link=document.createElement('a');
  link.href=url;link.download='CybType-settings.json';document.body.append(link);
  try{link.click();backupStatus.textContent='Экспортирован видимый черновик. Храните файл локально.';}
  finally{link.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);}
});
chooseImport.addEventListener('click',()=>{if(!working)importFile.click();});
importFile.addEventListener('change',async ()=>{
  if(working)return;
  staged=null;const file=importFile.files?.[0];busy(true);
  try{
    if(!file){backupStatus.textContent='Файл не выбран.';return;}
    if(file.size>api.BACKUP_MAX_BYTES){backupStatus.textContent='Файл превышает 128 КиБ.';return;}
    const bytes=await file.arrayBuffer();
    if(bytes.byteLength>api.BACKUP_MAX_BYTES){backupStatus.textContent='Файл превышает 128 КиБ.';return;}
    const parsed=api.parseBackup(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
    if(!parsed){backupStatus.textContent='Некорректный формат файла настроек.';return;}
    staged=parsed;
    backupStatus.textContent='Файл проверен. Не изменён ни черновик, ни сохранённые настройки.';
  }catch{backupStatus.textContent='Не удалось прочитать файл настроек.';}
  finally{importFile.value='';busy(false);}
});
importApply.addEventListener('click',()=>{
  if(working||!staged)return;
  show(staged);staged=null;busy(false);
  status.textContent='Черновик заменён. Нажмите «Сохранить», чтобы применить.';
  backupStatus.textContent='Сохранённые настройки пока не изменены.';
});
load();
