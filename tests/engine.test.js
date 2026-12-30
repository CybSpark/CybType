const test = require('node:test');
const assert = require('node:assert/strict');
const engine = require('../web/engine.js');
const {correctTail,correctText,convertLayout,suggest} = engine;
test('manual keyboard conversion in either direction',()=>{
 assert.equal(convertLayout('Ghbdtn','ru'),'Привет');
 assert.equal(convertLayout('руддщ','en'),'hello');
 assert.equal(convertLayout('qwerty[]', 'ru'),'йцукенхъ');
 assert.equal(convertLayout('ёхъ','en'),'`[]');
});
test('completed word only, both automatic layout directions',()=>{
 assert.equal(correctTail('ghbdtn').text,'ghbdtn');
 assert.equal(correctTail('ghbdtn ').text,'Привет ');
 assert.equal(correctTail('ghbdtn ').changes[0].rule,'layout');
 assert.equal(correctTail('руддщ!').text,'Hello!');
 assert.equal(correctTail('старый ghbdtn ').text,'старый привет ');
 assert.equal(correctTail('ghbdtn hello ').text,'ghbdtn hello ');
});
test('common typo, spacing, duplicate',()=>{
 assert.equal(correctTail('пирвет ').text,'Привет ');
 assert.equal(correctTail('здра вствуйте ').text,'Здравствуйте ');
 assert.equal(correctText('в в магазин').text,'В магазин');
 assert.equal(correctTail('в в ').text,'В ');
 assert.deepEqual(correctTail('в в ').changes,[{before:'в в',after:'В',rule:'duplicates'}]);
 assert.equal(correctText('очень очень хорошо').text,'Очень очень хорошо');
 assert.equal(correctTail('здра ').text,'здра ');
});
test('capitals and proper names',()=>{
 assert.equal(correctText('привет! как дела? ПРивет. я саша в москве').text,'Привет! Как дела? Привет. Я Саша в Москве');
 assert.equal(correctText('NASA API').text,'NASA API');
});
test('specific punctuation contexts and conservative grammar',()=>{
 assert.equal(correctText('я знаю что он приехала').text,'Я знаю, что он приехал');
 assert.equal(correctText('она приехал').text,'Она приехала');
 assert.equal(correctText('ихний дом').text,'Их дом');
 assert.equal(correctText('он и она').text,'Он и она');
 assert.equal(correctText('что если нет').text,'Что если нет');
 assert.equal(correctText('я знаю, что').text,'Я знаю, что');
 assert.equal(correctText('вопрос но не ответ').text,'Вопрос но не ответ');
});
test('ё explicit nonambiguous rules',()=>{
 assert.equal(correctText('еще зеленый').text,'Ещё зелёный');
 assert.equal(correctText('все люди').text,'Все люди');
});
test('exceptions, own words, shortcuts and rule settings',()=>{
 assert.equal(correctTail('ghbdtn ',{exceptions:['GHBDTN']}).text,'ghbdtn ');
 assert.equal(correctText('саша в москве',{exceptions:['саша','москве']}).text,'саша в москве');
 assert.equal(correctTail('ghbdtn ',{words:['ghbdtn']}).text,'ghbdtn ');
 assert.equal(correctTail('спс ',{shortcuts:{спс:'спасибо большое'}}).text,'спасибо большое ');
 assert.equal(correctTail('спс ',{shortcuts:{спс:'спасибо большое'},exceptions:['спс']}).text,'спс ');
 assert.equal(correctTail('ghbdtn ',{rules:{layout:false}}).text,'ghbdtn ');
 assert.equal(correctText('он приехала',{mode:'lite'}).text,'Он приехала');
 assert.equal(correctText('ghbdtn еще',{mode:'off'}).text,'ghbdtn еще');
 assert.deepEqual(correctText('ghbdtn ',{mode:'off'}).changes,[]);
});
test('protect urls, emails, numbers, mixed scripts, code',()=>{
 const input='https://ghbdtn.example x@y.ru abc123 hello_foo rуssian /home/ghbdtn';
 assert.equal(correctText(input).text,input);
 assert.equal(correctText('const value = "ghbdtn";').text,'const value = "ghbdtn";');
 assert.equal(correctTail('x = 123; ghbdtn99 ').text,'x = 123; ghbdtn99 ');
 assert.equal(correctText('привет https://example.com').text,'Привет https://example.com');
});
test('suggestions are bounded and respect custom vocabulary',()=>{
 assert(suggest('здр').includes('здравствуйте'));
 assert(suggest('циб',{words:['цибербезопасность']}).includes('цибербезопасность'));
 assert.deepEqual(suggest('gh',{mode:'off'}),[]);
 assert.deepEqual(suggest('зд',{exceptions:['зд']}),[]);
 assert.deepEqual(suggest('привет',{words:['ПРИВЕТ']}),[]);
 assert.deepEqual(suggest('Привет',{exceptions:['привет']}),[]);
 assert(suggest('привет').includes('приветствие'));
 assert(suggest('пр').length<=7);
});
test('window and length limits, only short correction pairs',()=>{
 const prefix='не трогать это.\n'.repeat(400);
 const input=prefix+'ghbdtn ';
 const result=correctTail(input);
 assert.equal(result.text,prefix+'Привет ');
 assert(result.changes.every(r=>r.before.length<=160&&r.after.length<=160));
 const large='ghbdtn '.repeat(9000);
 assert.equal(correctText(large).text,large);
});
test('new everyday vocabulary and explicit typo precedence',()=>{
 assert.equal(correctTail('vty. ',{rules:{capitals:false}}).text,'vty. ');
 assert.equal(correctTail('ghjdthrf ',{rules:{capitals:false}}).text,'проверка ');
 assert.equal(correctTail('сооб щение ',{rules:{capitals:false}}).text,'сообщение ');
 assert.equal(correctTail('docu ment ',{rules:{capitals:false}}).text,'document ');
 assert.equal(correctTail('recieve ',{rules:{capitals:false}}).text,'receive ');
 assert.equal(correctTail('MEssage ',{rules:{capitals:false}}).text,'MEssage ');
 assert.equal(correctTail('MEssage ').text,'Message ');
});
test('exceptions block generated candidates, not only original words',()=>{
 for (const [source,exception] of [['ghbdtn ','привет'],['привте ','привет'],['здра вствуйте ','здравствуйте'],['он приехала ','приехал'],['еще ','ещё']])
  assert.equal(correctTail(source,{exceptions:[exception]}).text,source);
 assert.equal(correctTail('знаю что ',{mode:'lite'}).text,'знаю что ');
});
test('personal shortcut normalization, precedence and unsafe values',()=>{
 assert.equal(correctTail('СПС ',{shortcuts:{спс:'Спасибо большое'}}).text,'Спасибо большое ');
 assert.equal(correctTail('СПС ',{shortcuts:{спс:'Спасибо большое'},words:['спс']}).text,'СПС ');
 assert.equal(correctTail('спс ',{shortcuts:{спс:'Спасибо\u0000'}}).text,'спс ');
 assert.equal(correctTail('spc ',{shortcuts:{'spс':'bad'}}).text,'spc ');
 assert.equal(correctTail('спс ',{shortcuts:{спс:'a'.repeat(81)}}).text,'спс ');
});
test('bounded tail fails closed for an unexamined line prefix',()=>{
 const longCode='const x = '+'a'.repeat(300)+' ghbdtn ';
 assert.equal(correctTail(longCode).text,longCode);
 const longProse='a'.repeat(300)+' ghbdtn ';
 assert.equal(correctTail(longProse).text,longProse);
 const separateLine='const x = '+'a'.repeat(300)+'\nghbdtn ';
 assert.equal(correctTail(separateLine).text,'const x = '+'a'.repeat(300)+'\nпривет ');
});
test('contextual punctuation respects locked layout result',()=>{
 const source='знаю xnj ';
 const result=correctTail(source,{words:['что']});
 assert.equal(result.text,'знаю что ');
 assert(!result.changes.some(c=>c.rule==='punctuation'));
});
test('expanded everyday vocabulary: both layouts and protected tokens',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'layout-vocabulary.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 const settings={rules:{capitals:false}};
 const misses=rows.filter(([raw,word])=>correctTail(raw+' ',settings).text!==word+' ');
 assert.deepEqual(misses,[], 'all curated layout pairs must be recognized');
 for(const [raw,word] of rows){
   assert.equal(correctTail(word+' ',settings).text,word+' ');
   assert.equal(correctTail(raw+' ',{...settings,mode:'lite'}).text,word+' ');
   assert.equal(correctTail(raw+' ',{...settings,mode:'off'}).text,raw+' ');
   assert.equal(correctTail(raw+' ',{...settings,exceptions:[raw]}).text,raw+' ');
   assert.equal(correctTail(raw+' ',{...settings,exceptions:[word]}).text,raw+' ');
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.com ',settings).text,raw+'@example.com ');
   assert.equal(correctTail('const x = "'+raw+'"; ',settings).text,'const x = "'+raw+'"; ');
 }
});
test('expanded curated spelling corpus and protections',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'spelling-vocabulary.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 const settings={rules:{capitals:false}};
 for(const [raw,word] of rows){
   const input=raw+' ',expected=word+' ';
   for(const mode of ['smart','lite']) assert.equal(correctTail(input,{...settings,mode}).text,expected,raw);
   assert.equal(correctTail(input,{...settings,mode:'off'}).text,input);
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input,raw);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.com ',settings).text,raw+'@example.com ');
   assert.equal(correctTail('const x = "'+raw+'"; ',settings).text,'const x = "'+raw+'"; ');
 }
});
test('additional unambiguous comma contexts preserve lite and personal exceptions',()=>{
 const settings={rules:{capitals:false}};
 for(const [input,expected] of [['уверен что ','уверен, что '],['пыталась но ','пыталась, но ']]){
   assert.equal(correctTail(input,settings).text,expected);
   assert.equal(correctTail(input,{...settings,mode:'lite'}).text,input);
   assert.equal(correctTail(input,{...settings,exceptions:[input.split(' ')[0]]}).text,input);
 }
});
test('known command prefixes protect technical lines and leave following prose eligible',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'technical-prefix.tsv'),'utf8').trim().split('\n');
 for(const prefix of rows){
   assert(engine.technicalPrefix(prefix));
   assert(!engine.proseWord(prefix,{}));
   const input=prefix+' ghbdtn ';
   assert.equal(correctTail(input).text,input);
   assert.equal(correctText(input).text,input);
   const longer=prefix+' checkout recieve ghbdtn ';
   assert.equal(correctTail(longer).text,longer);
   assert.equal(correctText(longer).text,longer);
   const separate=longer+'\nghbdtn ';
   assert.equal(correctTail(separate).text,longer+'\nпривет ');
 }
 for(const word of ['Git','cargo','make','cat','select','hello','привет'])assert(!engine.technicalPrefix(word));
 assert.equal(correctTail('hello ghbdtn ').text,'hello привет ');
});
test('combined opposite layout plus exact curated typo, with both policy switches and personal vetoes',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'combined-layout.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 const settings={rules:{capitals:false}};
 for(const [raw,mid,word] of rows){
   const input=raw+' ',expected=word+' ';
   for(const mode of ['smart','lite']){
     const got=correctTail(input,{...settings,mode});
     assert.equal(got.text,expected,raw);
     assert(got.changes.some(c=>c.rule==='layout'),raw);
   }
   for(const exception of [raw,mid,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input,raw);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{...settings,mode:'off'}).text,input);
   for(const rule of ['layout','typo'])assert.equal(correctTail(input,{rules:{capitals:false,[rule]:false}}).text,input,raw);
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.invalid ',settings).text,raw+'@example.invalid ');
   assert.equal(correctTail('git checkout '+input,settings).text,'git checkout '+input);
 }
});
test('separately licensed frequency layout data expands Smart mode without expanding Lite',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-layout.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,5103);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 let added=0;
 for(const [raw,word] of rows){
   const input=raw+' ',expected=word+' ';
   const lite=correctTail(input,{...settings,mode:'lite'}),smart=correctTail(input,settings);
   if(lite.text!==input||smart.text!==expected)continue;
   added++;
   assert(smart.changes.some(c=>c.rule==='layout'));
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{...settings,mode:'off'}).text,input);
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.invalid ',settings).text,raw+'@example.invalid ');
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
 }
 assert(added>=4500,added);
 for(const input of ['рук ','tot ','nen ']){
   for(const mode of ['smart','lite'])assert.equal(correctTail(input,{...settings,mode}).text,input);
 }
});

test('unique adjacent swaps from independently validated corpus are Smart-only',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-transpositions.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,2709);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 let added=0;
 for(const [raw,word] of rows){
   assert([...raw].some((_,i)=>i<raw.length-1&&raw.slice(0,i)+raw[i+1]+raw[i]+raw.slice(i+2)===word));
   const input=raw+' ',expected=word+' ';
   const lite=correctTail(input,{...settings,mode:'lite'}),smart=correctTail(input,settings);
   if(lite.text!==input||smart.text!==expected)continue;
   added++;
   assert(smart.changes.some(c=>c.rule==='typo'));
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,typo:false}}).text,input);
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.invalid ',settings).text,raw+'@example.invalid ');
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
 }
 assert(added>=2500,added);
});

test('unique accidental repeated letters are Smart-only exact repairs',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-repeats.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,3113);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 let added=0;
 for(const [raw,word] of rows){
   assert([...raw].some((ch,i)=>ch===raw[i+1]&&raw.slice(0,i)+raw.slice(i+1)===word));
   const input=raw+' ',expected=word+' ';
   const lite=correctTail(input,{...settings,mode:'lite'}),smart=correctTail(input,settings);
   if(lite.text!==input||smart.text!==expected)continue;
   added++;
   assert(smart.changes.some(c=>c.rule==='typo'));
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,typo:false}}).text,input);
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.invalid ',settings).text,raw+'@example.invalid ');
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
 }
 assert(added>=3000,added);
});

test('exact accidental split pairs require Smart and both owned fragments',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-splits.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,3397);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 let added=0;
 for(const [left,right,word] of rows){
   assert.equal(left+right,word);
   const input=left+' '+right+' ',expected=word+' ';
   const lite=correctTail(input,{...settings,mode:'lite'}),smart=correctTail(input,settings);
   if(lite.text!==input||smart.text!==expected)continue;
   added++;
   assert(smart.changes.some(c=>c.rule==='join'));
   assert.equal(correctTail(left+' ',settings).text,left+' ');
   for(const exception of [left,right,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   for(const own of [left,right])assert.equal(correctTail(input,{...settings,words:[own]}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,join:false}}).text,input);
   assert.equal(correctTail(left+'  '+right+' ',settings).text,left+'  '+right+' ');
   assert.equal(correctTail(left.toUpperCase()+' '+right.toUpperCase()+' ',settings).text,left.toUpperCase()+' '+right.toUpperCase()+' ');
   assert.equal(correctTail('git '+input,settings).text,'git '+input);
 }
 assert(added>=3300,added);
});

test('unique missing internal letters are Smart-only exact repairs',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-missing.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,1816);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 let added=0;
 for(const [raw,word] of rows){
   assert([...word].some((_,i)=>i>0&&i<word.length-1&&word.slice(0,i)+word.slice(i+1)===raw));
   const input=raw+' ',expected=word+' ';
   const lite=correctTail(input,{...settings,mode:'lite'}),smart=correctTail(input,settings);
   if(lite.text!==input||smart.text!==expected)continue;
   added++;
   assert(smart.changes.some(c=>c.rule==='typo'));
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,typo:false}}).text,input);
   assert.equal(correctTail(raw+'99 ',settings).text,raw+'99 ');
   assert.equal(correctTail(raw+'@example.invalid ',settings).text,raw+'@example.invalid ');
   assert.equal(correctTail(raw.toUpperCase()+' ',settings).text,raw.toUpperCase()+' ');
 }
 assert(added>=1750,added);
});

test('unique extra neighboring internal letters are Smart-only exact repairs',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'../data/frequency-insertions.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,2267);
 const settings={rules:{capitals:false,grammar:false,punctuation:false,yo:false,names:false}};
 for(const [raw,word] of rows){
   assert([...raw].some((_,i)=>i>0&&i<raw.length-1&&raw[i]!==raw[i-1]&&raw[i]!==raw[i+1]&&raw.slice(0,i)+raw.slice(i+1)===word));
   const input=raw+' ',expected=word+' ';
   assert.equal(correctTail(input,{...settings,mode:'lite'}).text,input);
   const smart=correctTail(input,settings);
   assert.equal(smart.text,expected,input);
   assert(smart.changes.some(c=>c.rule==='typo'));
   for(const exception of [raw,word])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail(input,{...settings,words:[raw]}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,typo:false}}).text,input);
   for(const protectedText of [raw+'99 ',raw+'@example.invalid ',raw.toUpperCase()+' ','git '+input])
     assert.equal(correctTail(protectedText,settings).text,protectedText);
 }
});

test('250 additional exact comma contexts stay bounded and reversible',()=>{
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'punctuation-new.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 assert.equal(rows.length,250);
 const settings={rules:{capitals:false,names:false}};
 for(const [left,right] of rows){
   const input=left+' '+right+' ',expected=left+', '+right+' ';
   const smart=correctTail(input,settings);
   assert.equal(smart.text,expected,input);
   assert.deepEqual(smart.changes,[{before:'',after:',',rule:'punctuation'}]);
   assert.equal(correctTail(input,{...settings,mode:'lite'}).text,input);
   assert.equal(correctTail(input,{rules:{...settings.rules,punctuation:false}}).text,input);
   for(const exception of [left,right])assert.equal(correctTail(input,{...settings,exceptions:[exception]}).text,input);
   assert.equal(correctTail('git '+input,settings).text,'git '+input);
   assert.equal(correctTail(expected,settings).text,expected);
 }
 for(const input of ['потому что ','так как ','привет всем ','да здравствует ','спасибо большое ',
   'нет времени ','может быть ','конечно же ','знаю как ','пожалуйста ','hello world ',
   'скажи что-нибудь ','проверьте где99 '])assert.equal(correctTail(input,settings).text,input,input);
});


test('audited Lite layout parity preserves explicit guards without full index',()=>{
  const opts={mode:'lite',rules:{capitals:false}};
  assert.equal(correctTail('jnrhsk ',opts).text,'открыл ');
  assert.equal(correctTail('jnrhsk ',{...opts,exceptions:['открыл']}).text,'jnrhsk ');
  assert.equal(correctTail('jnrhsk ',{...opts,exceptions:['jnrhsk']}).text,'jnrhsk ');
  assert.equal(correctTail('jnrhsk ',{...opts,words:['jnrhsk']}).text,'jnrhsk ');
  assert.equal(correctTail('jnrhsk ',{...opts,rules:{...opts.rules,layout:false}}).text,'jnrhsk ');
  for(const raw of ['git jnrhsk ','JNRHSK ','jnrhsk@example.invalid '])
    assert.equal(correctTail(raw,opts).text,raw);
});


test('explicit selection corrects only complete selected words in their original safe context',()=>{
 const text='ghbdtn ghbdtn ghbdtn';
 const result=engine.correctSelection(text,7,13);
 assert.equal(result.text,'ghbdtn привет ghbdtn');
 assert.equal(result.changes.length,1);
 assert.equal(engine.correctSelection(text,8,12).text,text);
 assert.equal(engine.correctSelection(text,7,13,{mode:'off'}).text,text);
 assert.equal(engine.correctSelection(text,7,7).text,text);
 assert.equal(engine.correctSelection(text,-1,7).text,text);
 assert.equal(engine.correctSelection(text,0,text.length+1).text,text);
 const split='здра вствуйте';
 assert.equal(engine.correctSelection(split,5,split.length).text,split);
 assert.equal(engine.correctSelection(split,0,split.length).text,'Здравствуйте');
 const code='git ghbdtn';
 assert.equal(engine.correctSelection(code,4,code.length).text,code);
 const url='https://example.invalid/ghbdtn';
 assert.equal(engine.correctSelection(url,url.indexOf('ghbdtn'),url.length).text,url);
 const multi='git ghbdtn\nhello ghbdtn\nfinal ghbdtn';
 const from=multi.indexOf('hello'),to=multi.indexOf('\nfinal');
 assert.equal(engine.correctSelection(multi,from,to).text,'git ghbdtn\nhello привет\nfinal ghbdtn');
 const comma='я знаю что делать';
 assert.equal(engine.correctSelection(comma,0,7).text,'Я знаю что делать');
 assert.equal(engine.correctSelection(comma,0,10).text,'Я знаю, что делать');
});


test('18000 bounded synthetic selections preserve both unselected fragments',()=>{
 const examples=['ghbdtn ghbdtn. я знаю что делать. здра вствуйте',
   'git ghbdtn\nтекст ghbdtn\nhttps://example.invalid/ghbdtn',
   '🙂 ПРивет 👋 test@example.invalid я спросила где',
   'abc123 keybaord /путь/ghbdtn\nдействи тельно',
   'const value = ghbdtn;\nhello ghbdtn ', 'в в магазин. он приехала '];
 let state=0x65cb93c,cases=0;
 const next=()=>{state=(Math.imul(state,1664525)+1013904223)>>>0;return state};
 for(const text of examples)for(let i=0;i<1000;i++){
   let start=next()%(text.length+1),end=next()%(text.length+1);
   if(start>end)[start,end]=[end,start];
   for(const mode of ['smart','lite','off']){
     const result=engine.correctSelection(text,start,end,{mode});cases++;
     assert(result.text.startsWith(text.slice(0,start)));
     assert(result.text.endsWith(text.slice(end)));
     if(mode==='off'||start===end)assert.equal(result.text,text);
   }
 }
 assert.equal(cases,18000);
});

test('only proven sentence/line starts authorize ambiguous greeting commas in explicit context',()=>{
 const settings={rules:{capitals:false,names:false}};
 for(const greeting of ['привет','здравствуйте'])for(const word of ['коллеги','друзья','ребята']){
  const pair=greeting+' '+word+' ',withComma=greeting+', '+word+' ';
  // Preserve the established standalone bounded lexical API.
  assert.equal(correctTail(pair,settings).text,withComma);
  assert.equal(engine.correctContextualTail(pair,settings,true).text,withComma);
  assert.equal(engine.correctContextualTail(pair,settings,false).text,pair);
  assert.equal(engine.correctContextualTail(pair,settings).text,pair);
  assert.equal(engine.correctContextualTail('это '+pair,settings,true).text,'это '+pair);
  assert.equal(engine.correctContextualTail(pair,{...settings,mode:'lite'},true).text,pair);
  assert.equal(correctText(pair,settings).text,withComma);
  const mid='Это '+pair+'из соседнего отдела.';
  assert.equal(correctText(mid,settings).text,mid);
  assert.equal(engine.correctSelection(mid,4,4+pair.length,settings).text,mid);
  assert.equal(engine.correctEditorTail('Это '+pair,4+pair.length,settings).text,'Это '+pair);
  const after='Добрый день. '+pair;
  assert.equal(correctText(after,settings).text,'Добрый день. '+withComma);
  assert.equal(engine.correctEditorTail(after,after.length,settings).text,'Добрый день. '+withComma);
  const line='Закончили отчёт\n'+pair;
  assert.equal(correctText(line,settings).text,'Закончили отчёт\n'+withComma);
  const long='обычный текст '.repeat(45)+pair;
  assert.equal(engine.correctEditorTail(long,long.length,settings).text,long);
  const freshLong='обычный текст '.repeat(45)+'\n'+pair;
  assert.equal(engine.correctEditorTail(freshLong,freshLong.length,settings).text,freshLong.slice(0,-pair.length)+withComma);
  assert.equal(engine.correctSelection(pair,0,pair.length,settings).text,withComma);
 }
 // All other previously accepted exact punctuation contexts remain intact.
 const rows=require('node:fs').readFileSync(require('node:path').join(__dirname,'punctuation-new.tsv'),'utf8').trim().split('\n').map(l=>l.split('\t'));
 let vetoes=0;
 for(const [a,b] of rows){
  const pair=a+' '+b+' ',fixed=a+', '+b+' ';
  const greeting=['привет','здравствуйте'].includes(a);
  assert.equal(engine.correctContextualTail(pair,settings,false).text,greeting?pair:fixed);
  if(greeting)vetoes++;
 }
 assert.equal(vetoes,6);
 assert.equal(engine.correctContextualTail('спросил ult ',settings,false).text,'спросил, где ');
 assert.equal(engine.correctContextualTail('hello ghbdtn ',settings,false).text,'hello привет ');
});
