/* Explicit, local-only preferences. No typed editor text enters this module. */
(() => {
  'use strict';
  const DEFAULT=Object.freeze({mode:'smart',exceptions:Object.freeze([]),words:Object.freeze([])});
  const letters=/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/u;
  function normalize(value){
    if(value===undefined)return {mode:DEFAULT.mode,exceptions:[],words:[]};
    if(!value||typeof value!=='object'||Array.isArray(value)||
       !['smart','lite','off'].includes(value.mode))return null;
    const valid=list=>{
      if(!Array.isArray(list)||list.length>512||list.some(w=>typeof w!=='string'||w.length>40||!letters.test(w)))return null;
      return [...new Set(list.map(w=>w.toLowerCase()))];
    };
    const exceptions=valid(value.exceptions),words=valid(value.words);
    if(!exceptions||!words)return null;
    return {mode:value.mode,exceptions,words};
  }
  function parseLines(value){
    if(typeof value!=='string'||value.length>22000)return null;
    const lines=value.split(/\r?\n/u).map(x=>x.trim()).filter(Boolean);
    return normalize({mode:'smart',exceptions:lines,words:[]})?.exceptions??null;
  }
  globalThis.CybTypePreferences=Object.freeze({normalize,parseLines});
})();
