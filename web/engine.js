/* CybType: conservative, offline text rules; no input tracking or storage. */
(function (root, factory) {
  const data = typeof module === 'object' && module.exports ? require('./frequency-data.js') : {layout:root.CybTypeFrequencyPairs,typos:root.CybTypeFrequencyTypos,repeats:root.CybTypeFrequencyRepeats,splits:root.CybTypeFrequencySplits,missing:root.CybTypeFrequencyMissing,insertions:root.CybTypeFrequencyInsertions};
  const api = factory(data||{});
  if (typeof module === 'object' && module.exports) module.exports = api;
  root.CybTypeEngine = api;
})(typeof globalThis !== 'undefined' ? globalThis : this, function (frequencyData) {
  'use strict';
  // The separately licensed data is bundled as compact TSV, not thousands
  // of eagerly allocated arrays. Decode only the exact index a Smart rule
  // needs. Each line is consumed once without allocating a line-list array.
  // An older cached array remains readable; missing data fails closed.
  function* pairRows(data){
    if(Array.isArray(data)){yield* data;return;}
    if(typeof data!=='string')return;
    let start=0;
    while(start<data.length){
      let end=data.indexOf('\n',start);if(end<0)end=data.length;
      const tab=data.indexOf('\t',start);
      if(tab>start&&tab<end-1)yield [data.slice(start,tab),data.slice(tab+1,end)];
      start=end+1;
    }
  }
  function* combinedRows(...tables){for(const table of tables)yield* pairRows(table);}
  let frequencyPairs,frequencyTypos,frequencySplits,frequencyTargets;
  const layoutIndex=()=>frequencyPairs??(frequencyPairs=new Map(pairRows(frequencyData.layout)));
  const typoIndex=()=>frequencyTypos??(frequencyTypos=new Map(combinedRows(frequencyData.typos,frequencyData.repeats,frequencyData.missing,frequencyData.insertions)));
  const splitIndex=()=>frequencySplits??(frequencySplits=new Map(pairRows(frequencyData.splits)));
  const targetIndex=()=>frequencyTargets??(frequencyTargets=new Set(layoutIndex().values()));
  // Explicit Smart editor suggestions reuse the existing independent lexical
  // targets. Build the sorted views lazily; Lite never allocates this array.
  let completionTargets;
  function extraCompletions(prefix,c,existing) {
    if(c.mode!=='smart'||prefix.length<3||existing.length>=6)return [];
    const key=l(prefix),lang=alphabet(prefix),index=completionTargets??(completionTargets=[...targetIndex()].sort());
    let lo=0,hi=index.length;
    while(lo<hi){const mid=(lo+hi)>>>1;if(index[mid]<key)lo=mid+1;else hi=mid;}
    const best=[],limit=6-existing.length,seen=new Set(existing.map(l));
    for(let i=lo;i<index.length&&index[i].startsWith(key);i++){
      const word=index[i];
      if(word===key||word.length>40||alphabet(word)!==lang||c.exceptions.has(word)||seen.has(word))continue;
      const at=best.findIndex(other=>word.length<other.length||(word.length===other.length&&word<other));
      if(at<0){if(best.length<limit)best.push(word);}
      else{best.splice(at,0,word);if(best.length>limit)best.pop();}
    }
    return best.map(word=>sameCase(prefix,word));
  }
  const layoutVeto=new Set(['рук','tot','nen']);
  const enKeys = "`qwertyuiop[]asdfghjkl;'zxcvbnm,./";
  const ruKeys = "ёйцукенгшщзхъфывапролджэячсмитьбю.";
  const ru = new Set(('проверка переключение настройка сделать отправить получить запись чтение сохранение сегодня сообщила спасибо здравствуйте привет пока спасибо пишу пишешь пишет писать приду позвоню помогу спросила думала пожалуйста добрый доброе день вечер утро ночь хорошо отлично да нет как дела что где когда почему чтобы потому если но это этот эта эти тот там тут здесь я ты он она они мы вы мой моя мои наши ваш наш вам вас нам меня его её их ей ему кто который которая которые которое дом дома человек люди город улица москва москве москву москвы ростов ростове азов азове петербург петербурге саша маша максим анна иван александр алексей россия россии российский русский английский текст слово слова предложение правильно ошибка ошибки пробел пробелы запятая запятые язык языки раскладка клавиатура печать печати компьютер программа программы приложение работа работаю работает рабочий проект файл файлы документ документы папка почта письмо письма пароль вход интернет сегодня завтра вчера сейчас потом можно нужно хочу хотел хотела знаю думаешь думаю думал сказал сказала приехал приехала ушёл ушла пришёл пришла пошёл пошла сделал сделала видел видела получилось получилось приветствие магазин магазином зашёл ехал ехала едем ещё зеленый зелёный зеленая зелёная зеленое зелёное елка ёлка елки ёлки ежик ёжик еж ёж снова быстро медленно немного очень иногда всегда никогда именно просто больше меньше новый новая новые старый старая тест пример система помощь помощник исправление настройки исключение исключения обучение тренировка медицинский больница врач здоровье безопасность информационный информация информация договор время задача задача спасибо здравствуй встреча ответ вопрос вопросы ответы в на с к из по для до а и у о за от не то ни ли бы же вот там уже это все всё есть был была были будет хочу попытался пытался спросил ответил сообщил понял понимаю вижу слышу файл окно открыть закрыть сохранить проверить проверить найти удалить вставить копировать собрание команда отчёт отчет отчеты отчёты адрес адреса больницы деревня человек сообщение сообщение сегодня действительно почему конечно пожалуйста привет мир дружба работа работающий рабочие положено настоящий русский вариант варианты версии версия вечером вместе встречаемся встречаться выпуск выпуски годовой готовая готовность готово готовы готовый дальше данные дизайн дневной доделать доделываем документальный документами документом домашний домашняя доставили доставка доставлено доступ доступно доступный завершение завершено завершить заголовки заголовок загрузить загрузка задания заказ заказал заказы закончил закончила закончить закрытие закрытый заметил заметила заметить занятие занятия запуск запустить защита защищенный здорово значение значения играть игрок игроки интерфейс исправить исправления исправлено картинка картинки клавиши книга книги кнопка кнопки количество красивая красиво красивое красивый купить лишние лишний лишняя медленная медленное медленный мелодия места место месяц месяцы минут минута минуты монитор музыка музыкант название названия напечатать написали написано написать настроил настроить недели недель неделя непонятно неправильно неправильный новости новость описание оплата оплачено остановить остановка отдельно открытие открытый отправили отправлено память передать передача печатать платный погода подсчет покупка покупки полезная полезно полезный получатель получено пользователи пользователь понимаешь понятная понятно понятный посмотрел посмотрела посмотрим правила правило правильная правильное правильный прекрасно примеры примечание природа проверенная проверенный проверено проверил проверила проверили проверяем проектирование проекты прочитал прочитала прочитали прочитано прочитать прошел прошла разговариваем разговаривать разговор размер размеры рассказ рассказать результат результаты релиз решаем решать решение решения рисунки рисунок сведения секунд секунда секунды сервер серверы сервис сервисы системная системный скачал скачать скачивание случай случайно случайный слушать слышал слышать смотреть смотри солнце состояние списки список статус стоимость строка строки студент студенты считать товар товары удаление улучшение улучшения улучшить университет управление уроки услышал успешно установил установить установка утром ученик ученики учитель учиться фильм фильмы фотографии фотография число читаем читать школа школьный').split(/\s+/));
  for (const word of ["автоматически", "возврат", "добавить", "проверяй", "разрешение", "редактор", "совместимость", "согласование", "сообщения"]) ru.add(word);
  const en = new Set(('message messages receive address weird writing send sent received system software developer mess age hello hi hey thanks thank you please world good morning evening night next how are is am was were be been being have has had do does did this that these those today tomorrow yesterday now later yes no not the a an in on at for from to with and or but if what where why when who which my your our their his her its it they we he she me us them welcome test testing keyboard typing language input text correct correction switch switcher program app application computer code developer project document file files folder email mail work working works word words name city system systems settings mode smart lite off help assistant training speed quick brown fox jump jumps over lazy dog time people power safety security privacy local open source internet windows linux mac macos user users version error errors password login server data true false function return const let var public private static class main import export string number print value count type print select select update delete insert table database create read write run hello hello-world github python javascript node rust go software use about home page example make made change changes must should could would can will sorry again right left fine great friend friends school study language english russian keyboard welcome thanks acceptance accepted access accessible account accounts accuracy accurate addresses afternoon alternative alternatives amount amounts analysis analyze analyzed answer answerable answered answering answers applications appointment appointments arrival arrive arrived assistance assisted audit audited auditing authorization authorized automatic automatically backup backups beautiful benchmark better books budget budgets button buttons calendar certificate certificates choice choices choose chosen classroom clean cleaned cleaner cleanup clear clearly column columns communicate communication compact compatibility compatible complete completed completion connect connected connecting connection connections content contents continue continued continuing corrected correcting corrections correctly countries country counts credential credentials customer customers daily decrypt default delivered delivering delivery depart departure desktop detail detailed details developers development dialog dialogs difficult disable disabled disconnect disconnected documentation documented documents download downloaded downloads duration easier easiest editor editors education efficiency efficient enable enabled encrypted encryption event events exact exercise exercises experiment experimental exporting exports failed failure familiar farther faster fastest feedback filter filtered filters finding finished finishing fixed fixing folders format formatted formatting forward found further group grouping groups guard guards harder hardware header headers helper helpful hidden history hours imported importing improve improved improvement improvements incorrect information informative install installation installed installer interface interfaces journal knowledge languages laptop launch launched layouts learned learning lesson lessons libraries library light lightweight loaded loading location locations manual manually meeting meetings memory metadata minute minutes mistake mistakes modes monitor monthly network networks normal notification notifications numbers office offices offline online onward option options order ordered ordering orders ordinary panel panels passed passing pause paused paying payment payments performance period periods permission permissions personal platform platforms practice precise precision preferences preview price prices process processing processor product products professional progress protected protection prototype prototypes purchase purchased purchases purchasing quantities quantity question questions reader reading ready recover recovery regular release released releases remainder remaining reminder reminders removal remove removed report reporting reports request requested requesting requests research researcher researchers resolve resolved responded responding response restart restarted restore restored result results resume resumed review reviewed reviewer reviewing rewritten running runtime safeguard safer saved saving schedule scheduled scheduling schools screen screens search searching second seconds secure selected selecting selection servers service services session sessions shopping shortcut shortcuts shown signature signatures signed signing simple simpler simplest slower sorted sorting spreadsheet spreadsheets standard started starting statistic statistics status stopped stopping student students success successful summaries summary support supported switched switching tables teacher teachers tested tests theme themes times title titles tonight total totals trained trainer travel traveling trips typed typist uninstall university unsigned unsupported updated updates updating upload uploaded uploads useful username validate validation values verification verified verify versions visible weekday weekdays weekend weekends weekly window wonderful writer yearly'.split(/\s+/)));
  for (const word of ["autocorrect", "because", "build", "check", "environment", "examples", "successfully"]) en.add(word);
  const typos = Object.freeze({"превет":"привет","привте":"привет","пирвет":"привет","здарвствуйте":"здравствуйте","здравстуйте":"здравствуйте","здраствуйте":"здравствуйте","здравствуите":"здравствуйте","спосибо":"спасибо","спаисбо":"спасибо","пожалуйсто":"пожалуйста","пожалуста":"пожалуйста","компютер":"компьютер","програма":"программа","ошыбка":"ошибка","ошыбки":"ошибки","сделоть":"сделать","севодня":"сегодня","сегдня":"сегодня","завтро":"завтра","клавиатруа":"клавиатура","teh":"the","recieve":"receive","adress":"address","helllo":"hello","thnaks":"thanks","langauge":"language","keybaord":"keyboard","wrold":"world","freind":"friend","wierd":"weird","aplication":"application","applciation":"application","autocorect":"autocorrect","automatcially":"automatically","becasue":"because","becuase":"because","buidl":"build","chekc":"check","cleaen":"clean","comptuer":"computer","compuer":"computer","conenction":"connection","conncet":"connect","corect":"correct","corretcion":"correction","docuemnt":"document","enviornment":"environment","exmaple":"example","exmaples":"examples","fialed":"failed","fiels":"files","instlal":"install","langauges":"languages","mesage":"message","messaeg":"message","monitro":"monitor","notifcation":"notification","notifciation":"notification","perfromance":"performance","proejct":"project","progrma":"program","reprot":"report","requset":"request","resposne":"response","restult":"result","securtiy":"security","seetings":"settings","setings":"settings","succesful":"successful","succesfully":"successfully","sucess":"success","swicth":"switch","sytem":"system","sytsem":"system","testign":"testing","updtae":"update","verfication":"verification","verison":"version","windwos":"windows","автомтаически":"автоматически","вовзрат":"возврат","далше":"дальше","дальеш":"дальше","длашье":"дальше","добавтиь":"добавить","добавть":"добавить","докмуент":"документ","докуметн":"документ","инфомрация":"информация","инфоромация":"информация","инфромация":"информация","исправелние":"исправление","испрвление":"исправление","клавитура":"клавиатура","настрйока":"настройка","настрока":"настройка","переклчение":"переключение","переключние":"переключение","пожлуйста":"пожалуйста","получислось":"получилось","пользовтаель":"пользователь","помошник":"помощник","помщник":"помощник","приложнеие":"приложение","приложние":"приложение","провека":"проверка","провенрка":"проверка","провенряй":"проверяй","проврека":"проверка","рабоатет":"работает","работате":"работает","работет":"работает","разрешене":"разрешение","разрещение":"разрешение","раскалдка":"раскладка","расскладка":"раскладка","редакотр":"редактор","редкатор":"редактор","сдеалть":"сделать","сдлеал":"сделал","сдлеать":"сделать","систменый":"системный","совместимсоть":"совместимость","согласвование":"согласование","соглосование":"согласование","сообещние":"сообщение","сообщнеие":"сообщение","сообщнеия":"сообщения","сохаранить":"сохранить","сохраннеие":"сохранение","сохрантиь":"сохранить","спсаибо":"спасибо","улучшние":"улучшение","улчушение":"улучшение","устанвока":"установка"});
  const yo = Object.freeze({еще:'ещё',зеленый:'зелёный',зеленая:'зелёная',зеленое:'зелёное',зеленые:'зелёные',елка:'ёлка',елки:'ёлки',ежик:'ёжик',еж:'ёж',отчет:'отчёт',отчеты:'отчёты'});
  const names = new Set(('саша маша максим анна иван александр алексей россия россии москва москве москву москвы ростов ростове ростова ростову азов азове азова петербург петербурге петербурга').split(' '));
  const safeDup = new Set(['в','на','к','из','по','для','до','от','с','у','за','о','the','to','of','in','on','at']);
  const grammar = Object.freeze({'он приехала':'приехал','она приехал':'приехала','он пришла':'пришёл','она пришёл':'пришла','он ушла':'ушёл','она ушёл':'ушла','он сказала':'сказал','она сказал':'сказала','он сделала':'сделал','она сделал':'сделала','он хотела':'хотел','она хотел':'хотела','он была':'был','она был':'была'});
  const l = s => s.toLowerCase();
  const upperFirst = s => s ? s[0].toUpperCase()+s.slice(1) : s;
  const wordRE = /^[A-Za-zА-Яа-яЁё]+$/u;
  const alphabet = s => /^[A-Za-z]+$/.test(s) ? 'en' : /^[А-Яа-яЁё]+$/.test(s) ? 'ru' : '';
  const own = (o,k) => Object.prototype.hasOwnProperty.call(o,k);
  function config(settings) {
    const s = settings && typeof settings === 'object' ? settings : {};
    const normList = a => new Set(Array.isArray(a) ? a.filter(x => typeof x === 'string' && alphabet(x) && x.length<=40).slice(0,512).map(l) : []);
    const shortcuts = new Map();
    if (s.shortcuts && typeof s.shortcuts === 'object')
      for (const [k,v] of Object.entries(s.shortcuts).slice(0,512))
        if (alphabet(k) && k.length<=32 && typeof v === 'string' && v.length && v.trim().length && v.length <= 79 && !/[\x00-\x1f\x7f-\x9f]/.test(v) && !["constructor","prototype"].includes(l(k))) shortcuts.set(l(k),v);
    return {mode:['smart','lite','off'].includes(s.mode) ? s.mode : 'smart', on: key=> !s.rules || s.rules[key] !== false,exceptions:normList(s.exceptions),words:normList(s.words),shortcuts};
  }
  function convertLayout(text,target) {
    text = String(text ?? '');
    if (target !== 'ru' && target !== 'en') return text;
    const source = target === 'ru' ? enKeys : ruKeys;
    const dest = target === 'ru' ? ruKeys : enKeys;
    return Array.from(text,ch => {
      const i = source.indexOf(l(ch));
      if (i<0) return ch;
      return ch !== l(ch) ? dest[i].toUpperCase() : dest[i];
    }).join('');
  }
  function sameCase(from,to) {
    if (from === from.toUpperCase() && from !== l(from)) return to.toUpperCase();
    if (from[0] !== l(from[0])) return upperFirst(to);
    return to;
  }
  function known(s,c) { const w=l(s); return ru.has(w)||en.has(w)||c.words.has(w)||names.has(w)||own(yo,w); }
  // Protect tokens containing syntax, mixed alphabets, digits, email or file names.
  // Punctuation immediately before/after a plain word is not part of that word.
  function token(chunk, start) {
    const m = chunk.match(/^([«“"(']*)([A-Za-zА-Яа-яЁё]+)([»”"')!?.,;:]*)$/u);
    if (!m || !alphabet(m[2])) return {start,end:start+chunk.length,raw:chunk,word:null};
    return {start,end:start+chunk.length,raw:chunk,word:m[2],pre:m[1],post:m[3],ws:start+m[1].length,we:start+m[1].length+m[2].length};
  }
  function parse(text) { return Array.from(text.matchAll(/\S+/gu),m=>token(m[0],m.index)); }
  function locked(w,c) { return !w || c.exceptions.has(l(w)) || c.words.has(l(w)); }
  const codeStarts = new Set(['const','let','var','function','class','import','export','def','from','return','select','insert','update','delete','public','private','static','print','type','use']);
  const technicalTokens=new Set(["ssh", "scp", "sftp", "rsync", "git", "kubectl", "docker", "sudo", "systemctl", "journalctl", "chmod", "chown", "iptables", "apt-get", "dnf", "pip3", "npm", "npx", "rustc", "python3", "pwsh", "powershell", "netsh", "ipconfig", "tracert", "curl", "wget", "psql", "mysql", "sqlite3", "regedit", "robocopy", "icacls", "certutil", "gpg", "openssl", "ansible", "ansible-playbook", "terraform", "helm", "cmake", "gcc", "clang", "SELECT", "INSERT", "UPDATE", "DELETE", "DROP", "ALTER", "TRUNCATE"]);
  const technicalPrefix=word=>technicalTokens.has(word);
  function proseWord(word,settings) {
    const c=config(settings),w=l(word);
    return wordRE.test(word)&&!!alphabet(word)&&(known(word,c)||(c.mode==='smart'&&targetIndex().has(w)))&&!locked(word,c)&&!codeStarts.has(w)&&!technicalPrefix(word)&&!c.shortcuts.has(w);
  }
  function allUpper(w) { return w.length>1 && w===w.toUpperCase(); }
  function makeChange(edits, start, end, before, after, rule) {
    if (before===after) return;
    if (before.length>160 || after.length>160) return;
    const edit={start,end,before,after,rule};
    edits.push(edit);
    return edit;
  }
  const interrogativeComma=new Set(['где', 'когда', 'почему', 'зачем', 'кто']);
  const interrogativeBefore=new Set(['знаю', 'узнал', 'узнала', 'забыл', 'забыла', 'помню', 'понял', 'поняла', 'понимаю', 'спросил', 'спросила', 'спросили', 'уточнил', 'уточнила', 'уточнили', 'уточни', 'уточните', 'выяснил', 'выяснила', 'выяснили', 'выясни', 'выясните', 'сказал', 'сказала', 'сказали', 'скажи', 'скажите', 'подскажи', 'подскажите', 'расскажи', 'расскажите', 'объяснил', 'объяснила', 'объясните', 'проверил', 'проверила', 'проверь', 'проверьте']);
  const addedBeforeChto=new Set(['спросила', 'спросили', 'уточнил', 'уточнила', 'уточнили', 'уточни', 'уточните', 'выяснил', 'выяснила', 'выяснили', 'выясни', 'выясните', 'сказали', 'скажи', 'скажите', 'сообщите', 'расскажи', 'расскажите', 'объяснила', 'объясните', 'проверила', 'проверь', 'проверьте']);
  const futureComma=new Set(['позвоню', 'напишу', 'отвечу', 'сообщу', 'вернусь', 'проверю', 'спрошу', 'уточню']);
  const pleaseComma=new Set(['скажите', 'подскажите', 'уточните', 'проверьте', 'отправьте', 'передайте', 'пришлите', 'напишите', 'ответьте', 'помогите', 'посмотрите', 'объясните']);
  const greetingComma=new Set(['привет', 'здравствуйте']);
  const vocativeComma=new Set(['коллеги', 'друзья', 'ребята']);
  function additionalComma(a,b) {
    return (interrogativeComma.has(b)&&interrogativeBefore.has(a)) ||
      (b==='что'&&addedBeforeChto.has(a)) ||
      ((b==='если'||b==='когда')&&futureComma.has(a)) ||
      (a==='пожалуйста'&&pleaseComma.has(b)) ||
      (greetingComma.has(a)&&vocativeComma.has(b)) ||
      ((a==='да'||a==='нет')&&(b==='спасибо'||b==='конечно'));
  }
  function punctuationAllowed(prev2,prev,word) {
    const p = l(prev?.word||''); const pp = l(prev2?.word||'');
    if(additionalComma(p,word))return true;
    if (word==='что') return ['знаю','думаю','думал','сказал','сказала','спросил','сообщил','понял','понимаю','вижу','слышу','сообщила','надеюсь','уверен','уверена','помню','решил','решила','заметил','проверил','объяснил'].includes(p);
    if (word==='но') return ['хотел','хотела','хочу','пытался','попытался','думал','думала','пробовал','старался','пыталась'].includes(p);
    if (word==='а') return pp==='не' && ['да','нет','хотел','хотела','знал','знала'].includes(p);
    if (word==='если') return ['спросил','спросила','приду','позвоню','помогу'].includes(p);
    if (['который','которая','которые','которое'].includes(word)) return ['дом','человек','файл','документ','программа','город','люди','слово','окно'].includes(p);
    return false;
  }
  function isTechnicalLine(line) {
    const first=line.trimStart().replace(/^\$\s+/u,'').split(/\s+/u,1)[0];
    return technicalPrefix(first) || /^\s*(?:(?:const|let|var|function|class|import|export|def|from|return)\b[^\n]*[=({;:]|(?:SELECT|INSERT|UPDATE|DELETE)\b.*\b(?:FROM|INTO|SET|WHERE)\b)/.test(line) ||
          /[{}<>]|=>|===|::|`/.test(line);
  }
  function correct(input,settings,tail,selection=null,localTailOffset=null,greetingContext=null) {
    const original=String(input??''); const c=config(settings);
    if(c.mode==='off'||!original||(!tail&&original.length>50000)) return {text:original,changes:[]};
    if(selection&&(tail||!Number.isInteger(selection.start)||!Number.isInteger(selection.end)||
       selection.start<0||selection.end>original.length||selection.start>=selection.end))
      return {text:original,changes:[]};
    // Only react after a token has been completed by a delimiter.
    if(tail && !/[\s!?.,;:»”")']$/u.test(original)) return {text:original,changes:[]};
    let offset=0;
    if(tail && original.length>240) {
      offset=original.length-240;
      // Do not inspect a partial line: its omitted beginning may be source
      // code or other guarded context. Begin only at an observed line boundary.
      const next=original.slice(offset).indexOf('\n');
      if(next<0) {
        // Only the separate editor API can certify a complete local line.
        if(localTailOffset===null)return {text:original,changes:[]};
        offset=localTailOffset;
      } else offset+=next+1;
    }
    const text=original.slice(offset);
    const tokens=parse(text);
    if(!tokens.length) return {text:original,changes:[]};
    const edits=[];
    // Ordinary prose may contain links, but source code lines must not be rewritten.
    const codeLine = new Set();
    let lineStart=0;
    for(const line of text.split('\n')) {
      if(isTechnicalLine(line))codeLine.add(lineStart);
      lineStart+=line.length+1;
    }
    // Tokens are in source order. Assign each token's line once instead
    // of rescanning the entire preceding line for every protected check.
    let tokenLineStart=0,nextLineBreak=text.indexOf('\n');
    for(const t of tokens){
      while(nextLineBreak>=0&&nextLineBreak<t.start){
        tokenLineStart=nextLineBreak+1;
        nextLineBreak=text.indexOf('\n',tokenLineStart);
      }
      t.inCode=codeLine.has(tokenLineStart);
    }
    const inCode=t=>t.inCode;
    function sentenceStart(i,t) {
      if(i===0) return offset===0 && /^\s*[«“"(']*$/u.test(text.slice(0,t.ws));
      const prev=tokens[i-1];
      return /[.!?][»”"')]*$/u.test(prev.raw) || /\n\s*\n/.test(text.slice(prev.end,t.start));
    }
    // A bare greeting is ambiguous in an ordinary sentence (e.g. «Это
    // привет коллеги» may mean a greeting from a colleague). The legacy
    // lexical API has no document context. Only an explicit caller proof or
    // an observed local sentence/line start authorizes this exact comma.
    function greetingStart(i,t) {
      if(greetingContext===null)return true;
      if(greetingContext===true)return i===0&&offset===0&&/^\s*[«“"(']*$/u.test(text.slice(0,t.ws));
      if(greetingContext!=='local')return false;
      if(i===0)return (offset===0||original[offset-1]==='\n')&&/^\s*[«“"(']*$/u.test(text.slice(0,t.ws));
      const prev=tokens[i-1];
      return /[.!?][»”"')]*$/u.test(prev.raw)||/\n/.test(text.slice(prev.end,t.start));
    }
    // A phrase correction deliberately covers only the just-typed last word and its neighbour.
    for(let i=tail?tokens.length-1:0;i<tokens.length;i++) {
      const t=tokens[i]; const prev=tokens[i-1];
      if(!t.word||locked(t.word,c)||inCode(t)) continue;
      // Explicit selected correction only touches complete selected words.
      // Keep the full local line's technical guard and sentence context,
      // but never join or edit a neighboring unselected word.
      if(selection&&(t.ws<selection.start||t.we>selection.end))continue;
      const w=l(t.word);
      const adj=prev && prev.word && (!selection||(prev.ws>=selection.start&&prev.we<=selection.end)) &&
        !inCode(prev) && !locked(prev.word,c) && !prev.post && !t.pre && /^ +$/.test(text.slice(prev.end,t.start));
      if(adj && !c.shortcuts.has(w) && !c.shortcuts.has(l(prev.word))) {
        const p=l(prev.word);
        if(c.on('join') && p.length>=2 && w.length>=2 && !known(p,c)&&!known(w,c) && (known(p+w,c)||(c.mode==='smart'&&text.slice(prev.end,t.start)===' '&&splitIndex().get(p+' '+w)===p+w)) && !c.exceptions.has(p+w) && alphabet(p)===alphabet(w) && !allUpper(t.word)&&!allUpper(prev.word)) {
          const joined=sameCase(prev.word,p+w);
          // Earlier token may already have a pending edit during explicit full-text mode.
          for(let j=edits.length-1;j>=0;j--) if(edits[j].start>=prev.ws&&edits[j].end<=prev.we) edits.splice(j,1);
          const after=c.on('capitals')&&sentenceStart(i-1,prev)?upperFirst(joined):joined;
          makeChange(edits,prev.ws,t.we,text.slice(prev.ws,t.we),after,'join');
          continue;
        }
        if(c.on('duplicates')&&safeDup.has(w)&&p===w) {
          for(let j=edits.length-1;j>=0;j--) if(edits[j].start>=prev.ws&&edits[j].end<=prev.we) edits.splice(j,1);
          const earlier=edits.find(e=>e.rule==='duplicates'&&e.end===prev.we);
          if(earlier && t.we-earlier.start<=160) {
            earlier.end=t.we; earlier.before=text.slice(earlier.start,t.we);
          } else {
            const retained=c.on('capitals')&&sentenceStart(i-1,prev)?upperFirst(prev.word):prev.word;
            makeChange(edits,prev.ws,t.we,text.slice(prev.ws,t.we),retained,'duplicates');
          }
          continue;
        }
      }
      let next=t.word, tokenEdit;
      function update(after,rule) {
        if(after!==next && (rule==='abbreviations'||(!c.exceptions.has(l(after))&&!locked(next,c)))) {
          // Every update is on this exact current token. Keep its one edit
          // directly instead of scanning all prior edits for every word.
          // Earlier iterations never create this token's full word range.
          if(tokenEdit) {tokenEdit.after=after; if(tokenEdit.rule==='capitals'&&rule!=='capitals')tokenEdit.rule=rule;}
          else tokenEdit=makeChange(edits,t.ws,t.we,t.word,after,rule);
          next=after;
        }
      }
      if(c.on('abbreviations') && c.shortcuts.has(w)) {
        const expansion=c.shortcuts.get(w);
        if(tail && expansion.length+1>80) continue;
        update(expansion,'abbreviations'); continue;
      }
      if(c.on('layout') && !layoutVeto.has(w) && !known(w,c) && w.length>=3&&!allUpper(t.word)) {
        const target=alphabet(w)==='en'?'ru':'en'; const converted=convertLayout(next,target);
        // Exact audited native-curated target; no full Smart index in Lite.
        if(alphabet(converted)===target && (known(converted,c)||(c.mode==='lite'&&l(converted)==='открыл'))) update(converted,'layout');
        else if(c.on('typo')&&w.length>=4&&alphabet(converted)===target&&!known(converted,c)&&
          !own(typos,w)&&!locked(converted,c)&&!c.shortcuts.has(l(converted))&&own(typos,l(converted))){
          const repaired=typos[l(converted)];
          // Only an exact, pre-existing curated typo after layout conversion.
          // Ambiguous direct typos and personal rules keep precedence.
          if(alphabet(repaired)===target&&(ru.has(repaired)||en.has(repaired)||names.has(repaired)||own(yo,repaired))&&
             !c.exceptions.has(repaired))update(sameCase(converted,repaired),'layout');
        }
        // Separate licensed exact frequency pairs, Smart only, never override
        // a known source, a direct curated typo, or a previous layout result.
        if(c.mode==='smart'&&next===t.word&&!own(typos,w)&&layoutIndex().has(w)){
          const candidate=layoutIndex().get(w);
          if(alphabet(candidate)===target&&!own(typos,candidate)&&!c.exceptions.has(candidate))
            update(sameCase(next,candidate),'layout');
        }
      }
      if(c.on('typo')&&!allUpper(next)&&!known(next,c)&&own(typos,l(next))) update(sameCase(next,typos[l(next)]),'typo');
      else if(c.mode==='smart'&&c.on('typo')&&next===t.word&&!allUpper(next)&&!known(next,c)&&
        !targetIndex().has(l(next))&&!layoutVeto.has(l(next))&&!own(typos,l(next))&&typoIndex().has(l(next))){
        const repaired=typoIndex().get(l(next));
        if(alphabet(repaired)===alphabet(next)&&!c.exceptions.has(repaired))
          update(sameCase(next,repaired),'typo');
      }
      if(c.mode==='smart'&&c.on('grammar')&&!allUpper(next)) {
        if(l(next)==='ихний') update(sameCase(next,'их'),'grammar');
        else if(adj && own(grammar,l(prev.word)+' '+l(next))) update(sameCase(next,grammar[l(prev.word)+' '+l(next)]),'grammar');
      }
      if(c.on('yo')&&!allUpper(next)&&own(yo,l(next))) {
        if(c.exceptions.has(l(yo[l(next)])))continue;
        update(sameCase(next,yo[l(next)]),'yo');
      }
      if(c.on('names')&&!allUpper(next)&&names.has(l(next))) update(upperFirst(l(next)),'names');
      if(c.on('capitals') && !allUpper(next)) {
        if(/^[A-ZА-ЯЁ]{2}[a-zа-яё]+$/u.test(next)&&known(next,c)) update(upperFirst(l(next)),'capitals');
        if(sentenceStart(i,t)&&(known(next,c)||(c.mode==='smart'&&targetIndex().has(l(next))))) update(upperFirst(next),'capitals');
      }
      if(c.mode==='smart'&&c.on('punctuation')&&adj&&!locked(next,c)&&!allUpper(next)&&punctuationAllowed(tokens[i-2],prev,l(next))&&
         (!(greetingComma.has(l(prev.word))&&vocativeComma.has(l(next)))||greetingStart(i-1,prev))) {
        makeChange(edits,prev.we,prev.we,'',',','punctuation');
      }
    }
    // Non-overlapping edits applied back to front preserve all untouched text, including whitespace.
    edits.sort((a,b)=>a.start-b.start||a.end-b.end);
    let cursor=0,out='',changes=[];
    for(const e of edits) {
      if(e.start<cursor||e.before===e.after)continue;
      if(selection&&(e.start<selection.start||e.end>selection.end||
         (e.start===e.end&&(e.start<=selection.start||e.start>=selection.end))))continue;
      out+=text.slice(cursor,e.start)+e.after;
      cursor=e.end;
      changes.push({before:e.before,after:e.after,rule:e.rule});
    }
    return {text:original.slice(0,offset)+out+text.slice(cursor),changes};
  }
  // The explicitly opened, own local editor already has the complete text.
  // Unlike the general bounded API, it can inspect the complete current
  // line for technical markers and then parse only complete trailing tokens.
  // The browser extension and trainer continue to use correctTail unchanged.
  function correctEditorTail(input,caret,settings) {
    const original=String(input??'');
    const literal={text:original,caret,changes:[]};
    if(settings?.mode==='off'||!Number.isInteger(caret)||caret<0||caret>original.length||original.length>50000||
       /^[A-Za-zА-Яа-яЁё0-9_]/u.test(original.slice(caret)))return literal;
    const prefix=original.slice(0,caret),suffix=original.slice(caret);
    let offset=null;
    if(prefix.length>240&&!prefix.slice(-240).includes('\n')){
      const start=prefix.lastIndexOf('\n')+1;
      const end=original.indexOf('\n',caret);
      if(isTechnicalLine(original.slice(start,end<0?original.length:end)))return literal;
      // Avoid interpreting any fragment of a word, URL, or other token as
      // complete. No sentence-initial capitalization from an omitted prefix.
      const window=prefix.slice(-240),boundary=window.search(/\s/u);
      if(boundary<0||boundary===window.length-1)return literal;
      offset=prefix.length-window.length+boundary+1;
    }
    const result=correct(prefix,settings,true,null,offset,'local');
    if(result.text.length+suffix.length>50000)return literal;
    return {text:result.text+suffix,caret:result.text.length,changes:result.changes};
  }
  function suggest(prefix,settings) {return suggestConfigured(String(prefix??''),config(settings));}
  function suggestConfigured(prefix,c) {
    if(c.mode==='off'||prefix.length<2||prefix.length>50||!wordRE.test(prefix)||!alphabet(prefix)||locked(prefix,c))return [];
    const key=l(prefix), candidates=[...c.words,...(alphabet(key)==='ru'?ru:en)];
    return [...new Set(candidates)].filter(x=>x.startsWith(key)&&x!==key&&!c.exceptions.has(x)).slice(0,c.mode==='lite'?3:7).map(w=>sameCase(prefix,w));
  }
  // ECMAScript whitespace code units (same as /\s/u and trimEnd).
  // All such characters are in the BMP; no surrogate can be whitespace.
  function editorSpace(code) {
    return (code>=9&&code<=13)||code===32||code===160||code===0x1680||
      (code>=0x2000&&code<=0x200A)||code===0x2028||code===0x2029||
      code===0x202F||code===0x205F||code===0x3000||code===0xFEFF;
  }
  // Inspect only the token immediately before the confirmed local caret.
  // An over-limit token is rejected after 41 code units; never search every
  // suffix of a long preceding token with an unanchored greedy regex.
  function editorTokenRange(text,caret,trimTrailing=false) {
    if(typeof text!=='string'||text.length>50000||!Number.isInteger(caret)||caret<0||caret>text.length)return null;
    let end=caret;
    if(trimTrailing)while(end>0&&editorSpace(text.charCodeAt(end-1)))end--;
    if(end===0||editorSpace(text.charCodeAt(end-1)))return null;
    let start=end;
    while(start>0&&!editorSpace(text.charCodeAt(start-1))){
      if(end-start===40)return null;
      start--;
    }
    return {start,end};
  }
  function editorLetter(code) {
    if((code>=65&&code<=90)||(code>=97&&code<=122))return 1;
    if((code>=0x410&&code<=0x44F)||code===0x401||code===0x451)return 2;
    return 0;
  }
  // Exact local statistics: count whitespace-delimited tokens and Unicode
  // code points in a single pass without large split/Array.from temporaries.
  // Find only the final alphabetic run before the caret with a reverse scan.
  function editorMetrics(input,caret) {
    const text=String(input??'');
    let words=0,characters=text.length,inWord=false;
    for(let i=0;i<text.length;i++){
      const code=text.charCodeAt(i);
      if(editorSpace(code))inWord=false;
      else if(!inWord){words++;inWord=true;}
      if(code>=0xD800&&code<=0xDBFF){
        const low=text.charCodeAt(i+1);
        if(low>=0xDC00&&low<=0xDFFF){characters--;i++;}
      }
    }
    let end=Math.max(0,Math.min(Number.isInteger(caret)?caret:text.length,text.length));
    while(end>0&&!editorLetter(text.charCodeAt(end-1)))end--;
    let lang=end?editorLetter(text.charCodeAt(end-1)):0;
    for(let i=end-1;i>0;){
      const previous=editorLetter(text.charCodeAt(i-1));
      if(!previous)break;
      if(previous!==lang){lang=0;break;}
      i--;
    }
    return {words,characters,layout:lang===1?'en':lang===2?'ru':''};
  }
  // Explicit local completion only: the whole current line and the right
  // token boundary are available in our own editor. No generic adapter reads
  // surrounding text for completion; the original suggest API stays intact.
  function editorSuggestions(input,caret,settings) {
    const text=String(input??'');
    if(settings?.mode==='off'||settings?.completion===false||!Number.isInteger(caret)||caret<1||
       caret>text.length||text.length>50000||(caret<text.length&&!/\s/u.test(text[caret])))return null;
    const range=editorTokenRange(text,caret);
    if(!range)return null;
    const prefix=text.slice(range.start,range.end);
    if(prefix.length<2||!wordRE.test(prefix)||!alphabet(prefix))return null;
    const left=text.lastIndexOf('\n',caret-1)+1,right=text.indexOf('\n',caret);
    if(isTechnicalLine(text.slice(left,right<0?text.length:right)))return null;
    const c=config(settings);
    if(locked(prefix,c)||c.shortcuts.has(l(prefix)))return null;
    const existing=suggestConfigured(prefix,c).slice(0,6);
    return {prefix,start:range.start,caret,words:[...existing,...extraCompletions(prefix,c,existing)]};
  }
  return Object.freeze({correctTail:(text,settings)=>correct(text,settings,true),correctContextualTail:(text,settings,atSentenceStart)=>correct(text,settings,true,null,null,atSentenceStart===true),correctEditorTail,editorSuggestions,editorTokenRange,editorMetrics,correctText:(text,settings)=>correct(text,settings,false,null,null,'local'),correctSelection:(text,start,end,settings)=>correct(text,settings,false,{start,end},null,'local'),convertLayout,suggest,proseWord,technicalPrefix});
});
