//! CybType's dependency-free desktop language core.
//! Pure bounded operations on text explicitly supplied by a trusted caller.
//! No input monitoring, files, network, OS hooks or background state.
#![forbid(unsafe_op_in_unsafe_fn)]
mod lexicon;
use lexicon::{DUP, GRAMMAR, KNOWN, NAMES, TYPO, YO};

pub const MAX_OWNED_UTF16: usize = 80;
pub const MAX_PERSONAL_WORDS: usize = 512;
pub const FLAG_LAYOUT: u32 = 1;
pub const FLAG_CHANGED: u32 = 2;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Mode {
    Off,
    Lite,
    Smart,
}

#[derive(Default, Debug)]
pub struct Personal {
    // All values are normalized on insertion; string and collection size
    // limits also protect embeddings of the portable library.
    exceptions: Vec<String>,
    words: Vec<String>,
    shortcuts: Vec<(String, String)>,
}
impl Personal {
    pub fn add_word(&mut self, word: &str) -> bool {
        insert_word(&mut self.words, word)
    }
    pub fn add_exception(&mut self, word: &str) -> bool {
        insert_word(&mut self.exceptions, word)
    }
    pub fn add_shortcut(&mut self, key: &str, value: &str) -> bool {
        if !plain_word(key) || key.chars().count() > 32 || value.trim().is_empty()
            || value.encode_utf16().count() >= MAX_OWNED_UTF16
            || value.chars().any(|c| c.is_control())
        {
            return false;
        }
        let key = fold(key);
        if matches!(key.as_str(),"constructor"|"prototype") { return false; }
        match self.shortcuts.binary_search_by(|(k,_)|k.as_str().cmp(key.as_str())) {
            Ok(i) => { self.shortcuts[i].1=value.to_owned(); true }
            Err(i) if self.shortcuts.len()<MAX_PERSONAL_WORDS => {
                self.shortcuts.insert(i,(key,value.to_owned())); true
            }
            Err(_) => false,
        }
    }
    fn has_exception(&self,word:&str)->bool {
        self.exceptions.binary_search_by(|w|w.as_str().cmp(word)).is_ok()
    }
    fn has_word(&self,word:&str)->bool {
        self.words.binary_search_by(|w|w.as_str().cmp(word)).is_ok()
    }
    fn shortcut(&self,key:&str)->Option<&str> {
        self.shortcuts.binary_search_by(|(k,_)|k.as_str().cmp(key)).ok()
            .map(|i| self.shortcuts[i].1.as_str())
    }
    fn locked(&self, word: &str) -> bool {
        self.has_exception(word)||self.has_word(word)
    }
}
pub const MAX_CONFIG_BYTES: usize = 64 * 1024;

/// Parse an explicitly user-edited UTF-8 dictionary. There is no learning
/// from typed text and no automatic writing. Invalid lines reject the whole
/// change and return a 1-based line number (0 for invalid encoding/size).
pub fn parse_personal(bytes: &[u8]) -> Result<Personal, u32> {
    if bytes.len() > MAX_CONFIG_BYTES { return Err(0); }
    let text=std::str::from_utf8(bytes).map_err(|_|0u32)?;
    let text=text.strip_prefix('\u{feff}').unwrap_or(text);
    let mut personal=Personal::default();
    for (i,line) in text.lines().enumerate() {
        let line=line.trim();
        if line.is_empty() || line.starts_with('#') { continue; }
        if line.encode_utf16().count()>256 || line.chars().any(|c|c.is_control()) {
            return Err((i+1) as u32);
        }
        let fields:Vec<_>=line.split('|').map(str::trim).collect();
        let ok=match fields.as_slice(){
            ["word"|"слово", word]=>personal.add_word(word),
            ["exception"|"запрет", word]=>personal.add_exception(word),
            ["shortcut"|"сокращение", key, expansion]=>personal.add_shortcut(key, expansion),
            _=>false,
        };
        if !ok { return Err((i+1) as u32); }
    }
    Ok(personal)
}
fn insert_word(list: &mut Vec<String>, word: &str) -> bool {
    if !plain_word(word) || word.encode_utf16().count() > 40 {
        return false;
    }
    let lowered = fold(word);
    match list.binary_search(&lowered) {
        Ok(_) => true,
        Err(i) if list.len()<MAX_PERSONAL_WORDS => { list.insert(i,lowered); true }
        Err(_) => false,
    }
}

#[derive(Debug, PartialEq, Eq)]
pub struct Correction {
    pub text: String,
    pub layout_changed: bool,
}
fn lower(c: char) -> char {
    match c {
        'A'..='Z' | 'А'..='Я' => char::from_u32(c as u32 + 32).unwrap_or(c),
        'Ё' => 'ё',
        _ => c,
    }
}
fn upper(c: char) -> char {
    match c {
        'a'..='z' | 'а'..='я' => char::from_u32(c as u32 - 32).unwrap_or(c),
        'ё' => 'Ё',
        _ => c,
    }
}
fn fold(s: &str) -> String {
    s.chars().map(lower).collect()
}
// The owned-input hot path normally receives lowercase letters. Keep a
// borrowed view in that case, preserving exactly the same RU/EN folding.
fn fold_view(s: &str) -> std::borrow::Cow<'_,str> {
    if s.chars().all(|c| lower(c)==c) {
        std::borrow::Cow::Borrowed(s)
    } else {
        std::borrow::Cow::Owned(fold(s))
    }
}
fn alphabet(c: char) -> u8 {
    match lower(c) {
        'a'..='z' => 1,
        'а'..='я' | 'ё' => 2,
        _ => 0,
    }
}
pub fn plain_word(s: &str) -> bool {
    let mut chars = s.chars();
    let Some(first) = chars.next() else { return false };
    let a = alphabet(first);
    a != 0 && chars.all(|c| alphabet(c) == a)
}
fn contains(items: &[&str], word: &str) -> bool {
    items.binary_search(&word).is_ok()
}
fn find<'a>(items: &'a [(&str, &str)], word: &str) -> Option<&'a str> {
    items.binary_search_by(|(k, _)| k.cmp(&word)).ok().map(|i| items[i].1)
}
fn is_known(word: &str, personal: &Personal) -> bool {
    contains(KNOWN, word) || contains(NAMES, word) || find(YO, word).is_some()
        || personal.has_word(word)
}
fn allcaps(s: &str) -> bool {
    s.chars().count() > 1 && s.chars().all(|c| upper(c) == c)
}
fn capitalize(to: &str) -> String {
    let mut chars = to.chars();
    let Some(c) = chars.next() else { return String::new() };
    let mut s = String::new();
    s.push(upper(c));
    s.push_str(chars.as_str());
    s
}
fn case_like(from: &str, to: &str) -> String {
    match from.chars().next() {
        Some(c) if upper(c) == c => capitalize(to),
        _ => to.to_owned(),
    }
}
const EN: &str = "`qwertyuiop[]asdfghjkl;'zxcvbnm,./";
const RU: &str = "ёйцукенгшщзхъфывапролджэячсмитьбю.";
fn convert(s: &str, source: u8) -> Option<String> {
    let (a,b) = if source == 1 { (EN,RU) } else { (RU,EN) };
    let mut out = String::with_capacity(s.len());
    for c in s.chars() {
        let i = a.chars().position(|v| v == lower(c))?;
        let ch = b.chars().nth(i)?;
        out.push(if upper(c) == c { upper(ch) } else { ch });
    }
    Some(out)
}
// High-confidence two-word punctuation only. In particular "как",
// "потому что", free-standing introductory words, and valid compounds are
// not guessed from a single neighbour. The caller proves both words owned.
fn greeting_comma(a:&str,b:&str)->bool {
    matches!(a,"привет"|"здравствуйте")&&matches!(b,"коллеги"|"друзья"|"ребята")
}
fn additional_comma(a:&str,b:&str)->bool {
    (matches!(b,"где"|"когда"|"почему"|"зачем"|"кто")&&matches!(a,"знаю"|"узнал"|"узнала"|"забыл"|"забыла"|"помню"|"понял"|"поняла"|"понимаю"|"спросил"|"спросила"|"спросили"|"уточнил"|"уточнила"|"уточнили"|"уточни"|"уточните"|"выяснил"|"выяснила"|"выяснили"|"выясни"|"выясните"|"сказал"|"сказала"|"сказали"|"скажи"|"скажите"|"подскажи"|"подскажите"|"расскажи"|"расскажите"|"объяснил"|"объяснила"|"объясните"|"проверил"|"проверила"|"проверь"|"проверьте"))
        || (b=="что"&&matches!(a,"спросила"|"спросили"|"уточнил"|"уточнила"|"уточнили"|"уточни"|"уточните"|"выяснил"|"выяснила"|"выяснили"|"выясни"|"выясните"|"сказали"|"скажи"|"скажите"|"сообщите"|"расскажи"|"расскажите"|"объяснила"|"объясните"|"проверила"|"проверь"|"проверьте"))
        || (matches!(b,"если"|"когда")&&matches!(a,"позвоню"|"напишу"|"отвечу"|"сообщу"|"вернусь"|"проверю"|"спрошу"|"уточню"))
        || (a=="пожалуйста"&&matches!(b,"скажите"|"подскажите"|"уточните"|"проверьте"|"отправьте"|"передайте"|"пришлите"|"напишите"|"ответьте"|"помогите"|"посмотрите"|"объясните"))
        || greeting_comma(a,b)
        || (matches!(a,"да"|"нет")&&matches!(b,"спасибо"|"конечно"))
}
fn comma(a: &str,b: &str) -> bool {
    let before_chto = ["знаю","думаю","думал","сказал","сказала","спросил","сообщила","сообщил","понял","понимаю","вижу","слышу","надеюсь","уверен","уверена","помню","решил","решила","заметил","проверил","объяснил"];
    let before_no = ["хотел","хотела","хочу","пытался","попытался","думал","думала","пробовал","старался","пыталась"];
    let before_if = ["спросил","спросила","приду","позвоню","помогу"];
    let relative = ["дом","человек","файл","документ","программа","город","люди","слово","окно"];
    additional_comma(a,b)
        || (b == "что" && before_chto.contains(&a))
        || (b == "но" && before_no.contains(&a))
        || (b == "если" && before_if.contains(&a))
        || (matches!(b, "который"|"которая"|"которые"|"которое") && relative.contains(&a))
}
fn result(text: String, layout_changed: bool, input: &str) -> Correction {
    if text.encode_utf16().count() > MAX_OWNED_UTF16 {
        return Correction { text: input.to_owned(), layout_changed: false };
    }
    Correction { text, layout_changed }
}
// Separate independently licensed data, not application code. See data/README.md.
// Build-generated immutable, compact byte ranges. Unicode boundaries are
// constructed from original UTF-8 strings by build.rs; safe slicing only.
// No allocation, sorting or parsing on the first Smart lookup.
static FREQUENCY_BLOB: &str = include_str!(concat!(env!("OUT_DIR"), "/frequency-blob.txt"));
include!(concat!(env!("OUT_DIR"), "/frequency-index.rs"));
fn frequency_field(a: u32,b: u32)->&'static str {
    &FREQUENCY_BLOB[a as usize..b as usize]
}
fn frequency_pair_lookup(rows:&[[u32;3]],word:&str)->Option<&'static str> {
    rows.binary_search_by(|r|frequency_field(r[0],r[1]).cmp(word)).ok().map(|i|{
        let r=rows[i];frequency_field(r[1],r[2])
    })
}
fn frequency_layout(word:&str)->Option<&'static str>{
    frequency_pair_lookup(FREQUENCY_LAYOUT,word)
}
fn frequency_typo(word:&str)->Option<&'static str>{
    frequency_pair_lookup(FREQUENCY_TYPO,word)
}
fn frequency_split_lookup(rows:&[[u32;4]],left:&str,right:&str)->Option<&'static str>{
    rows.binary_search_by(|r|(frequency_field(r[0],r[1]),frequency_field(r[1],r[2])).cmp(&(left,right)))
        .ok().map(|i|{let r=rows[i];frequency_field(r[2],r[3])})
}
fn frequency_split(left:&str,right:&str)->Option<&'static str>{
    frequency_split_lookup(FREQUENCY_SPLIT,left,right)
}
fn lite_frequency_split(left:&str,right:&str)->Option<&'static str>{
    frequency_split_lookup(LITE_FREQUENCY_SPLIT,left,right)
}
fn lite_frequency_layout(word:&str)->Option<&'static str>{
    let bytes=word.as_bytes();
    if bytes.len()<LITE_LAYOUT_MIN_BYTES||bytes.len()>LITE_LAYOUT_MAX_BYTES{return None;}
    let first=*bytes.first()?;
    if !first.is_ascii_lowercase()||LITE_LAYOUT_FIRST_MASK&(1u32<<(first-b'a'))==0{return None;}
    frequency_pair_lookup(LITE_FREQUENCY_LAYOUT,word)
}
fn frequency_target(word:&str)->bool{
    FREQUENCY_TARGETS.binary_search_by(|r|frequency_field(r[0],r[1]).cmp(word)).is_ok()
}
/// Explicit technical first tokens, case-sensitive to avoid guessing prose.
pub fn technical_prefix(word:&str)->bool {
    matches!(word,"ssh"|"scp"|"sftp"|"rsync"|"git"|"kubectl"|"docker"|"sudo"|"systemctl"|"journalctl"|"chmod"|"chown"|"iptables"|"apt-get"|"dnf"|"pip3"|"npm"|"npx"|"rustc"|"python3"|"pwsh"|"powershell"|"netsh"|"ipconfig"|"tracert"|"curl"|"wget"|"psql"|"mysql"|"sqlite3"|"regedit"|"robocopy"|"icacls"|"certutil"|"gpg"|"openssl"|"ansible"|"ansible-playbook"|"terraform"|"helm"|"cmake"|"gcc"|"clang"|"SELECT"|"INSERT"|"UPDATE"|"DELETE"|"DROP"|"ALTER"|"TRUNCATE")
}
/// Correct only a bounded, owned one/two-word composition ending with space.
/// Unknown words and non-prose tokens are left untouched. Lite mode does not
/// apply contextual grammar or comma rules. The default has no personal data.
pub fn correct_boundary(input: &str, mode: Mode, personal: &Personal) -> Correction {
    correct_boundary_context(input,mode,personal,true)
}
/// The production composition caller has no positive sentence-start proof.
/// Suppress only the ambiguous greeting/vocative comma, not lexical repairs
/// or other exact punctuation. The historical bounded lexical API is unchanged.
pub fn correct_noninitial_boundary(input:&str,mode:Mode,personal:&Personal)->Correction {
    correct_boundary_context(input,mode,personal,false)
}
fn correct_boundary_context(input: &str, mode: Mode, personal: &Personal, greeting_allowed:bool) -> Correction {
    let unchanged = || Correction { text: input.to_owned(), layout_changed: false };
    if mode == Mode::Off || input.encode_utf16().count() > MAX_OWNED_UTF16 {
        return unchanged();
    }
    let Some(s) = input.strip_suffix(' ') else { return unchanged() };
    if s.is_empty() || s.starts_with(' ') {
        // A bounded owned composition must start with an ordinary word.
        // Never reinterpret leading whitespace as an empty first word.
        return unchanged();
    }
    let (a,b) = s.split_once(' ').unwrap_or(("",s));
    if !a.is_empty() && technical_prefix(a) { return unchanged(); }
    if !plain_word(b) || (!a.is_empty() && !plain_word(a)) {
        return unchanged();
    }
    let (p,w) = (fold_view(a),fold_view(b));
    if personal.locked(&w) {
        return unchanged();
    }
    if let Some(expansion) = personal.shortcut(&w) {
        let out = if a.is_empty() { format!("{expansion} ") } else { format!("{a} {expansion} ") };
        return result(out,false,input);
    }
    if allcaps(b) { return unchanged(); }
    if !a.is_empty() && !personal.locked(&p) && !allcaps(a) && !is_known(&p,personal)
        && !is_known(&w,personal) && personal.shortcut(&p).is_none() && p.chars().count() >= 2 && w.chars().count() >= 2
        && p.chars().next().map(alphabet) == w.chars().next().map(alphabet)
    {
        let joined = format!("{p}{w}");
        let known_join = is_known(&joined,personal);
        let exact_split = if !known_join&&p.chars().count()>=3&&w.chars().count()>=3 {
            if mode==Mode::Smart {frequency_split(&p,&w)} else {lite_frequency_split(&p,&w)}
        } else {None};
        if (known_join||exact_split==Some(joined.as_str())) && !personal.has_exception(&joined) {
            return result(format!("{} ",case_like(a,&joined)),false,input);
        }
    }
    if !a.is_empty() && !personal.locked(&p) && p == w && contains(DUP,&w) {
        return result(format!("{a} "),false,input);
    }
    let mut next = b.to_owned();
    let mut layout = false;
    // Independently measured ambiguous source forms must remain literal.
    let source_veto=matches!(w.as_ref(),"рук"|"tot"|"nen");
    let source_known = is_known(&w,personal);
    if !source_veto && !source_known && w.chars().count() >= 3 {
        if let Some(conv) = convert(b,w.chars().next().map_or(0,alphabet)) {
            let f = fold_view(&conv);
            if plain_word(&conv) && is_known(&f,personal) && !personal.has_exception(&f) {
                next = conv;
                layout = true;
            } else if w.chars().count()>=4 && plain_word(&conv) && !is_known(&f,personal)
                && find(TYPO,&w).is_none() && !personal.locked(&f) && personal.shortcut(&f).is_none() {
                // A narrow combined correction: the exact opposite-layout
                // spelling must itself be an existing curated typo. No fuzzy
                // search over unknown words and no override of direct typos.
                if let Some(t)=find(TYPO,&f) {
                    if plain_word(t) && t.chars().next().map(alphabet)==f.chars().next().map(alphabet)
                        && (contains(KNOWN,t)||contains(NAMES,t)||find(YO,t).is_some())
                        && !personal.has_exception(t) {
                        next=case_like(&conv,t);layout=true;
                    }
                }
            }
        }
    }
    // Independent frequency pairs never supersede an existing exact rule
    // or direct raw typo. Lite checks only the small audited static subset.
    if !source_veto&&!layout&&!source_known&&find(TYPO,&w).is_none(){
        let candidate=if mode==Mode::Smart {frequency_layout(&w)} else {lite_frequency_layout(&w)};
        if let Some(t)=candidate{
            if plain_word(t)&&t.chars().next().map(alphabet)!=w.chars().next().map(alphabet)
                && find(TYPO,t).is_none()&&!personal.has_exception(t){
                next=case_like(b,t);layout=true;
            }
        }
    }
    let w = fold_view(&next);
    if let Some(t) = find(TYPO,&w) {
        if !personal.locked(&w) && !personal.has_exception(t) { next = case_like(&next,t); }
    } else if mode==Mode::Smart&&!layout&&!source_veto&&!is_known(&w,personal) {
        // Only a unique adjacent-swap, repeated-letter, missing-letter or extra-neighbor candidate prevalidated against the
        // full independent same-language corpus and our curated dictionary.
        if let Some(t)=frequency_typo(&w){
            if !frequency_target(&w)&&contains(KNOWN,t)&&!personal.has_exception(t)&&!personal.locked(&w)
                && t.chars().next().map(alphabet)==w.chars().next().map(alphabet) {
                next=case_like(&next,t);
            }
        }
    }
    let w = fold_view(&next);
    if mode == Mode::Smart && !personal.locked(&w) {
        let their = w == "ихний";
        if !a.is_empty() {
            if let Some(g) = find(GRAMMAR,&format!("{p} {w}")) {
                if !personal.locked(&p) && !personal.has_exception(g) { next = case_like(&next,g); }
            }
        }
        if their && !personal.has_exception("их") {
            next = case_like(&next,"их");
        }
    }
    let y_fold = fold_view(&next);
    if let Some(y) = find(YO,&y_fold) {
        if !personal.locked(&y_fold) && !personal.has_exception(y) { next = case_like(&next,y); }
    }
    let f = fold_view(&next);
    let mut chars = next.chars();
    let awkward = match (chars.next(),chars.next(),chars.next()) {
        (Some(a),Some(b),Some(c)) => upper(a)==a && upper(b)==b && lower(c)==c && chars.all(|ch| lower(ch)==ch) && is_known(&f,personal),
        _ => false,
    };
    if !personal.locked(&f) && (contains(NAMES,&f) || awkward) {
        next = capitalize(&f);
    }
    let final_fold = fold_view(&next);
    let sep = if mode == Mode::Smart && !personal.locked(&p) && !personal.locked(&final_fold) && comma(&p,&final_fold) && (greeting_allowed||!greeting_comma(&p,&final_fold)) { ", " } else { " " };
    let text = if a.is_empty() { format!("{next} ") } else { format!("{a}{sep}{next} ") };
    result(text,layout,input)
}
/// A conservative known prose token. This query sees only caller-owned
/// text, never an old document prefix. Personal words, exceptions and
/// shortcuts override the built-in dictionary; code starters are ambiguous.
pub fn sentence_prose_word(word:&str,personal:&Personal)->bool {
    if !plain_word(word)||word.encode_utf16().count()>40||technical_prefix(word){return false;}
    let f=fold(word);
    !personal.locked(&f)&&personal.shortcut(&f).is_none()
        &&(is_known(&f,personal)||frequency_target(&f))&&!matches!(f.as_str(),"const"|"let"|"var"|"function"|"class"|
        "import"|"export"|"def"|"from"|"return"|"select"|"insert"|"update"|"delete"|
        "public"|"private"|"static"|"print"|"type"|"use")
}
/// The caller must positively establish an empty ordinary text store before
/// the first character is typed. Only a known, same-alphabet prose word is
/// capitalized; no arbitrary previous text is read, and layout transitions
/// retain their original case contract.
pub fn correct_initial_boundary(input:&str,mode:Mode,personal:&Personal)->Correction {
    if input.strip_suffix(' ').is_some_and(technical_prefix){return result(input.to_owned(),false,input);}
    let corrected=correct_boundary(input,mode,personal);
    if mode!=Mode::Smart || corrected.layout_changed { return corrected; }
    let Some(raw)=input.strip_suffix(' ') else { return corrected };
    let Some(word)=corrected.text.strip_suffix(' ') else { return corrected };
    if !plain_word(word)||personal.locked(&fold(word)) {return corrected;}
    if plain_word(raw) {
        if personal.locked(&fold(raw))||personal.shortcut(&fold(raw)).is_some(){return corrected;}
    } else {
        // The caller already proved the fresh sentence start; allow only an
        // exact new two-piece split repair to become one initial word. The
        // ordinary split path and all other multi-token grammar/shortcuts
        // retain their previous case policy. Never inspect a prior range.
        let Some((left,right))=raw.split_once(' ') else{return corrected;};
        if !plain_word(left)||!plain_word(right)||technical_prefix(left){return corrected;}
        let (a,b,target)=(fold_view(left),fold_view(right),fold_view(word));
        if personal.locked(&a)||personal.locked(&b)||personal.shortcut(&a).is_some()||
           personal.shortcut(&b).is_some()||allcaps(left)||allcaps(right)||
           frequency_split(&a,&b)!=Some(target.as_ref()){return corrected;}
    }
    if !sentence_prose_word(word,personal) { return corrected; }
    let upper=capitalize(word);
    if personal.has_exception(&fold(&upper)){return corrected;}
    result(format!("{upper} "),false,input)
}
/// Word's native editing path has a stricter, equal-length single-token
/// contract. It admits dictionary layout, spelling, ё, and capitalization
/// repairs, but never expands shortcuts or rewrites neighboring text.
pub fn correct_word_boundary(input: &str, mode: Mode, personal: &Personal) -> Correction {
    let unchanged = || Correction { text: input.to_owned(), layout_changed: false };
    let Some(word) = input.strip_suffix(' ') else { return unchanged() };
    if !(2..=40).contains(&word.encode_utf16().count()) || !plain_word(word) {
        return unchanged();
    }
    let folded = fold(word);
    if personal.shortcut(&folded).is_some() { return unchanged(); }
    let corrected = correct_boundary(input,mode,personal);
    let Some(after) = corrected.text.strip_suffix(' ') else { return unchanged() };
    if corrected.text.encode_utf16().count()!=input.encode_utf16().count()
        || !plain_word(after) || corrected.text==input {
        return unchanged();
    }
    let crossed = word.chars().next().map(alphabet)!=after.chars().next().map(alphabet);
    if crossed!=corrected.layout_changed { return unchanged(); }
    corrected
}
/// Conservative local prefix suggestions only. The caller must display a
/// suggestion and require an explicit acceptance; this never edits text.
pub fn suggest(prefix: &str, personal: &Personal) -> Vec<String> {
    if !plain_word(prefix) || prefix.chars().count() < 3 || prefix.encode_utf16().count() > 40 {
        return Vec::new();
    }
    let prefix = fold_view(prefix);
    if personal.locked(&prefix) { return Vec::new(); }
    // Both lexicons are sorted. Restrict lookup to the contiguous prefix
    // ranges and retain only the three best unique matches. Ranking and
    // exclusion checks stay identical; this is only an allocation optimization.
    let key=prefix.as_ref();
    let base=KNOWN.partition_point(|word| *word<key);
    let custom=personal.words.partition_point(|word| word.as_str()<key);
    let candidates=KNOWN[base..].iter().copied().take_while(|word|word.starts_with(key))
        .chain(personal.words[custom..].iter().map(String::as_str).take_while(|word|word.starts_with(key)));
    let mut best:[Option<(&str,usize)>;3]=[None;3];
    for word in candidates {
        if word==key||personal.has_exception(word)||best.iter().flatten().any(|(w,_)|*w==word){continue;}
        let rank=(word,word.chars().count());
        if let Some(position)=best.iter().position(|entry|entry.map_or(true,|(w,n)|(rank.1,rank.0)<(n,w))){
            for i in (position+1..best.len()).rev(){best[i]=best[i-1];}
            best[position]=Some(rank);
        }
    }
    best.into_iter().flatten().map(|(word,_)|word.to_owned()).collect()
}

/// Bounded UTF-16 ABI; returns number of output UTF-16 units, -1 on invalid
/// input/capacity/panic. Output and flags are only written upon success.
/// # Safety
/// Caller provides aligned non-null pointers valid for input_len and
/// output_capacity UTF-16 units and one u32 respectively, all disjoint.
/// No pointer is retained. The caller owns buffers and never frees Rust data.
#[no_mangle]
pub unsafe extern "C" fn cybtype_correct_utf16(
    input: *const u16,
    input_len: u32,
    output: *mut u16,
    output_capacity: u32,
    mode: u32,
    flags: *mut u32,
) -> i32 {
    // SAFETY: this wrapper passes the caller's validated ABI buffers through.
    unsafe { correct_ffi(input,input_len,output,output_capacity,mode,flags,&Personal::default(),0) }
}
unsafe fn correct_ffi(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,mode:u32,
    flags:*mut u32,personal:&Personal,policy:u8,
)->i32 {
    if input.is_null() || output.is_null() || flags.is_null()
        || input_len as usize > MAX_OWNED_UTF16
        || output_capacity as usize > MAX_OWNED_UTF16
        || (input as usize)%std::mem::align_of::<u16>() != 0
        || (output as usize)%std::mem::align_of::<u16>() != 0
        || (flags as usize)%std::mem::align_of::<u32>() != 0
    {
        return -1;
    }
    let mode = match mode { 0=>Mode::Off, 1=>Mode::Lite, 2=>Mode::Smart, _=>return -1 };
    let attempt = std::panic::catch_unwind(|| {
        // SAFETY: caller provides readable aligned input per ABI contract.
        let source = unsafe { std::slice::from_raw_parts(input,input_len as usize) };
        let text = String::from_utf16(source).ok()?;
        let corrected = match policy { 1=>correct_word_boundary(&text,mode,personal),2=>correct_initial_boundary(&text,mode,personal),3=>correct_noninitial_boundary(&text,mode,personal),_=>correct_boundary(&text,mode,personal) };
        let changed = corrected.text != text;
        let mut units = [0u16; MAX_OWNED_UTF16];
        let mut n = 0usize;
        for ch in corrected.text.encode_utf16() {
            if n >= output_capacity as usize { return None; }
            units[n]=ch; n+=1;
        }
        let bits = (if corrected.layout_changed { FLAG_LAYOUT } else { 0 })
            | (if changed { FLAG_CHANGED } else { 0 });
        Some((units,n,bits))
    });
    let Ok(Some((units,n,bits)))=attempt else { return -1 };
    // SAFETY: caller provides writable non-overlapping aligned output/flags.
    unsafe { std::ptr::copy_nonoverlapping(units.as_ptr(),output,n); flags.write(bits); }
    n as i32
}

/// Allocates an opaque, immutable parsed dictionary for the native adapter.
/// Error is a 1-based invalid line, or 0 for invalid input/encoding.
/// # Safety
/// Caller provides a read-only buffer of len bytes and one writable u32.
#[no_mangle]
pub unsafe extern "C" fn cybtype_personal_parse(
    bytes:*const u8,len:u32,error:*mut u32,
)->*mut Personal {
    if bytes.is_null() || error.is_null() || len as usize>MAX_CONFIG_BYTES ||
       (error as usize)%std::mem::align_of::<u32>()!=0 {
        return std::ptr::null_mut();
    }
    let attempt=std::panic::catch_unwind(||{
        // SAFETY: caller provides a readable byte buffer for the duration.
        parse_personal(unsafe{std::slice::from_raw_parts(bytes,len as usize)})
    });
    let (ptr,line)=match attempt{
        Ok(Ok(p))=>(Box::into_raw(Box::new(p)),0),
        Ok(Err(line))=>(std::ptr::null_mut(),line),
        Err(_)=>(std::ptr::null_mut(),0),
    };
    // SAFETY: caller provides writable aligned error output.
    unsafe{error.write(line)};
    ptr
}
/// # Safety
/// Pointer must be null or the unique, not-yet-released handle from parse.
/// No concurrent calls may use the handle while freeing it.
#[no_mangle]
pub unsafe extern "C" fn cybtype_personal_free(personal:*mut Personal) {
    if !personal.is_null() {
        // SAFETY: ownership of exactly this Rust allocation is returned.
        drop(unsafe{Box::from_raw(personal)});
    }
}
/// # Safety
/// Same buffer contract as cybtype_correct_utf16. Personal is null or a
/// valid immutable handle returned by parse, not freed during this call.
#[no_mangle]
pub unsafe extern "C" fn cybtype_correct_personal_utf16(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,mode:u32,
    flags:*mut u32,personal:*const Personal,
)->i32 {
    let empty=Personal::default();
    // SAFETY: caller guarantees the opaque handle is valid for this call.
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    unsafe{correct_ffi(input,input_len,output,output_capacity,mode,flags,p,0)}
}
/// Equal-length, one-word repair for the guarded Word adapter only.
/// # Safety
/// Same buffer and immutable dictionary contract as cybtype_correct_personal_utf16.
#[no_mangle]
pub unsafe extern "C" fn cybtype_correct_word_utf16(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,mode:u32,
    flags:*mut u32,personal:*const Personal,
)->i32 {
    let empty=Personal::default();
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    unsafe{correct_ffi(input,input_len,output,output_capacity,mode,flags,p,1)}
}
/// Same contract as cybtype_correct_personal_utf16; caller also provides
/// positive empty-document proof before entering this route.
#[no_mangle]
pub unsafe extern "C" fn cybtype_correct_initial_utf16(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,mode:u32,
    flags:*mut u32,personal:*const Personal,
)->i32 {
    let empty=Personal::default();
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    unsafe{correct_ffi(input,input_len,output,output_capacity,mode,flags,p,2)}
}
/// Same bounded FFI contract as cybtype_correct_personal_utf16, but the
/// caller lacks positive sentence-start proof for an ambiguous greeting.
/// # Safety
/// All non-null buffers must be aligned, disjoint, and valid for their declared
/// extents; the optional personal handle must remain valid for this call.
#[no_mangle]
pub unsafe extern "C" fn cybtype_correct_noninitial_utf16(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,mode:u32,
    flags:*mut u32,personal:*const Personal,
)->i32 {
    let empty=Personal::default();
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    unsafe{correct_ffi(input,input_len,output,output_capacity,mode,flags,p,3)}
}
/// A bounded classifier for an explicitly supplied technical prefix.
/// # Safety
/// Caller provides a readable aligned UTF-16 buffer, valid for this call.
/// No pointer is retained.
#[no_mangle]
pub unsafe extern "C" fn cybtype_technical_prefix_utf16(input:*const u16,input_len:u32)->i32 {
    if input.is_null()||input_len==0||input_len>40||(input as usize)%std::mem::align_of::<u16>()!=0{return 0;}
    std::panic::catch_unwind(||{
        let text=String::from_utf16(unsafe{std::slice::from_raw_parts(input,input_len as usize)}).ok();
        text.is_some_and(|x|technical_prefix(&x)) as i32
    }).unwrap_or(0)
}
/// Boolean query for one caller-owned ordinary prose token only.
/// # Safety
/// Caller provides a readable aligned UTF-16 buffer and an optional immutable
/// personal dictionary handle, valid for this call. No pointer is retained.
#[no_mangle]
pub unsafe extern "C" fn cybtype_sentence_prose_utf16(
    input:*const u16,input_len:u32,personal:*const Personal,
)->i32 {
    if input.is_null() || input_len==0 || input_len>40 ||
       (input as usize)%std::mem::align_of::<u16>()!=0 { return 0; }
    let empty=Personal::default();
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    std::panic::catch_unwind(||{
        let text=String::from_utf16(unsafe{std::slice::from_raw_parts(input,input_len as usize)}).ok();
        text.map(|s|sentence_prose_word(&s,p)).unwrap_or(false) as i32
    }).unwrap_or(0)
}
/// Returns the first displayable prefix completion, zero if none, -1 on
/// invalid input. No completion is applied here.
/// # Safety
/// Aligned, non-overlapping buffers as above, and same dictionary contract.
#[no_mangle]
pub unsafe extern "C" fn cybtype_suggest_utf16(
    input:*const u16,input_len:u32,output:*mut u16,output_capacity:u32,
    personal:*const Personal,
)->i32 {
    if input.is_null()||output.is_null()||input_len as usize>MAX_OWNED_UTF16||
       output_capacity as usize>MAX_OWNED_UTF16||
       (input as usize)%std::mem::align_of::<u16>()!=0||
       (output as usize)%std::mem::align_of::<u16>()!=0 { return -1; }
    let empty=Personal::default();
    let p=unsafe{personal.as_ref()}.unwrap_or(&empty);
    let attempt=std::panic::catch_unwind(||{
        let text=String::from_utf16(unsafe{std::slice::from_raw_parts(input,input_len as usize)}).ok()?;
        let suggestions=suggest(&text,p);
        let mut units=[0u16;MAX_OWNED_UTF16];let mut n=0usize;
        if let Some(word)=suggestions.first(){
            let corrected=case_like(&text,word);
            for c in corrected.encode_utf16(){
                if n>=output_capacity as usize{return None;}
                units[n]=c;n+=1;
            }
        }
        Some((units,n))
    });
    let Ok(Some((units,n)))=attempt else{return -1};
    unsafe{std::ptr::copy_nonoverlapping(units.as_ptr(),output,n)};
    n as i32
}

#[cfg(test)]
mod tests {
    use super::*;
    fn smart(s: &str) -> Correction {
        correct_boundary(s,Mode::Smart,&Personal::default())
    }
    #[test]
    fn native_parity() {
        for (source,expected) in [
            ("ghbdtn ","привет "),("руддщ ","hello "),("здра вствуйте ","здравствуйте "),
            ("ПРивет ","Привет "),("спосибо ","спасибо "),("знаю что ","знаю, что "),
            ("он приехала ","он приехал "),("зеленый ","зелёный "),("в в ","в "),
            ("в москве ","в Москве "),("test@example.com ","test@example.com "),
            ("ghbdtn42 ","ghbdtn42 "),("GHBDTN ","GHBDTN "),("руenglish ","руenglish "),
            ("ghbdtn","ghbdtn"),("а неизвестно ","а неизвестно "),("keybo ard ","keyboard "),
            ("hello ","hello "),("знаю что  ","знаю что  "),("спасибо 🙂 ","спасибо 🙂 "),
            (" ghbdtn "," ghbdtn "),(" руддщ "," руддщ "),("  hello ","  hello "),
        ] {
            assert_eq!(smart(source).text,expected,"synthetic case {source}");
        }
        assert!(smart("ghbdtn ").layout_changed);
        assert!(smart("руддщ ").layout_changed);
        assert!(!smart("спосибо ").layout_changed);
        let oversized = format!("{} ","a".repeat(81));
        assert_eq!(smart(&oversized).text,oversized);
    }
    #[test]
    fn prose_boundary_token_policy() {
        let mut p=Personal::default();
        for word in ["hello","world","привет","спасибо","Москва","next"] {
            assert!(sentence_prose_word(word,&p),"{word}");
        }
        for word in ["const","return","http","unknownword","hello.world","мир мир","ghbdtn","123",""] {
            assert!(!sentence_prose_word(word,&p),"{word}");
        }
        assert!(p.add_word("hello"));
        assert!(p.add_exception("привет"));
        assert!(p.add_shortcut("next","following"));
        for word in ["hello","привет","next"] {assert!(!sentence_prose_word(word,&p),"{word}");}
    }
    #[test]
    fn initial_capital_policy() {
        let p=Personal::default();
        for (raw,want) in [("hello ","Hello "),("привет ","Привет "),
            ("превет ","Привет "),("ghbdtn ","привет "),("unknownword ","unknownword "),
            ("const ","const "),("hello world ","hello world "),("HELLO ","HELLO "),
            ("test@example.com ","test@example.com "),(" hello "," hello ")] {
            assert_eq!(correct_initial_boundary(raw,Mode::Smart,&p).text,want,"{raw}");
        }
        assert_eq!(correct_initial_boundary("hello ",Mode::Lite,&p).text,"hello ");
        assert_eq!(correct_initial_boundary("hello ",Mode::Off,&p).text,"hello ");
        let mut p=Personal::default();assert!(p.add_exception("привет"));
        assert!(p.add_word("hello"));assert!(p.add_shortcut("test","other"));
        assert_eq!(correct_initial_boundary("превет ",Mode::Smart,&p).text,"превет ");
        assert_eq!(correct_initial_boundary("hello ",Mode::Smart,&p).text,"hello ");
        assert_eq!(correct_initial_boundary("test ",Mode::Smart,&p).text,"other ");
    }
    #[test]
    fn word_equal_length_policy() {
        let p=Personal::default();
        for mode in [Mode::Smart,Mode::Lite] {
            for (raw,expected,layout) in [
                ("ghbdtn ","привет ",true),("руддщ ","hello ",true),
                ("превет ","привет ",false),("спосибо ","спасибо ",false),
                ("teh ","the ",false),("recieve ","receive ",false),
                ("зеленый ","зелёный ",false),("ПРивет ","Привет ",false),
                ("москва ","Москва ",false),
            ] {
                let r=correct_word_boundary(raw,mode,&p);
                assert_eq!(r.text,expected,"{raw}");
                assert_eq!(r.layout_changed,layout,"{raw}");
                assert_eq!(correct_word_boundary(raw,Mode::Off,&p).text,raw);
            }
            for raw in ["helllo ","здра вствуйте ","ихний ","компютер ",
                        "ghbdtn42 ","ghbdtn@example.com ","GHBDTN ","ghбdtn ",
                        " unknown ","word ","привет","привет  ","е "] {
                assert_eq!(correct_word_boundary(raw,mode,&p).text,raw,"{raw}");
            }
        }
        let mut p=Personal::default();
        assert!(p.add_shortcut("teh","fox")); // even same-length shortcut is excluded
        assert!(p.add_exception("привет"));
        assert!(p.add_word("recieve"));
        for raw in ["teh ","ghbdtn ","превет ","recieve "] {
            assert_eq!(correct_word_boundary(raw,Mode::Smart,&p).text,raw);
        }
    }
    #[test]
    fn modes_and_personal_rules() {
        let p=Personal::default();
        assert_eq!(correct_boundary("знаю что ",Mode::Lite,&p).text,"знаю что ");
        assert_eq!(correct_boundary("ghbdtn ",Mode::Lite,&p).text,"привет ");
        assert_eq!(correct_boundary("он приехала ",Mode::Lite,&p).text,"он приехала ");
        assert_eq!(correct_boundary("ghbdtn ",Mode::Off,&p).text,"ghbdtn ");
        let mut p=Personal::default();
        assert!(p.add_exception("ghbdtn"));
        assert!(p.add_word("Сверхпроверка"));
        assert!(p.add_shortcut("дбр","Добрый день"));
        assert_eq!(correct_boundary("ghbdtn ",Mode::Smart,&p).text,"ghbdtn ");
        assert_eq!(correct_boundary("дбр ",Mode::Smart,&p).text,"Добрый день ");
        assert_eq!(correct_boundary("сверхпроверка ",Mode::Smart,&p).text,"сверхпроверка ");
        assert!(!p.add_shortcut("x","a\nb"));
        assert!(!p.add_word("test@example.org"));
        assert!(p.add_exception("дбр"));
        assert_eq!(correct_boundary("дбр ",Mode::Smart,&p).text,"дбр ");
    }
    #[test]
    fn new_vocabulary_and_conservative_guards() {
        for (src,want) in [
            ("ghjdthrf ","проверка "), ("сооб щение ","сообщение "),
            ("docu ment ","document "), ("mess age ","mess age "),
            ("recieve ","receive "), ("MEssage ","Message "),
            ("MESsage ","MESsage "), ("GHBDTN ","GHBDTN "),
        ] {
            assert_eq!(smart(src).text,want,"synthetic {src}");
        }
        let mut p=Personal::default();
        for exception in ["привет","здравствуйте","приехал","ещё"] {
            assert!(p.add_exception(exception));
        }
        for source in ["ghbdtn ","привте ","здра вствуйте ","он приехала ","еще "] {
            assert_eq!(correct_boundary(source,Mode::Smart,&p).text,source);
        }
        assert!(p.add_shortcut("спс","Спасибо большое"));
        assert_eq!(correct_boundary("СПС ",Mode::Smart,&p).text,"Спасибо большое ");
        assert!(p.add_word("спс"));
        assert_eq!(correct_boundary("СПС ",Mode::Smart,&p).text,"СПС ");
        assert!(!p.add_shortcut("спс","Спасибо\0"));
        assert!(!p.add_shortcut("spс","invalid mixed alphabet"));
        assert!(!p.add_shortcut("constructor","ok"));
        assert!(!p.add_shortcut("abc",&"a".repeat(80)));
        assert!(p.add_shortcut("abc",&"a".repeat(79)));
        assert_eq!(correct_boundary("abc ",Mode::Smart,&p).text,format!("{} ","a".repeat(79)));
    }
    #[test]
    fn expanded_everyday_vocabulary() {
        for line in include_str!("../../tests/layout-vocabulary.tsv").lines() {
            let (raw, word) = line.split_once('\t').expect("valid synthetic pair");
            let input = format!("{raw} ");
            let expected = format!("{word} ");
            let p = Personal::default();
            for mode in [Mode::Smart, Mode::Lite] {
                let got = correct_boundary(&input, mode, &p);
                assert_eq!(got.text, expected, "{raw}");
                assert!(got.layout_changed, "{raw}");
                assert_eq!(correct_boundary(&expected, mode, &p).text, expected);
            }
            assert_eq!(correct_boundary(&input, Mode::Off, &p).text, input);
            for exception in [raw, word] {
                let mut p = Personal::default();
                assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input, Mode::Smart, &p).text, input);
            }
            for protected in [format!("{} ", raw.to_uppercase()), format!("{raw}99 "),
                              format!("{raw}@example.com ")] {
                assert_eq!(smart(&protected).text, protected);
            }
        }
    }
    #[test]
    fn expanded_spelling_and_word_policy() {
        for line in include_str!("../../tests/spelling-vocabulary.tsv").lines() {
            let (raw, word)=line.split_once('\t').expect("synthetic spelling pair");
            let input=format!("{raw} ");
            let expected=format!("{word} ");
            let p=Personal::default();
            for mode in [Mode::Smart,Mode::Lite] {
                assert_eq!(correct_boundary(&input,mode,&p).text,expected,"{raw}");
                let after=correct_word_boundary(&input,mode,&p).text;
                assert_eq!(after.as_str(),if input.encode_utf16().count()==expected.encode_utf16().count(){expected.as_str()}else{input.as_str()},"Word {raw}");
            }
            assert_eq!(correct_boundary(&input,Mode::Off,&p).text,input);
            for exception in [raw,word] {
                let mut p=Personal::default();
                assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            let mut p=Personal::default();
            assert!(p.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            for protected in [format!("{raw}99 "),format!("{raw}@example.com ")] {
                assert_eq!(smart(&protected).text,protected);
            }
        }
        let p=Personal::default();
        for (input,expected) in [("уверен что ","уверен, что "),("пыталась но ","пыталась, но ")] {
            assert_eq!(correct_boundary(input,Mode::Smart,&p).text,expected);
            assert_eq!(correct_boundary(input,Mode::Lite,&p).text,input);
        }
    }
    #[test]
    fn independently_validated_adjacent_swaps_are_smart_only(){
        let mut added=0;
        for line in include_str!("../../data/frequency-transpositions.tsv").lines(){
            let (raw,word)=line.split_once('\t').unwrap();
            assert_eq!(frequency_typo(raw),Some(word));
            assert!(contains(KNOWN,word));
            let letters:Vec<_>=raw.chars().collect();
            assert!((0..letters.len()-1).any(|i|{let mut swapped=letters.clone();swapped.swap(i,i+1);swapped.into_iter().collect::<String>()==word}));
            let input=format!("{raw} ");let expected=format!("{word} ");
            let p=Personal::default();
            let lite=correct_boundary(&input,Mode::Lite,&p);
            let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text!=input||smart.text!=expected{continue;}
            added+=1;assert!(!smart.layout_changed);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,expected);
            for ex in [raw,word]{
                let mut personal=Personal::default();assert!(personal.add_exception(ex));
                assert_eq!(correct_boundary(&input,Mode::Smart,&personal).text,input);
            }
            let mut personal=Personal::default();assert!(personal.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&personal).text,input);
            for protected in [format!("{raw}99 "),format!("{raw}@example.invalid "),format!("{} ",raw.to_uppercase()),format!("git {raw} ")]{
                assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
            }
        }
        assert!(added>=2500,"new conservative swaps {added}");
    }
    #[test]
    fn unique_repeated_letters_preserve_lite_and_word_policy(){
        let mut added=0;
        for line in include_str!("../../data/frequency-repeats.tsv").lines(){
            let (raw,word)=line.split_once('\t').unwrap();
            assert_eq!(frequency_typo(raw),Some(word));
            let letters:Vec<char>=raw.chars().collect();
            assert!((0..letters.len()-1).any(|i|letters[i]==letters[i+1]&&{
                let mut candidate=letters.clone();candidate.remove(i);candidate.iter().collect::<String>()==word
            }));
            let input=format!("{raw} ");let expected=format!("{word} ");
            let p=Personal::default();
            let lite=correct_boundary(&input,Mode::Lite,&p);let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text!=input||smart.text!=expected{continue;}
            added+=1;
            assert!(!smart.layout_changed);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,input);
            for exception in [raw,word]{
                let mut p=Personal::default();assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            let mut custom=Personal::default();assert!(custom.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&custom).text,input);
            assert_eq!(correct_boundary(&format!("git {input}"),Mode::Smart,&p).text,format!("git {input}"));
            for protected in [format!("{raw}99 "),format!("{raw}@example.invalid "),format!("{} ",raw.to_uppercase())]{
                assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
            }
        }
        assert!(added>=3000,"new conservative repeats {added}");
    }
    #[test]
    fn unique_missing_internal_letters_preserve_lite_and_word_policy(){
        let mut added=0;
        for line in include_str!("../../data/frequency-missing.tsv").lines(){
            let (raw,word)=line.split_once('\t').unwrap();
            assert_eq!(frequency_typo(raw),Some(word));
            let letters:Vec<char>=word.chars().collect();
            assert!((1..letters.len()-1).any(|i|{let mut candidate=letters.clone();
                candidate.remove(i);candidate.iter().collect::<String>()==raw}));
            let input=format!("{raw} ");let expected=format!("{word} ");
            let p=Personal::default();
            let lite=correct_boundary(&input,Mode::Lite,&p);let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text!=input||smart.text!=expected{continue;}
            added+=1;
            assert!(!smart.layout_changed);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,input);
            for exception in [raw,word]{
                let mut p=Personal::default();assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            let mut custom=Personal::default();assert!(custom.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&custom).text,input);
            assert_eq!(correct_boundary(&format!("git {input}"),Mode::Smart,&p).text,format!("git {input}"));
            for protected in [format!("{raw}99 "),format!("{raw}@example.invalid "),format!("{} ",raw.to_uppercase())]{
                assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
            }
        }
        assert!(added>=1750,"new conservative missing letters {added}");
    }
    #[test]
    fn exact_extra_neighbor_letters_preserve_lite_and_word_policy(){
        let mut added=0;
        let mut total=0;
        for line in include_str!("../../data/frequency-insertions.tsv").lines(){
            total+=1;
            let (raw,word)=line.split_once('\t').unwrap();
            assert_eq!(frequency_typo(raw),Some(word));
            let letters:Vec<char>=raw.chars().collect();
            assert!((1..letters.len()-1).any(|i|{let mut candidate=letters.clone();
                let extra=candidate.remove(i);
                extra!=letters[i-1]&&extra!=letters[i+1]&&candidate.iter().collect::<String>()==word}));
            let input=format!("{raw} ");let expected=format!("{word} ");
            let p=Personal::default();
            let lite=correct_boundary(&input,Mode::Lite,&p);let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text!=input||smart.text!=expected{continue;}
            added+=1;
            assert!(!smart.layout_changed);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,input);
            for exception in [raw,word]{
                let mut p=Personal::default();assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            let mut custom=Personal::default();assert!(custom.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&custom).text,input);
            assert_eq!(correct_boundary(&format!("git {input}"),Mode::Smart,&p).text,format!("git {input}"));
            for protected in [format!("{raw}99 "),format!("{raw}@example.invalid "),format!("{} ",raw.to_uppercase())]{
                assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
            }
        }
        assert_eq!(total,2267);
        assert!(added>=2200,"new conservative extra neighbor letters {added}");
    }
    #[test]
    fn audited_compact_lite_subset_respects_explicit_guards(){
        let p=Personal::default();
        assert_eq!(LITE_FREQUENCY_LAYOUT.len(),10);
        assert_eq!(LITE_FREQUENCY_SPLIT.len(),17);
        for r in LITE_FREQUENCY_LAYOUT {
            let raw=frequency_field(r[0],r[1]);let target=frequency_field(r[1],r[2]);
            assert_eq!(frequency_layout(raw),Some(target));
            assert_eq!(lite_frequency_layout(raw),Some(target));
            let input=format!("{raw} ");let expected=format!("{target} ");
            let result=correct_boundary(&input,Mode::Lite,&p);
            assert_eq!(result.text,expected);assert!(result.layout_changed);
            for exception in [raw,target] {
                let mut personal=Personal::default();assert!(personal.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Lite,&personal).text,input);
            }
            let mut custom=Personal::default();assert!(custom.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Lite,&custom).text,input);
            for protected in [format!("git {input}"),format!("{} ",raw.to_uppercase()),format!("{raw}@example.invalid ")]{
                assert_eq!(correct_boundary(&protected,Mode::Lite,&p).text,protected);
            }
        }
        for r in LITE_FREQUENCY_SPLIT {
            let a=frequency_field(r[0],r[1]);let b=frequency_field(r[1],r[2]);let target=frequency_field(r[2],r[3]);
            assert_eq!(frequency_split(a,b),Some(target));
            let input=format!("{a} {b} ");let expected=format!("{target} ");
            let result=correct_boundary(&input,Mode::Lite,&p);
            assert_eq!(result.text,expected);assert!(!result.layout_changed);
            assert_eq!(correct_word_boundary(&input,Mode::Lite,&p).text,input);
            for exception in [a,b,target] {
                let mut personal=Personal::default();assert!(personal.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Lite,&personal).text,input);
            }
            for protected in [format!("git {input}"),format!("{a}  {b} "),format!("{} {} ",a.to_uppercase(),b.to_uppercase())]{
                assert_eq!(correct_boundary(&protected,Mode::Lite,&p).text,protected);
            }
        }
        // The large independent corpus remains Smart-only except for this subset.
        assert_eq!(correct_boundary("unde rstand ",Mode::Lite,&p).text,"unde rstand ");
        for missed in ["","a","unknown","пример","HELLO","alphabet","jjjjjjjjjjjjjjjjjjjjjjj"]{
            assert_eq!(lite_frequency_layout(missed),None);
        }
    }
    #[test]
    fn exact_frequency_split_pairs_preserve_lite_and_exceptions(){
        let mut added=0;
        for line in include_str!("../../data/frequency-splits.tsv").lines(){
            let (left,rest)=line.split_once('\t').unwrap();let (right,word)=rest.split_once('\t').unwrap();
            assert_eq!(frequency_split(left,right),Some(word));
            assert_eq!(format!("{left}{right}"),word);
            let input=format!("{left} {right} ");let expected=format!("{word} ");
            let p=Personal::default();
            let lite=correct_boundary(&input,Mode::Lite,&p);let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text!=input||smart.text!=expected{continue;}
            added+=1;
            assert!(!smart.layout_changed);
            assert_eq!(correct_boundary(&format!("{left} "),Mode::Smart,&p).text,format!("{left} "));
            assert_eq!(correct_initial_boundary(&input,Mode::Smart,&p).text,format!("{} ",capitalize(word)));
            assert_eq!(correct_initial_boundary(&input,Mode::Lite,&p).text,input);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,input);
            for exception in [left,right,word]{
                let mut p=Personal::default();assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            for custom in [left,right]{
                let mut p=Personal::default();assert!(p.add_word(custom));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            for protected in [format!("{left}  {right} "),format!("{left}99 {right} "),format!("{left} {right}@example.invalid "),format!("{} {} ",left.to_uppercase(),right.to_uppercase()),format!("git {input}")]{
                assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
            }
        }
        assert!(added>=3300,"new conservative splits {added}");
    }
    #[test]
    fn separate_frequency_data_exact_pairs_and_smart_only_new_coverage(){
        let pairs:Vec<_>=include_str!("../../data/frequency-layout.tsv").lines().map(|line|line.split_once('\t').unwrap()).collect();
        assert_eq!(FREQUENCY_LAYOUT.len(),pairs.len());
        assert_eq!(pairs.len(),5103);
        assert!(pairs.windows(2).all(|p|p[0].0<p[1].0));
        let p=Personal::default();
        let mut new_pairs=0;
        for (i,&(raw,word)) in pairs.iter().enumerate() {
            let r=FREQUENCY_LAYOUT[i];
            assert_eq!((frequency_field(r[0],r[1]),frequency_field(r[1],r[2])),(raw,word));
            assert!(frequency_target(word));
            assert_eq!(frequency_layout(raw),Some(word));
            assert!(plain_word(raw)&&plain_word(word));
            assert_eq!(convert(raw,raw.chars().next().map_or(0,alphabet)).as_deref(),Some(word));
            let input=format!("{raw} ");let expected=format!("{word} ");
            let lite=correct_boundary(&input,Mode::Lite,&p);
            let smart=correct_boundary(&input,Mode::Smart,&p);
            if lite.text==input&&smart.text==expected{
                assert!(smart.layout_changed);
                new_pairs+=1;
                for ex in [raw,word]{
                    let mut personal=Personal::default();assert!(personal.add_exception(ex));
                    assert_eq!(correct_boundary(&input,Mode::Smart,&personal).text,input);
                }
                let mut personal=Personal::default();assert!(personal.add_word(raw));
                assert_eq!(correct_boundary(&input,Mode::Smart,&personal).text,input);
                assert_eq!(correct_boundary(&format!("git {input}"),Mode::Smart,&p).text,format!("git {input}"));
                for protected in [format!("{raw}99 "),format!("{raw}@example.invalid "),format!("{} ",raw.to_uppercase())]{
                    assert_eq!(correct_boundary(&protected,Mode::Smart,&p).text,protected);
                }
            }
        }
        assert!(new_pairs>=4500,"new conservative pairs {new_pairs}");
        for word in ["рук ","tot ","nen "] {
            assert_eq!(correct_boundary(word,Mode::Smart,&p).text,word);
            assert_eq!(correct_boundary(word,Mode::Lite,&p).text,word);
        }
    }
    #[test]
    fn exact_combined_layout_and_typo_preserves_policy() {
        for line in include_str!("../../tests/combined-layout.tsv").lines(){
            let mut columns=line.split('\t');
            let raw=columns.next().unwrap();let mid=columns.next().unwrap();let word=columns.next().unwrap();
            assert!(columns.next().is_none());
            let input=format!("{raw} ");let expected=format!("{word} ");
            let p=Personal::default();
            for mode in [Mode::Smart,Mode::Lite]{
                let got=correct_boundary(&input,mode,&p);
                assert_eq!(got.text,expected,"{raw}");
                assert!(got.layout_changed,"{raw}");
                let after=correct_word_boundary(&input,mode,&p);
                assert_eq!(after.text.as_str(),if input.encode_utf16().count()==expected.encode_utf16().count(){expected.as_str()}else{input.as_str()});
            }
            assert_eq!(correct_boundary(&input,Mode::Off,&p).text,input);
            for exception in [raw,mid,word]{
                let mut p=Personal::default();
                assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input,"{exception}");
            }
            let mut p=Personal::default();assert!(p.add_word(raw));
            assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            for protected in [format!("{} ",raw.to_uppercase()),format!("{raw}99 "),format!("{raw}@example.invalid ")]{
                assert_eq!(smart(&protected).text,protected);
            }
        }
    }
    #[test]
    fn production_noninitial_context_vetoes_only_ambiguous_greetings(){
        let p=Personal::default();
        let mut vetoes=0;
        for line in include_str!("../../tests/punctuation-new.tsv").lines(){
            let (left,right)=line.split_once('\t').unwrap();
            let input=format!("{left} {right} ");
            let expected=format!("{left}, {right} ");
            let greeting=greeting_comma(left,right);
            assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,expected);
            assert_eq!(correct_initial_boundary(&input,Mode::Smart,&p).text,expected);
            assert_eq!(correct_noninitial_boundary(&input,Mode::Smart,&p).text.as_str(),if greeting{input.as_str()}else{expected.as_str()});
            if greeting{vetoes+=1;}
            for mode in [Mode::Lite,Mode::Off]{assert_eq!(correct_noninitial_boundary(&input,mode,&p).text,input);}
        }
        assert_eq!(vetoes,6);
        let mixed=correct_noninitial_boundary("спросил ult ",Mode::Smart,&p);
        assert_eq!(mixed.text,"спросил, где ");assert!(mixed.layout_changed);
        let fixed=correct_noninitial_boundary("hello ghbdtn ",Mode::Smart,&p);
        assert_eq!(fixed.text,"hello привет ");assert!(fixed.layout_changed);
        for input in ["Привет коллеги ","здравствуйте друзья ","git привет ","привет@example.invalid коллеги "]{
            assert_eq!(correct_noninitial_boundary(input,Mode::Smart,&p).text,input);
        }
    }
    #[test]
    fn extra_contextual_commas_are_bounded_and_respect_personal_rules(){
        let p=Personal::default();
        for line in include_str!("../../tests/punctuation-new.tsv").lines(){
            let (left,right)=line.split_once('\t').unwrap();
            let input=format!("{left} {right} ");let expected=format!("{left}, {right} ");
            assert!(additional_comma(left,right));
            assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,expected,"{input}");
            assert_eq!(correct_boundary(&input,Mode::Lite,&p).text,input);
            assert_eq!(correct_boundary(&input,Mode::Off,&p).text,input);
            assert_eq!(correct_word_boundary(&input,Mode::Smart,&p).text,input);
            for exception in [left,right]{
                let mut p=Personal::default();assert!(p.add_exception(exception));
                assert_eq!(correct_boundary(&input,Mode::Smart,&p).text,input);
            }
            assert_eq!(correct_boundary(&format!("git {input}"),Mode::Smart,&p).text,format!("git {input}"));
            let already=format!("{left}, {right} ");
            assert_eq!(correct_boundary(&already,Mode::Smart,&p).text,already);
        }
        assert_eq!(correct_boundary("cghjcbk ",Mode::Smart,&p).text,"спросил ");
        let mixed=correct_boundary("спросил ult ",Mode::Smart,&p);
        assert_eq!(mixed.text,"спросил, где ");
        assert!(mixed.layout_changed);
        for input in ["потому что ","так как ","привет всем ","да здравствует ","спасибо большое ",
            "нет времени ","может быть ","конечно же ","знаю как ","пожалуйста ","hello world ",
            "скажи что-нибудь ","проверьте где99 "]{
            assert_eq!(correct_boundary(input,Mode::Smart,&p).text,input,"{input}");
        }
    }
    #[test]
    fn technical_prefixes_do_not_repair_owned_command_fragments() {
        let p=Personal::default();
        for word in include_str!("../../tests/technical-prefix.tsv").lines(){
            assert!(technical_prefix(word),"{word}");
            let input=format!("{word} ghbdtn ");
            let first=format!("{word} ");
            for mode in [Mode::Smart,Mode::Lite,Mode::Off]{
                assert_eq!(correct_boundary(&input,mode,&p).text,input);
                assert_eq!(correct_initial_boundary(&first,mode,&p).text,first);
            }
            assert!(!sentence_prose_word(word,&p));
        }
        for word in ["Git","cargo","make","cat","select","hello","привет"]{
            assert!(!technical_prefix(word));
        }
        assert_eq!(correct_boundary("hello ghbdtn ",Mode::Smart,&p).text,"hello привет ");
    }
    #[test]
    fn full_sorted_personal_dictionary_preserves_policy() {
        let mut p=Personal::default();
        for i in (0..MAX_PERSONAL_WORDS).rev() {
            let suffix=format!("{}{}{}",(b'a'+(i/676) as u8) as char,(b'a'+((i/26)%26) as u8) as char,(b'a'+(i%26) as u8) as char);
            assert!(p.add_word(&format!("custom{suffix}")));
            assert!(p.add_exception(&format!("except{suffix}")));
            assert!(p.add_shortcut(&format!("key{suffix}"),"expanded"));
        }
        assert!(!p.add_word("overflow"));
        assert!(!p.add_exception("overflow"));
        assert!(!p.add_shortcut("overflow","expanded"));
        assert!(p.add_word("CUSTOMAAA"));
        assert!(p.add_exception("EXCEPTAAA"));
        assert!(p.add_shortcut("KEYAAA","revised"));
        assert_eq!(correct_boundary("keyaaa ",Mode::Smart,&p).text,"revised ");
        assert_eq!(correct_boundary("keyaat ",Mode::Lite,&p).text,"expanded ");
        assert_eq!(correct_boundary("ghbdtn ",Mode::Smart,&p).text,"привет ");
        assert!(p.has_word("customaaa"));
        assert!(p.has_exception("exceptaaa"));
        assert_eq!(p.shortcut("keyaaa"),Some("revised"));
        assert!(p.words.windows(2).all(|pair|pair[0]<pair[1]));
        assert!(p.exceptions.windows(2).all(|pair|pair[0]<pair[1]));
        assert!(p.shortcuts.windows(2).all(|pair|pair[0].0<pair[1].0));
    }
    #[test]
    fn prefix_index_matches_original_rank_and_exceptions() {
        fn old(prefix:&str,personal:&Personal)->Vec<String>{
            if !plain_word(prefix)||prefix.chars().count()<3||prefix.encode_utf16().count()>40{return Vec::new();}
            let prefix=fold(prefix);
            if personal.locked(&prefix){return Vec::new();}
            let mut found:Vec<&str>=KNOWN.iter().copied().chain(personal.words.iter().map(String::as_str))
                .filter(|s|s.starts_with(&prefix)&&*s!=prefix&&!personal.has_exception(s)).collect();
            found.sort_unstable_by(|a,b|a.chars().count().cmp(&b.chars().count()).then_with(||a.cmp(b)));
            found.dedup();found.into_iter().take(3).map(str::to_owned).collect()
        }
        let empty=Personal::default();let mut configured=Personal::default();
        for word in ["достоверность","достопримечательность","достойный","keyboard","keyboards","keyframe","keyboardcustom","процесс","процессор","программа","прочитано","программирование"]{
            assert!(configured.add_word(word));
        }
        for word in ["достоверность","keyboard","программа","процессор","key"]{assert!(configured.add_exception(word));}
        let mut prefixes=std::collections::BTreeSet::new();
        for word in KNOWN.iter().copied().chain(configured.words.iter().map(String::as_str)){
            for (end,_) in word.char_indices().skip(3){prefixes.insert(&word[..end]);}
            prefixes.insert(word);
        }
        for personal in [&empty,&configured]{
            for prefix in &prefixes{
                assert_eq!(suggest(prefix,personal),old(prefix,personal),"{prefix}");
                assert_eq!(suggest(&prefix.to_uppercase(),personal),old(&prefix.to_uppercase(),personal),"{prefix}");
            }
            for prefix in ["","gh","foo@bar","123","аbв","ёёё","я","zzzzzz"]{assert_eq!(suggest(prefix,personal),old(prefix,personal));}
        }
    }
    #[test]
    fn safe_suggestions() {
        let mut p=Personal::default();
        assert!(p.add_word("достопримечательность"));
        assert!(suggest("досто",&p).contains(&"достопримечательность".to_owned()));
        assert!(p.add_exception("достопримечательность"));
        assert!(!suggest("досто",&p).contains(&"достопримечательность".to_owned()));
        assert!(suggest("gh",&p).is_empty());
        assert!(suggest("a@b",&p).is_empty());
        assert!(suggest("про",&p).len()<=3);
    }
    #[test]
    fn abi_success_and_flags() {
        let input:Vec<u16>="ghbdtn ".encode_utf16().collect();
        let mut out=[0u16;80];
        let mut flags=0u32;
        let n=unsafe{cybtype_correct_utf16(input.as_ptr(),input.len() as u32,out.as_mut_ptr(),80,2,&mut flags)};
        assert!(n>0);
        assert_eq!(String::from_utf16(&out[..n as usize]).unwrap(),"привет ");
        assert_eq!(flags,FLAG_LAYOUT|FLAG_CHANGED);
    }
    #[test]
    fn abi_rejects_bad_inputs_without_modifying_outputs() {
        let bad=[0xD800u16];
        let mut out=[321u16;80];
        let mut flags=123u32;
        assert_eq!(unsafe{cybtype_correct_utf16(bad.as_ptr(),1,out.as_mut_ptr(),80,2,&mut flags)},-1);
        assert_eq!(flags,123);
        assert_eq!(out,[321u16;80]);
        assert_eq!(unsafe{cybtype_correct_utf16(std::ptr::null(),1,out.as_mut_ptr(),80,2,&mut flags)},-1);
        assert_eq!(unsafe{cybtype_correct_utf16(bad.as_ptr(),81,out.as_mut_ptr(),80,2,&mut flags)},-1);
        let source:Vec<u16>="ghbdtn ".encode_utf16().collect();
        assert_eq!(unsafe{cybtype_correct_utf16(source.as_ptr(),source.len() as u32,out.as_mut_ptr(),1,2,&mut flags)},-1);
        assert_eq!(out,[321u16;80]);
        assert_eq!(flags,123);
    }
    #[test]
    fn config_and_native_abi() {
        let raw="# synthetic dictionary\nслово|киберзащита\nзапрет|ghbdtn\nсокращение|дбр|Добрый день\n".as_bytes();
        let p=parse_personal(raw).unwrap();
        assert_eq!(correct_boundary("ghbdtn ",Mode::Smart,&p).text,"ghbdtn ");
        assert_eq!(correct_boundary("дбр ",Mode::Smart,&p).text,"Добрый день ");
        assert!(suggest("киберз",&p).contains(&"киберзащита".to_owned()));
        assert_eq!(parse_personal(b"word|ok\ninvalid|nope").unwrap_err(),2);
        assert!(parse_personal(b"shortcut|x|x|y").is_err());
        assert!(parse_personal(&vec![b'x';MAX_CONFIG_BYTES+1]).is_err());
        let mut error=123u32;
        let handle=unsafe{cybtype_personal_parse(raw.as_ptr(),raw.len() as u32,&mut error)};
        assert!(!handle.is_null());assert_eq!(error,0);
        let mut out=[0u16;80];let mut flags=0u32;
        let word:Vec<u16>="дбр ".encode_utf16().collect();
        let n=unsafe{cybtype_correct_personal_utf16(word.as_ptr(),word.len() as u32,out.as_mut_ptr(),80,2,&mut flags,handle)};
        assert!(n>0);assert_eq!(String::from_utf16(&out[..n as usize]).unwrap(),"Добрый день ");
        let prefix:Vec<u16>="киберз".encode_utf16().collect();
        let n=unsafe{cybtype_suggest_utf16(prefix.as_ptr(),prefix.len() as u32,out.as_mut_ptr(),80,handle)};
        assert!(n>0);assert_eq!(String::from_utf16(&out[..n as usize]).unwrap(),"киберзащита");
        unsafe{cybtype_personal_free(handle)};
        unsafe{cybtype_personal_free(std::ptr::null_mut())};
    }
    #[test]
    fn no_external_dependencies_and_bounded_synthetic_stress() {
        let p=Personal::default();
        for _ in 0..1000 {
            for s in ["ghbdtn ","здра вствуйте ","добрый день ","test123 ","москва "] {
                let r=correct_boundary(s,Mode::Smart,&p);
                assert!(r.text.encode_utf16().count()<=MAX_OWNED_UTF16);
            }
        }
    }
}
