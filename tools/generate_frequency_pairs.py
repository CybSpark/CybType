"""Generate separately CC BY-SA 4.0 licensed, exact layout pairs.

This is original CybType code, not derived from Axel Keys. Inputs are
FrequencyWords 2018, downloaded directly from the pinned upstream revision.
No source code or model from Axel Keys is used.
"""
from pathlib import Path
import argparse, hashlib, json, re

ROOT = Path(__file__).resolve().parents[1]
PIN = "525f9b560de45753a5ea01069454e72e9aa541c6"
HASH = {
    "en": "5351ff405b1126ef555791dd4d9798a48e3e9a501a9fc481a9da957752cfb458",
    "ru": "6095f507cc167488ec66ada5a85ac50433503a08ad24a07c6eabdf54352c4e7f",
}
KEYS_EN = "`qwertyuiop[]asdfghjkl;'zxcvbnm,./"
KEYS_RU = "ёйцукенгшщзхъфывапролджэячсмитьбю."
MAPS = {"en": str.maketrans(KEYS_EN, KEYS_RU), "ru": str.maketrans(KEYS_RU, KEYS_EN)}
PATTERNS = {"en": re.compile(r"[a-z]{5,24}"), "ru": re.compile(r"[а-яё]{5,24}")}
LIMIT = 3000

def load_words(directory, lang):
    path = directory / f"{lang}_50k.txt"
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != HASH[lang]:
        raise ValueError(f"{path.name}: source digest does not match pinned revision")
    words = []
    for line in data.decode("utf-8").splitlines():
        word, sep, count = line.rpartition(" ")
        if not sep or not word or not count.isdecimal():
            raise ValueError("Unexpected upstream format")
        words.append(word)
    if len(words) != 50_000:
        raise ValueError("Unexpected source size")
    return words

def generate(directory):
    sources = {lang: load_words(directory, lang) for lang in ("en", "ru")}
    all_words = {lang: {word.lower() for word in words} for lang, words in sources.items()}
    pairs = {}
    for lang in ("en", "ru"):
        opposite = "ru" if lang == "en" else "en"
        eligible = [w for w in sources[lang] if PATTERNS[lang].fullmatch(w)][:LIMIT]
        for target in eligible:
            raw = target.translate(MAPS[lang])
            if not PATTERNS[opposite].fullmatch(raw) or raw in all_words[opposite]:
                continue  # never add an apparent valid word in the other source corpus
            if raw in pairs and pairs[raw] != target:
                raise ValueError("Ambiguous inverse layout candidate")
            pairs[raw] = target
    return sorted(pairs.items())

def generate_transpositions(directory):
    # Independent adjacent-swap candidate table. Targets must be both in our
    # curated vocabulary and in the high-frequency source; source must be
    # absent from the whole same-language source list. Exactly one adjacent
    # unswap may land on any word in that full source, otherwise leave alone.
    lexicon=(ROOT/"rust-core/src/lexicon.rs").read_text(encoding="utf-8")
    known=set(re.findall(r'"([^"]+)"',lexicon.split("pub const KNOWN:")[1].split("];")[0]))
    def swaps(word):
        for index in range(len(word)-1):
            if word[index]!=word[index+1]:
                yield word[:index]+word[index+1]+word[index]+word[index+2:]
    pairs={}
    for lang in ("en","ru"):
        words=load_words(directory,lang)
        full={word.lower() for word in words}
        eligible=[w for w in words if PATTERNS[lang].fullmatch(w) and len(w)>=6][:LIMIT]
        for target in eligible:
            if target not in known:continue
            for raw in swaps(target):
                if raw in full or raw in known or set(swaps(raw))&full!={target}:continue
                if raw in pairs and pairs[raw]!=target:raise ValueError("Ambiguous transposition")
                pairs[raw]=target
    return sorted(pairs.items())

def generate_repeats(directory,layout,transpositions):
    # Independently derive exact accidental repeated-letter candidates.
    # A target is a curated known word present among frequent source forms.
    # A new raw form must be absent in both the full source list and curated
    # vocabulary. Every possible one-letter deletion is checked against the
    # complete same-language source; only one distinct target may remain.
    lexicon=(ROOT/"rust-core/src/lexicon.rs").read_text(encoding="utf-8")
    known=set(re.findall(r'"([^"]+)"',lexicon.split("pub const KNOWN:")[1].split("];")[0]))
    direct=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const TYPO:")[1].split("];")[0]))
    occupied=set(dict(layout))|set(dict(transpositions))|direct
    pairs={}
    for lang in ("en","ru"):
        words=load_words(directory,lang)
        full={word.lower() for word in words}
        eligible=[w for w in words if PATTERNS[lang].fullmatch(w) and len(w)>=6][:LIMIT]
        for target in eligible:
            if target not in known:continue
            for index in range(len(target)):
                raw=target[:index]+target[index]+target[index:]
                if raw in occupied or raw in full or raw in known:continue
                reverses={raw[:j]+raw[j+1:] for j in range(len(raw))}&full
                if reverses!={target}:continue
                if raw in pairs and pairs[raw]!=target:raise ValueError("Ambiguous repeated-letter candidate")
                pairs[raw]=target
    return sorted(pairs.items())

def generate_splits(directory,layout,transpositions,repeats):
    # New split-join candidates are limited to already-distributed frequency
    # targets outside the curated vocabulary. Both pieces must be absent in
    # the complete original source, curated words and exact other-rule keys.
    # No join across two valid corpus words, punctuation, or a guessed split.
    lexicon=(ROOT/"rust-core/src/lexicon.rs").read_text(encoding="utf-8")
    known=set(re.findall(r'"([^"]+)"',lexicon.split("pub const KNOWN:")[1].split("];")[0]))
    names=set(re.findall(r'"([^"]+)"',lexicon.split("pub const NAMES:")[1].split("];")[0]))
    direct=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const TYPO:")[1].split("];")[0]))
    yo=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const YO:")[1].split("];")[0]))
    occupied=set(dict(layout))|set(dict(transpositions))|set(dict(repeats))|direct|yo|names
    targets={target for _,target in layout}
    rows={}
    for lang in ("en","ru"):
        full={word.lower() for word in load_words(directory,lang)}
        def eligible_piece(word):
            opposite=word.translate(MAPS[lang])
            return word not in full and word not in known and word not in occupied and opposite not in known and opposite not in direct and opposite not in yo and opposite not in names
        for target in targets&full:
            if target in known or len(target)<7:continue
            for index in range(3,len(target)-2):
                left,right=target[:index],target[index:]
                if not eligible_piece(left) or not eligible_piece(right):continue
                rows[(left,right)]=target
    return [(left,right,target) for (left,right),target in sorted(rows.items())]

def generate_missing(directory,layout,transpositions,repeats,splits):
    # Independently derive exact missing internal letters of frequent curated
    # targets. Every possible deletion from the complete corpus is used to
    # reject ambiguous shorter forms, even if an alternative target is rare.
    # Exclude first/last-letter omissions for the emitted pairs, existing
    # rule keys, valid source words and all already accepted split fragments.
    lexicon=(ROOT/"rust-core/src/lexicon.rs").read_text(encoding="utf-8")
    known=set(re.findall(r'"([^"]+)"',lexicon.split("pub const KNOWN:")[1].split("];")[0]))
    names=set(re.findall(r'"([^"]+)"',lexicon.split("pub const NAMES:")[1].split("];")[0]))
    direct=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const TYPO:")[1].split("];")[0]))
    yo=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const YO:")[1].split("];")[0]))
    occupied=set(dict(layout))|set(dict(transpositions))|set(dict(repeats))|direct|yo|names
    occupied|={piece for left,right,_ in splits for piece in (left,right)}
    pairs={}
    for lang in ("en","ru"):
        words=load_words(directory,lang)
        full={word.lower() for word in words}
        eligible=[w for w in words if PATTERNS[lang].fullmatch(w) and len(w)>=7][:LIMIT]
        candidate={}
        for target in eligible:
            if target not in known:continue
            for index in range(1,len(target)-1):
                raw=target[:index]+target[index+1:]
                opposite=raw.translate(MAPS[lang])
                if raw in occupied or raw in full or raw in known or opposite in known or opposite in direct or opposite in yo or opposite in names:continue
                candidate.setdefault(raw,set()).add(target)
        reverse={raw:set() for raw in candidate}
        for target in full:
            if not 7<=len(target)<=24:continue
            for index in range(len(target)):
                raw=target[:index]+target[index+1:]
                if raw in reverse:reverse[raw].add(target)
        for raw,targets in candidate.items():
            if len(targets)==1 and reverse[raw]==targets:
                pairs[raw]=next(iter(targets))
    return sorted(pairs.items())

def generate_insertions(directory,layout,transpositions,repeats,splits,missing):
    # Extra nonduplicate letter only BETWEEN two neighboring key strokes.
    # A physical key must be next to BOTH intended keys in a staggered row
    # geometry. The target must be an independently known curated word in
    # the complete source. No unrestricted one-letter deletion search at
    # runtime: emit an exact candidate only after all deletions have exactly
    # one source/curated target and all existing rule keys are excluded.
    lexicon=(ROOT/"rust-core/src/lexicon.rs").read_text(encoding="utf-8")
    known=set(re.findall(r'"([^"]+)"',lexicon.split("pub const KNOWN:")[1].split("];")[0]))
    names=set(re.findall(r'"([^"]+)"',lexicon.split("pub const NAMES:")[1].split("];")[0]))
    direct=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const TYPO:")[1].split("];")[0]))
    yo=set(re.findall(r'\("([^"]+)",',lexicon.split("pub const YO:")[1].split("];")[0]))
    original={lang:{word.lower() for word in load_words(directory,lang)} for lang in ("en","ru")}
    occupied=known|names|direct|yo|set(dict(layout))|set(dict(transpositions))|set(dict(repeats))|set(dict(missing))
    occupied|={piece for left,right,_ in splits for piece in (left,right)}
    rows={"en":("qwertyuiop","asdfghjkl","zxcvbnm"),"ru":("йцукенгшщзхъ","фывапролджэ","ячсмитьбю")}
    pairs={}
    for lang in ("en","ru"):
        opposite="ru" if lang=="en" else "en"
        # Quarter-key units, three rows, bounded neighbor radius squared 20.
        pos={ch:(x*4+offset,y*4) for y,(row,offset) in enumerate(zip(rows[lang],(0,1,3))) for x,ch in enumerate(row)}
        def adjacent(a,b):
            ax,ay=pos[a];bx,by=pos[b]
            return a!=b and (ax-bx)**2+(ay-by)**2<=20
        full=original[lang]
        possible=full|known|names|direct|yo
        for target in sorted(full&known):
            if not 6<=len(target)<=23 or not all(ch in pos for ch in target):continue
            for index in range(1,len(target)):
                left,right=target[index-1:index+1]
                if left==right:continue
                for extra in pos:
                    if not (adjacent(left,extra) and adjacent(right,extra)):continue
                    raw=target[:index]+extra+target[index:]
                    mapped=raw.translate(MAPS[lang])
                    if raw in occupied or raw in full or mapped in occupied or mapped in original[opposite]:continue
                    reverse={raw[:j]+raw[j+1:] for j in range(len(raw))}&possible
                    if reverse!={target}:continue
                    if raw in pairs and pairs[raw]!=target:raise ValueError("Ambiguous extra-letter candidate")
                    pairs[raw]=target
    return sorted(pairs.items())

def render(pairs,transpositions,repeats,splits,missing,insertions):
    text = "".join(f"{raw}\t{word}\n" for raw, word in pairs)
    typo_text = "".join(f"{raw}\t{word}\n" for raw, word in transpositions)
    repeat_text = "".join(f"{raw}\t{word}\n" for raw, word in repeats)
    split_text = "".join(f"{left}\t{right}\t{word}\n" for left,right,word in splits)
    missing_text = "".join(f"{raw}\t{word}\n" for raw,word in missing)
    insertion_text = "".join(f"{raw}\t{word}\n" for raw,word in insertions)
    js = """/* Data only: derived from Hermit Dave's FrequencyWords 2018, CC BY-SA 4.0.
 * Source: https://github.com/hermitdave/FrequencyWords/tree/525f9b560de45753a5ea01069454e72e9aa541c6/content/2018
 * Adaptation: bounded frequent words, inverse layouts, unique adjacent swaps and repeated letters, exact accidental splits, missing and extra internal letters, corpus collision exclusion.
 * License https://creativecommons.org/licenses/by-sa/4.0/ ; see data/README.md.
 * Only the derived data is under CC BY-SA; independent CybType code is MIT. */
(function(root){
  const pairs=[
"""+",\n".join("    "+json.dumps([raw,word],ensure_ascii=False,separators=(",",":")) for raw, word in pairs)+"""
  ];
  const typos=[
"""+",\n".join("    "+json.dumps([raw,word],ensure_ascii=False,separators=(",",":")) for raw, word in transpositions)+"""
  ];
  const repeats=[
"""+",\n".join("    "+json.dumps([raw,word],ensure_ascii=False,separators=(",",":")) for raw, word in repeats)+"""
  ];
  const splits=[
"""+",\n".join("    "+json.dumps([left+" "+right,word],ensure_ascii=False,separators=(",",":")) for left,right,word in splits)+"""
  ];
  const missing=[
"""+",\n".join("    "+json.dumps([raw,word],ensure_ascii=False,separators=(",",":")) for raw,word in missing)+"""
  ];
  // Keep the new derived table compact until a Smart typo lookup needs it.
  const insertions=""" + json.dumps(insertion_text,ensure_ascii=False,separators=(",",":")) + """;

  if(typeof module==='object'&&module.exports)module.exports={layout:pairs,typos,repeats,splits,missing,insertions};
  root.CybTypeFrequencyPairs=pairs;
  root.CybTypeFrequencyTypos=typos;
  root.CybTypeFrequencyRepeats=repeats;
  root.CybTypeFrequencySplits=splits;
  root.CybTypeFrequencyMissing=missing;
  root.CybTypeFrequencyInsertions=insertions;
})(typeof globalThis!=='undefined'?globalThis:this);
"""
    return text, typo_text, repeat_text, split_text, missing_text, insertion_text, js

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    pairs = generate(args.source)
    transpositions = generate_transpositions(args.source)
    repeats = generate_repeats(args.source,pairs,transpositions)
    splits = generate_splits(args.source,pairs,transpositions,repeats)
    missing = generate_missing(args.source,pairs,transpositions,repeats,splits)
    insertions = generate_insertions(args.source,pairs,transpositions,repeats,splits,missing)
    for path, content in zip((ROOT/"data/frequency-layout.tsv", ROOT/"data/frequency-transpositions.tsv", ROOT/"data/frequency-repeats.tsv", ROOT/"data/frequency-splits.tsv", ROOT/"data/frequency-missing.tsv", ROOT/"data/frequency-insertions.tsv", ROOT/"web/frequency-data.js"), render(pairs,transpositions,repeats,splits,missing,insertions)):
        if args.check:
            if path.read_text(encoding="utf-8") != content:
                raise SystemExit(f"Generated data mismatch: {path.name}")
        else:
            path.write_text(content, encoding="utf-8")
    print(f"{len(pairs)} derived exact layout pairs; {len(transpositions)} unique adjacent swaps; {len(repeats)} unique repeated-letter repairs; {len(splits)} exact split repairs; {len(missing)} unique missing internal letters; {len(insertions)} unique extra neighboring internal letters; source English/Russian each checked against 50,000 entries")

if __name__ == "__main__":
    main()
