// Deterministic output over synthetic and independently licensed exact pairs.
// Used to compare a pure performance-only change with the previous exact code.
use cybtype_core::{correct_boundary, correct_initial_boundary, correct_word_boundary, Mode, Personal};
fn main() {
    let empty=Personal::default();
    let mut configured=Personal::default();
    for word in ["привет","просто","people","keyboard","документ","hello"] {
        assert!(configured.add_exception(word));
    }
    for word in ["customword","спс","ghbdtn"] {
        assert!(configured.add_word(word));
    }
    assert!(configured.add_shortcut("дбр","Добрый день"));
    let mut input:Vec<String>=[
        " ", " test ", "привет ", "ихний ", "Она приехал ", "ПРивет ", "ghbdtn ",
        "здра вствуйте ", "я знаю что ", "знаю что ", "git commit ", "test@example.ru ",
        "привет. ", "unknown ", "проверка ", "дбр ", "спс ", "customword ",
        "Ghbdtn ", "PEOPLE ", "ё ", "Ещё ", "hello world ", "a  b ", "рук ", "tot ", "nen "
    ].into_iter().map(str::to_owned).collect();
    for data in [include_str!("../../data/frequency-layout.tsv"),include_str!("../../data/frequency-transpositions.tsv"),
        include_str!("../../data/frequency-repeats.tsv"),include_str!("../../data/frequency-missing.tsv"),
        include_str!("../../data/frequency-insertions.tsv"),include_str!("../../tests/layout-vocabulary.tsv"),include_str!("../../tests/spelling-vocabulary.tsv")] {
        for line in data.lines() {
            if let Some((raw,target))=line.split_once('\t') {
                for word in [raw,target] {
                    input.push(format!("{word} "));
                    let mut chars=word.chars();
                    if let Some(first)=chars.next() {
                        input.push(format!("{}{} ",first.to_uppercase(),chars.as_str()));
                    }
                    input.push(format!("я {word} "));
                }
            }
        }
    }
    for line in include_str!("../../data/frequency-splits.tsv").lines(){
        let mut columns=line.split('\t');
        let a=columns.next().unwrap();let b=columns.next().unwrap();let word=columns.next().unwrap();
        input.extend([format!("{a} {b} "),format!("{word} "),format!("{} {} ",a.to_uppercase(),b.to_uppercase())]);
    }
    for settings in [&empty,&configured] {
        for mode in [Mode::Smart,Mode::Lite,Mode::Off] {
            for text in &input {
                for correct in [correct_boundary,correct_initial_boundary,correct_word_boundary] {
                    let result=correct(text,mode,settings);
                    println!("{:?}\t{}", result.text, result.layout_changed);
                }
            }
        }
    }
}
