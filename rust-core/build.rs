// Build immutable byte-offset indexes from the separately licensed source TSVs.
// No runtime data parsing, heap vectors, sorting, network or third-party code.
use std::{env, fs, path::PathBuf, fmt::Write};

fn read(name: &str) -> String {
    let path = format!("../data/frequency-{name}.tsv");
    println!("cargo:rerun-if-changed={path}");
    fs::read_to_string(path).expect("frequency source must be UTF-8")
}
fn end(data: &str) -> u32 {
    u32::try_from(data.len()).expect("frequency data exceeds index range")
}
fn pair(data: &mut String, key: &str, value: &str) -> [u32; 3] {
    assert!(!key.is_empty() && !value.is_empty() && !value.contains('\t'));
    let start = end(data);
    data.push_str(key);
    let mid = end(data);
    data.push_str(value);
    [start, mid, end(data)]
}
fn three(data: &mut String, a: &str, b: &str, value: &str) -> [u32; 4] {
    assert!(!a.is_empty() && !b.is_empty() && !value.is_empty() && !value.contains('\t'));
    let start = end(data);
    data.push_str(a);
    let mid1 = end(data);
    data.push_str(b);
    let mid2 = end(data);
    data.push_str(value);
    [start, mid1, mid2, end(data)]
}
fn field(data: &str, a: u32, b: u32) -> &str {
    &data[a as usize..b as usize]
}
fn emit<const N: usize>(code: &mut String, name: &str, rows: &[[u32; N]]) {
    writeln!(code, "static {name}: &[[u32; {N}]] = &[").unwrap();
    for row in rows {
        writeln!(code, "    {row:?},").unwrap();
    }
    writeln!(code, "];").unwrap();
}
fn main() {
    println!("cargo:rerun-if-changed=build.rs");
    let out = PathBuf::from(env::var_os("OUT_DIR").expect("OUT_DIR"));
    let mut blob = String::new();
    let mut layout = Vec::new();
    for line in read("layout").lines() {
        let (key, value) = line.split_once('\t').expect("layout columns");
        layout.push(pair(&mut blob, key, value));
    }
    assert!(layout.windows(2).all(|p| field(&blob,p[0][0],p[0][1]) < field(&blob,p[1][0],p[1][1])));
    let mut typo = Vec::new();
    for source in ["transpositions","repeats","missing","insertions"] {
        for line in read(source).lines() {
            let (key, value) = line.split_once('\t').expect("typo columns");
            typo.push(pair(&mut blob, key, value));
        }
    }
    typo.sort_unstable_by(|a,b|field(&blob,a[0],a[1]).cmp(field(&blob,b[0],b[1])));
    assert!(typo.windows(2).all(|p|field(&blob,p[0][0],p[0][1]) < field(&blob,p[1][0],p[1][1])), "ambiguous typo index");
    let mut split = Vec::new();
    for line in read("splits").lines() {
        let (a,rest) = line.split_once('\t').expect("split columns");
        let (b,value) = rest.split_once('\t').expect("split columns");
        split.push(three(&mut blob,a,b,value));
    }
    assert!(split.windows(2).all(|p| {
        let key = |r: &[u32;4]| (field(&blob,r[0],r[1]),field(&blob,r[1],r[2]));
        key(&p[0]) < key(&p[1])
    }));
    let mut targets: Vec<_> = layout.iter().map(|r| [r[1],r[2]]).collect();
    targets.sort_unstable_by(|a,b|field(&blob,a[0],a[1]).cmp(field(&blob,b[0],b[1])));
    targets.dedup_by(|a,b|field(&blob,a[0],a[1])==field(&blob,b[0],b[1]));
    // Cross-runtime audit found only ten existing web-curated targets
    // missing from native Lite in the independently validated lexical rows.
    // Carry exactly those already licensed rows, not their unrestricted
    // split possibilities or the full Smart index, into the small Lite path.
    let lite_targets = ["писать","пишет","пошла","ответил","открыть",
        "думаешь","действительно","здравствуй","конечно","настоящий"];
    let lite_layout: Vec<_> = layout.iter().filter(|r| lite_targets.contains(&field(&blob,r[1],r[2]))).copied().collect();
    let lite_split: Vec<_> = split.iter().filter(|r| lite_targets.contains(&field(&blob,r[2],r[3]))).copied().collect();
    assert_eq!(lite_layout.len(),10);
    assert_eq!(lite_split.len(),17);
    // Exact first-byte and byte-length prefilter generated from the same
    // ten keys. A nonmatching word cannot enter even this tiny binary search.
    let mut first_mask = 0u32;
    let mut min_bytes = usize::MAX;
    let mut max_bytes = 0;
    for r in &lite_layout {
        let key = field(&blob,r[0],r[1]);
        let first = key.as_bytes()[0];
        assert!(first.is_ascii_lowercase());
        first_mask |= 1u32 << (first-b'a');
        min_bytes = min_bytes.min(key.len());
        max_bytes = max_bytes.max(key.len());
    }
    let mut code = String::new();
    writeln!(code,"const LITE_LAYOUT_FIRST_MASK: u32 = {first_mask};").unwrap();
    writeln!(code,"const LITE_LAYOUT_MIN_BYTES: usize = {min_bytes};").unwrap();
    writeln!(code,"const LITE_LAYOUT_MAX_BYTES: usize = {max_bytes};").unwrap();
    emit(&mut code,"LITE_FREQUENCY_LAYOUT",&lite_layout);
    emit(&mut code,"LITE_FREQUENCY_SPLIT",&lite_split);
    emit(&mut code,"FREQUENCY_LAYOUT",&layout);
    emit(&mut code,"FREQUENCY_TYPO",&typo);
    emit(&mut code,"FREQUENCY_SPLIT",&split);
    emit(&mut code,"FREQUENCY_TARGETS",&targets);
    fs::write(out.join("frequency-blob.txt"),blob).expect("write static blob");
    fs::write(out.join("frequency-index.rs"),code).expect("write static indexes");
}
