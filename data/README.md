# Licensed frequency-derived lexical data

`frequency-layout.tsv`, `frequency-transpositions.tsv`, `frequency-repeats.tsv`, `frequency-splits.tsv`, `frequency-missing.tsv`, `frequency-insertions.tsv` and the generated `../web/frequency-data.js` contain
an independently prepared adaptation of **FrequencyWords 2018** by
**Hermit Dave**, under **Creative Commons Attribution-ShareAlike 4.0
International (CC BY-SA 4.0)**. The source project licenses its code under MIT
and its content separately under CC BY-SA 4.0. No third-party generator code
or Axel Keys material is included.

- Source project: https://github.com/hermitdave/FrequencyWords
- Exact source revision: `525f9b560de45753a5ea01069454e72e9aa541c6`
- Source licensing statement: https://github.com/hermitdave/FrequencyWords/blob/525f9b560de45753a5ea01069454e72e9aa541c6/README.md#license
- The upstream source describes data from OpenSubtitles2018:
  https://opus.nlpl.eu/OpenSubtitles2018.php
- Original English:
  https://raw.githubusercontent.com/hermitdave/FrequencyWords/525f9b560de45753a5ea01069454e72e9aa541c6/content/2018/en/en_50k.txt
  SHA-256 `5351ff405b1126ef555791dd4d9798a48e3e9a501a9fc481a9da957752cfb458`
- Original Russian:
  https://raw.githubusercontent.com/hermitdave/FrequencyWords/525f9b560de45753a5ea01069454e72e9aa541c6/content/2018/ru/ru_50k.txt
  SHA-256 `6095f507cc167488ec66ada5a85ac50433503a08ad24a07c6eabdf54352c4e7f`
- License: https://creativecommons.org/licenses/by-sa/4.0/
  (full text in [CC-BY-SA-4.0.txt](CC-BY-SA-4.0.txt)).

## Adaptation by CybSpark

From the two ranked lists, select the first 3,000 lowercase pure-script
words of length 5–24 per language. Convert each to the exact opposite
physical layout, reject punctuation-bearing or mixed-script results, exclude
every resulting raw form appearing in the full 50,000-entry opposite source
list, reject ambiguous keys, and sort the remaining pairs. This produces 5,103
distinct **exact candidates**, not a fuzzy spell checker. Counts and ranking
are not redistributed.

A separate 2,709-pair table covers unique adjacent-letter transpositions of
CybType's curated known words of length at least six that also occur in the
independent frequent source list. Each erroneous form must be absent in the
full same-language source and curated words, and only one reverse adjacent
swap may produce a word from the full source list. These are exact lookup
candidates, not unrestricted edit-distance correction. Only Smart typo
correction uses this table, after existing layout and curated typo rules;
personal exceptions and known source words take precedence.

A separate 3,113-pair table covers accidental repeated adjacent letters of
curated known words (at least six characters) in the high-frequency source.
The raw form is absent from the complete same-language source and curated
words; every one-letter deletion is checked against the complete source
and exactly one target must remain. Existing layout, adjacent-swap and
curated typo entries are excluded. Smart only, with the existing exception
and source guards; Word remains equal-length-only.

A separate 3,397-row table covers one accidental internal space in an already
distributed frequent target outside the curated vocabulary. Both pieces
are at least three letters, absent from the source corpus and curated
words, and excluded if an existing exact rule recognizes either piece,
including curated opposite-layout forms. Smart only, a single literal
space, same alphabet and personal exceptions are required. No arbitrary
word joining and no automatic join of two valid corpus words.

A separate 1,816-row table covers one missing **internal** letter of a known
curated target of at least seven letters. The shorter raw form is absent
from the full source and curated words, and only one original target may
produce it after any single-letter deletion (including endpoints). First
and last letter omissions, existing exact keys and every accepted split
fragment are excluded from new repairs. Smart only; no fuzzy search.

A separate 2,267-row table covers one extra, nonduplicate internal letter
in a known curated word of 6–23 characters. The accidental key must be
physically adjacent to **both** surrounding intended keys, in a fixed
three-row staggered geometry. The raw form and its opposite-layout mapping
must be absent from the source corpus and all existing exact rule keys,
including split fragments. All one-letter deletions are checked against
the complete source and curated words/rules; exactly one target must remain.
Smart only, no runtime fuzzy search or change to the equal-length Word policy.

The source wordlists can contain mistakes and informal
language: the corpus exclusion reduces collisions but cannot guarantee
every real word will be preserved.

Reproduce with the independently authored
`python tools/generate_frequency_pairs.py SOURCE_DIRECTORY --check`. Source
files are pinned and SHA-256 checked. The derived data is available in this
directory, under the same CC BY-SA 4.0 license. CybType application code
and its independent curated rules remain MIT; this separate data is not MIT.
The data is bundled locally into the offline HTML, browser extension and
native build with this attribution. No runtime network access.

The full additional indexes act in Smart mode (except the small audited Lite subset below), after existing exact layout and
curated typo rules; exceptions, known source words, direct typos, code-like
input, all-caps and unknown scope protections take precedence. Lite retains
the original compact rules plus the small audited subset below. Source data is not a guarantee of correction
accuracy, a trained model, or a contextual grammar checker.


### Compact Lite parity subset

An independent cross-runtime bounded lexical audit identified differences in
Lite for 28 already validated exact variants. The native build indexes ten
existing layout rows and seventeen existing split rows into tiny static
subsets (the original six licensed TSV files and their generator are
unchanged). The web engine recognizes one exact existing native-curated
layout target, `открыл`, without decoding the full Smart index. The
subsets inherit the existing CC BY-SA 4.0 data notice; no new external
dictionary or arbitrary short-fragment joining is involved.

The native tiny layout subset also has a generated ASCII first-byte and
byte-length prefilter, so unrelated Lite tokens do not enter its binary
search. This is a lookup-only optimization; candidate rows are unchanged.
