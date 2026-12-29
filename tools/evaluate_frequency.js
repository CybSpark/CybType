/* Independent synthetic evaluation; no user input or external source code. */
'use strict';
const fs=require('node:fs'),path=require('node:path');
const next=require('../web/engine.js');
const baseline=require(path.resolve(process.argv[2],'web/engine.js'));
const source=path.resolve(process.argv[3]);
const pairs=fs.readFileSync(path.join(__dirname,'../data/frequency-layout.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
const settings={rules:{capitals:false,grammar:false,punctuation:false,duplicates:false,yo:false,names:false,abbreviations:false,join:false,typo:false}};
let added=0,existing=0,other=0;
for(const [raw,target] of pairs){
 const input=raw+' ',expected=target+' ';
 const before=baseline.correctTail(input,settings).text,after=next.correctTail(input,settings).text;
 if(before===input&&after===expected)added++;
 else if(before===expected&&after===expected)existing++;
 else if(after!==before)other++;
}
const swaps=fs.readFileSync(path.join(__dirname,'../data/frequency-transpositions.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
const typoSettings={rules:{...settings.rules,layout:false,typo:true}};
let addedSwaps=0,existingSwaps=0,otherSwaps=0,unrepairedSwaps=0;
for(const [raw,target] of swaps){
 const input=raw+' ',expected=target+' ';
 const before=baseline.correctTail(input,typoSettings).text,after=next.correctTail(input,typoSettings).text;
 if(before===input&&after===expected)addedSwaps++;
 else if(before===expected&&after===expected)existingSwaps++;
 else if(after!==before)otherSwaps++;
 else unrepairedSwaps++;
}
let typoBaselineChanged=0,typoCandidateChanged=0,typoNewSpoiled=0,typoOtherChanged=0;
let checked=0,baselineChanged=0,candidateChanged=0,newSpoiled=0,recovered=0,otherChanged=0;
for(const lang of ['ru','en']){
 for(const line of fs.readFileSync(path.join(source,lang+'_50k.txt'),'utf8').trim().split('\n')){
  const word=line.slice(0,line.lastIndexOf(' '));
  if(!/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/.test(word))continue;
  const input=word+' ',before=baseline.correctTail(input,settings).text,after=next.correctTail(input,settings).text;
  checked++;
  const typoBefore=baseline.correctTail(input,typoSettings).text,typoAfter=next.correctTail(input,typoSettings).text;
  if(typoBefore!==input)typoBaselineChanged++;
  if(typoAfter!==input)typoCandidateChanged++;
  if(typoBefore===input&&typoAfter!==input)typoNewSpoiled++;
  if(typoBefore!==input&&typoAfter!==input&&typoBefore!==typoAfter)typoOtherChanged++;
  if(before!==input)baselineChanged++;
  if(after!==input)candidateChanged++;
  if(before===input&&after!==input)newSpoiled++;
  if(before!==input&&after===input)recovered++;
  if(before!==input&&after!==input&&before!==after)otherChanged++;
 }
}
const report={derivedPairs:pairs.length,addedExactConversions:added,existingExactConversions:existing,otherPairChanges:other,
  sourcePlainWordsChecked:checked,baselineLayoutChanges:baselineChanged,candidateLayoutChanges:candidateChanged,
  newlyChangedCleanWords:newSpoiled,restoredSourceWords:recovered,otherSourceChanges:otherChanged,
  derivedAdjacentSwaps:swaps.length,addedExactSwaps:addedSwaps,existingExactSwaps:existingSwaps,
  otherSwapChanges:otherSwaps,unrepairedSwaps,baselineTypoChanges:typoBaselineChanged,
  candidateTypoChanges:typoCandidateChanged,newlyChangedCleanWordsByTypos:typoNewSpoiled,otherTypoSourceChanges:typoOtherChanged};
console.log(JSON.stringify(report,null,2));
if(added<4500||other!==0||checked<95000||newSpoiled!==0||otherChanged!==0||recovered<3||addedSwaps<2500||otherSwaps!==0||unrepairedSwaps!==0||typoNewSpoiled!==0||typoOtherChanged!==0)process.exit(1);
