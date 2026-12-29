'use strict';
const form=document.querySelector('#preferences'),mode=document.querySelector('#mode');
const exceptions=document.querySelector('#exceptions'),words=document.querySelector('#words'),shortcuts=document.querySelector('#shortcuts');
const status=document.querySelector('#status'),save=document.querySelector('#save'),reset=document.querySelector('#reset');
const api=globalThis.CybTypePreferences;
const KEY='preferences';
function show(value){mode.value=value.mode;exceptions.value=value.exceptions.join('\n');words.value=value.words.join('\n');shortcuts.value=value.shortcuts.map(pair=>pair.join(' | ')).join('\n');}
function busy(value){save.disabled=value;reset.disabled=value;}
async function load(){
  busy(true);
  try{
    await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});
    const values=await chrome.storage.local.get(KEY);
    const value=api.normalize(values[KEY]);
    if(value)show(value);
    else {show({mode:'off',exceptions:[],words:[],shortcuts:[]});status.textContent='Некорректные настройки. Помощник выключен до сохранения или сброса.';}
  }catch{status.textContent='Не удалось загрузить локальные настройки. Помощник не должен включаться.';}
  finally{busy(false);}
}
form.addEventListener('submit',async e=>{
  e.preventDefault();
  const a=api.parseLines(exceptions.value),b=api.parseLines(words.value),c=api.parseShortcuts(shortcuts.value);
  const value=a&&b&&c&&api.normalize({mode:mode.value,exceptions:a,words:b,shortcuts:c});
  if(!value){status.textContent='Допустимы только русские или английские буквы, одно слово на строку (до 512 слов); сокращения в формате «слово | фраза».';return;}
  busy(true);
  try{await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});await chrome.storage.local.set({[KEY]:value});show(value);status.textContent='Сохранено.';}
  catch{status.textContent='Не удалось сохранить настройки.';}finally{busy(false);}
});
reset.addEventListener('click',async ()=>{
  busy(true);
  try{await chrome.storage.local.setAccessLevel({accessLevel:'TRUSTED_CONTEXTS'});await chrome.storage.local.remove(KEY);show(api.normalize(undefined));status.textContent='Настройки сброшены.';}
  catch{status.textContent='Не удалось сбросить настройки.';}finally{busy(false);}
});
load();
