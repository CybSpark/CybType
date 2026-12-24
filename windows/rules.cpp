#include "rules.hpp"
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <sstream>
namespace cybtype {
namespace {
wchar_t lower(wchar_t c) { if(c>=L'A'&&c<=L'Z')return c+32;if(c>=L'А'&&c<=L'Я')return c+32;if(c==L'Ё')return L'ё';return c;}
wchar_t upper(wchar_t c) { if(c>=L'a'&&c<=L'z')return c-32;if(c>=L'а'&&c<=L'я')return c-32;if(c==L'ё')return L'Ё';return c;}
std::wstring fold(std::wstring_view s){ std::wstring r(s);for(auto&c:r)c=lower(c);return r; }
int alphabet(wchar_t c){ c=lower(c);return c>=L'a'&&c<=L'z'?1:((c>=L'а'&&c<=L'я')||c==L'ё'?2:0); }
std::unordered_set<std::wstring> words(const wchar_t* data){std::unordered_set<std::wstring> r;std::wistringstream in(data);std::wstring s;while(in>>s)r.insert(s);return r;}
const auto known=words(L"здравствуйте привет пока спасибо пожалуйста добрый доброе день вечер утро ночь хорошо отлично да нет как дела что где когда почему чтобы потому если но это этот этот там тут здесь я ты он она они мы вы мой моя наш вам вас нам меня его её их ей ему кто который которая которые которое дом дома человек люди город улица москва москве москву москвы ростов ростове азов азове петербург петербурге саша маша максим анна иван россия россии русский английский текст слово слова предложение правильно ошибка ошибки пробел пробелы запятая запятые язык языки раскладка клавиатура печать печати компьютер программа программы приложение работа работаю работает проект файл файлы документ документы папка почта письмо письма сегодня завтра вчера сейчас потом можно нужно хочу хотел хотела знаю думаю думал думала сказал сказала спросил спросила сообщил понял понимаю вижу слышу приехал приехала пришёл пришла ушёл ушла сделал сделала видел видела получилось магазин магазином зашёл ехал ехала едем ещё зелёный зелёная зелёное ёлка ёлки ёжик ёж снова быстро медленно немного очень иногда всегда никогда именно просто больше меньше новый новая новые старый старая тест пример система помощь помощник исправление настройки исключение исключения обучение тренировка врач здоровье безопасность информационный информация договор время задача встреча ответ вопрос вопросы ответы в на с к из по для до а и у о за от не то ни ли бы же вот уже всё все есть был была были будет пытался попытался приду позвоню помогу открыл закрыть сохранить проверить найти удалить вставить копировать собрание команда отчёт отчёты адрес hello hi hey thanks thank you please world good morning evening night how are is am was were be been being have has had do does did this that these those today tomorrow yesterday now later yes no not the a an in on at for from to with and or but if what where why when who which my your our their his her its it they we he she me us them welcome test testing keyboard typing language input text correct correction switch switcher program app application computer code developer project document file files folder email mail work working works word words name city system systems settings mode smart lite off help assistant training speed quick brown fox jump jumps over lazy dog time people power safety security privacy local open source internet windows linux mac macos user users version error errors password login server data true false function return const let var public private static class main import export string number print value count type select update delete insert table database create read write run github python javascript node rust go software use about home page example make made change changes must should could would can will sorry again right left fine great friend friends school study english russian");
const auto names=words(L"саша маша максим анна иван александр алексей россия россии москва москве москву москвы ростов ростове азов азове петербург петербурге");
const auto dup=words(L"в на к из по для до от с у за о the to of in on at");
const std::unordered_map<std::wstring,std::wstring> typo={{L"превет",L"привет"},{L"привте",L"привет"},{L"пирвет",L"привет"},{L"здарвствуйте",L"здравствуйте"},{L"здравстуйте",L"здравствуйте"},{L"здраствуйте",L"здравствуйте"},{L"здравствуите",L"здравствуйте"},{L"спосибо",L"спасибо"},{L"спаисбо",L"спасибо"},{L"пожалуйсто",L"пожалуйста"},{L"пожалуста",L"пожалуйста"},{L"компютер",L"компьютер"},{L"програма",L"программа"},{L"ошыбка",L"ошибка"},{L"ошыбки",L"ошибки"},{L"сделоть",L"сделать"},{L"севодня",L"сегодня"},{L"сегдня",L"сегодня"},{L"завтро",L"завтра"},{L"клавиатруа",L"клавиатура"},{L"teh",L"the"},{L"recieve",L"receive"},{L"adress",L"address"},{L"helllo",L"hello"},{L"thnaks",L"thanks"},{L"langauge",L"language"},{L"keybaord",L"keyboard"},{L"wrold",L"world"},{L"freind",L"friend"},{L"wierd",L"weird"}};
const std::unordered_map<std::wstring,std::wstring> yo={{L"еще",L"ещё"},{L"зеленый",L"зелёный"},{L"зеленая",L"зелёная"},{L"зеленое",L"зелёное"},{L"зеленые",L"зелёные"},{L"елка",L"ёлка"},{L"елки",L"ёлки"},{L"ежик",L"ёжик"},{L"еж",L"ёж"},{L"отчет",L"отчёт"},{L"отчеты",L"отчёты"}};
const std::unordered_map<std::wstring,std::wstring> grammar={{L"он приехала",L"приехал"},{L"она приехал",L"приехала"},{L"он пришла",L"пришёл"},{L"она пришёл",L"пришла"},{L"он ушла",L"ушёл"},{L"она ушёл",L"ушла"},{L"он сказала",L"сказал"},{L"она сказал",L"сказала"},{L"он сделала",L"сделал"},{L"она сделал",L"сделала"},{L"он хотела",L"хотел"},{L"она хотел",L"хотела"},{L"он была",L"был"},{L"она был",L"была"}};
bool is_known(const std::wstring& s){return known.count(s)||names.count(s)||yo.count(s);}
bool allcaps(std::wstring_view s){return s.size()>1&&std::all_of(s.begin(),s.end(),[](wchar_t c){return upper(c)==c;});}
std::wstring casing(std::wstring_view from,std::wstring to){if(!from.empty()&&upper(from[0])==from[0]&&!to.empty())to[0]=upper(to[0]);return to;}
std::wstring convert(std::wstring_view s,int source){
 const std::wstring_view en=L"`qwertyuiop[]asdfghjkl;'zxcvbnm,./",ru=L"ёйцукенгшщзхъфывапролджэячсмитьбю.";
 const auto& a=source==1?en:ru;const auto& b=source==1?ru:en;std::wstring r;
 for(wchar_t c:s){auto i=a.find(lower(c));if(i==std::wstring_view::npos)return L"";r+=upper(c)==c?upper(b[i]):b[i];}return r;
}
bool comma(const std::wstring&a,const std::wstring&b){
 static const auto beforeChto=words(L"знаю думаю думал сказал сказала спросил сообщила сообщил понял понимаю вижу слышу");
 static const auto beforeNo=words(L"хотел хотела хочу пытался попытался думал думала");
 static const auto beforeIf=words(L"спросил спросила приду позвоню помогу");
 static const auto relative=words(L"дом человек файл документ программа город люди слово окно");
 return (b==L"что"&&beforeChto.count(a))||(b==L"но"&&beforeNo.count(a))||(b==L"если"&&beforeIf.count(a))||((b==L"который"||b==L"которая"||b==L"которые"||b==L"которое")&&relative.count(a));
}
}
bool plain_word(std::wstring_view s){if(s.empty()||!alphabet(s[0]))return false;int a=alphabet(s[0]);return std::all_of(s.begin(),s.end(),[a](wchar_t c){return alphabet(c)==a;});}
Correction correct_boundary(std::wstring_view input){
 Correction result{std::wstring(input),false};
 // Only bounded text authored by this service, ending in a delimiter.
 if(input.empty()||input.size()>80||input.back()!=L' ')return result;
 auto s=std::wstring(input.substr(0,input.size()-1));if(s.empty())return result;
 auto split=s.find(L' ');std::wstring a,b;
 if(split==std::wstring::npos)b=s;else{a=s.substr(0,split);b=s.substr(split+1);}
 if(!plain_word(b)||(!a.empty()&&!plain_word(a))||allcaps(b))return result;
 auto w=fold(b),p=fold(a);
 if(!a.empty()&&!allcaps(a)&&!is_known(p)&&!is_known(w)&&p.size()>=2&&w.size()>=2&&alphabet(p[0])==alphabet(w[0])&&is_known(p+w)){
   result.text=casing(a,p+w)+L" ";return result;
 }
 if(!a.empty()&&p==w&&dup.count(w)){result.text=a+L" ";return result;}
 std::wstring next=b;
 if(!is_known(w)&&w.size()>=3){auto conv=convert(next,alphabet(w[0]));if(plain_word(conv)&&is_known(fold(conv))){next=conv;result.layout_changed=true;}}
 w=fold(next);
 auto t=typo.find(w);if(t!=typo.end())next=casing(next,t->second);
 w=fold(next);auto g=grammar.find(p+L" "+w);if(g!=grammar.end())next=casing(next,g->second);
 if(w==L"ихний")next=casing(next,L"их");
 w=fold(next);auto y=yo.find(w);if(y!=yo.end())next=casing(next,y->second);
 w=fold(next);
 if(names.count(w)||(next.size()>2&&is_known(w)&&upper(next[0])==next[0]&&upper(next[1])==next[1]&&lower(next[2])==next[2])){next=w;next[0]=upper(next[0]);}
 result.text=(a.empty()?L"":a+(comma(p,fold(next))?L", ":L" "))+next+L" ";return result;
}
}
