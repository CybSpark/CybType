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
const repeats=fs.readFileSync(path.join(__dirname,'../data/frequency-repeats.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
let addedRepeats=0,existingRepeats=0,otherRepeats=0,unrepairedRepeats=0;
for(const [raw,target] of repeats){
 const input=raw+' ',expected=target+' ';
 const before=baseline.correctTail(input,typoSettings).text,after=next.correctTail(input,typoSettings).text;
 if(before===input&&after===expected)addedRepeats++;
 else if(before===expected&&after===expected)existingRepeats++;
 else if(after!==before)otherRepeats++;
 else unrepairedRepeats++;
}
const missing=fs.readFileSync(path.join(__dirname,'../data/frequency-missing.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
let addedMissing=0,existingMissing=0,otherMissing=0,unrepairedMissing=0;
for(const [raw,target] of missing){
 const input=raw+' ',expected=target+' ';
 const before=baseline.correctTail(input,typoSettings).text,after=next.correctTail(input,typoSettings).text;
 if(before===input&&after===expected)addedMissing++;
 else if(before===expected&&after===expected)existingMissing++;
 else if(after!==before)otherMissing++;
 else unrepairedMissing++;
}
const insertions=fs.readFileSync(path.join(__dirname,'../data/frequency-insertions.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
let addedInsertions=0,existingInsertions=0,otherInsertions=0,unrepairedInsertions=0;
for(const [raw,target] of insertions){
 const input=raw+' ',expected=target+' ';
 const before=baseline.correctTail(input,typoSettings).text,after=next.correctTail(input,typoSettings).text;
 if(before===input&&after===expected)addedInsertions++;
 else if(before===expected&&after===expected)existingInsertions++;
 else if(after!==before)otherInsertions++;
 else unrepairedInsertions++;
}
const splits=fs.readFileSync(path.join(__dirname,'../data/frequency-splits.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
const joinSettings={rules:{...settings.rules,layout:false,typo:false,join:true}};
let addedSplits=0,existingSplits=0,otherSplits=0,unrepairedSplits=0;
for(const [left,right,target] of splits){
 const input=left+' '+right+' ',expected=target+' ';
 const before=baseline.correctTail(input,joinSettings).text,after=next.correctTail(input,joinSettings).text;
 if(before===input&&after===expected)addedSplits++;
 else if(before===expected&&after===expected)existingSplits++;
 else if(after!==before)otherSplits++;
 else unrepairedSplits++;
}
const combinedSettings={rules:{...settings.rules,layout:true,typo:true}};
let combinedChanged=0,combinedNewSpoiled=0,combinedOtherChanged=0;
let typoBaselineChanged=0,typoCandidateChanged=0,typoNewSpoiled=0,typoOtherChanged=0;
let checked=0,baselineChanged=0,candidateChanged=0,newSpoiled=0,recovered=0,otherChanged=0;
for(const lang of ['ru','en']){
 for(const line of fs.readFileSync(path.join(source,lang+'_50k.txt'),'utf8').trim().split('\n')){
  const word=line.slice(0,line.lastIndexOf(' '));
  if(!/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/.test(word))continue;
  const input=word+' ',before=baseline.correctTail(input,settings).text,after=next.correctTail(input,settings).text;
  checked++;
  const combinedBefore=baseline.correctTail(input,combinedSettings).text,combinedAfter=next.correctTail(input,combinedSettings).text;
  if(combinedAfter!==input)combinedChanged++;
  if(combinedBefore===input&&combinedAfter!==input)combinedNewSpoiled++;
  if(combinedBefore!==input&&combinedAfter!==input&&combinedBefore!==combinedAfter)combinedOtherChanged++;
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
let cleanPairsChecked=0,cleanPairChanges=0;
for(const lang of ['ru','en']){
 const words=fs.readFileSync(path.join(source,lang+'_50k.txt'),'utf8').trim().split('\n').map(line=>line.slice(0,line.lastIndexOf(' '))).filter(word=>/^(?:[A-Za-z]+|[А-Яа-яЁё]+)$/.test(word));
 for(let i=0;i<words.length;i++){
   const input=words[i]+' '+words[(i*7919+113)%words.length]+' ';
   if(baseline.correctTail(input,joinSettings).text!==next.correctTail(input,joinSettings).text)cleanPairChanges++;
   cleanPairsChecked++;
 }
}
const report={derivedPairs:pairs.length,addedExactConversions:added,existingExactConversions:existing,otherPairChanges:other,
  sourcePlainWordsChecked:checked,baselineLayoutChanges:baselineChanged,candidateLayoutChanges:candidateChanged,
  newlyChangedCleanWords:newSpoiled,restoredSourceWords:recovered,otherSourceChanges:otherChanged,
  derivedAdjacentSwaps:swaps.length,addedExactSwaps:addedSwaps,existingExactSwaps:existingSwaps,
  otherSwapChanges:otherSwaps,unrepairedSwaps,baselineTypoChanges:typoBaselineChanged,
  candidateTypoChanges:typoCandidateChanged,newlyChangedCleanWordsByTypos:typoNewSpoiled,otherTypoSourceChanges:typoOtherChanged,
  derivedRepeatedLetters:repeats.length,addedExactRepeats:addedRepeats,existingExactRepeats:existingRepeats,
  otherRepeatChanges:otherRepeats,unrepairedRepeats,combinedLayoutTypoChanges:combinedChanged,
  combinedNewSpoiled,combinedOtherChanged,derivedSplits:splits.length,addedExactSplits:addedSplits,existingExactSplits:existingSplits,otherSplitChanges:otherSplits,unrepairedSplits,cleanPairsChecked,cleanPairChanges,derivedMissingLetters:missing.length,addedExactMissing:addedMissing,existingExactMissing:existingMissing,otherMissingChanges:otherMissing,unrepairedMissing,derivedExtraNeighborLetters:insertions.length,addedExactInsertions:addedInsertions,existingExactInsertions:existingInsertions,otherInsertionChanges:otherInsertions,unrepairedInsertions};
console.log(JSON.stringify(report,null,2));
if(added<4500||other!==0||checked<95000||newSpoiled!==0||otherChanged!==0||recovered<3||addedSwaps<2500||otherSwaps!==0||unrepairedSwaps!==0||typoNewSpoiled!==0||typoOtherChanged!==0||addedRepeats<3000||otherRepeats!==0||unrepairedRepeats!==0||combinedNewSpoiled!==0||combinedOtherChanged!==0||addedSplits<3300||otherSplits!==0||unrepairedSplits!==0||cleanPairsChecked<95000||cleanPairChanges!==0||addedMissing<1750||otherMissing!==0||unrepairedMissing!==0||insertions.length!==2267||addedInsertions!==2267||otherInsertions!==0||unrepairedInsertions!==0)process.exit(1);
