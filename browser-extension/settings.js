/* Explicit, local-only preferences. No typed editor text enters this module. */
(() => {
  'use strict';
  const DEFAULT=Object.freeze({mode:'smart',exceptions:Object.freeze([]),words:Object.freeze([]),shortcuts:Object.freeze([])});
  const letters=/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/u;
  function normalize(value){
    if(value===undefined)return {mode:DEFAULT.mode,exceptions:[],words:[],shortcuts:[]};
    if(!value||typeof value!=='object'||Array.isArray(value)||
       !['smart','lite','off'].includes(value.mode))return null;
    const valid=list=>{
      if(!Array.isArray(list)||list.length>512||list.some(w=>typeof w!=='string'||w.length>40||!letters.test(w)))return null;
      return [...new Set(list.map(w=>w.toLowerCase()))];
    };
    const exceptions=valid(value.exceptions),words=valid(value.words);
    if(!exceptions||!words)return null;
    // Older explicit preference records have no shortcuts. Each expansion
    // is a user-entered one/two-word phrase, never arbitrary markup or code.
    const pairs=value.shortcuts===undefined?[]:value.shortcuts;
    if(!Array.isArray(pairs)||pairs.length>128)return null;
    const entries=new Map();
    for(const pair of pairs){
      if(!Array.isArray(pair)||pair.length!==2||typeof pair[0]!=='string'||
         typeof pair[1]!=='string'||pair[0].length>32||!letters.test(pair[0])||
         pair[1].length>79||!pair[1].split(' ').every(w=>letters.test(w))||
         pair[1].split(' ').length>2)return null;
      const key=pair[0].toLowerCase();
      if(['constructor','prototype'].includes(key)||entries.has(key)&&entries.get(key)!==pair[1])return null;
      entries.set(key,pair[1]);
    }
    return {mode:value.mode,exceptions,words,shortcuts:[...entries]};
  }
  function parseLines(value){
    if(typeof value!=='string'||value.length>22000)return null;
    const lines=value.split(/\r?\n/u).map(x=>x.trim()).filter(Boolean);
    return normalize({mode:'smart',exceptions:lines,words:[]})?.exceptions??null;
  }
  function parseShortcuts(value){
    if(typeof value!=='string'||value.length>15000)return null;
    const pairs=[];
    for(const line of value.split(/\r?\n/u).map(x=>x.trim()).filter(Boolean)){
      const parts=line.split('|').map(x=>x.trim());
      if(parts.length!==2)return null;
      pairs.push(parts);
    }
    return normalize({mode:'smart',exceptions:[],words:[],shortcuts:pairs})?.shortcuts??null;
  }
  globalThis.CybTypePreferences=Object.freeze({normalize,parseLines,parseShortcuts});
})();
