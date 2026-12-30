# CybType browser preview (MV3)

This independent Chromium-compatible preview is not a native Windows language switcher. It uses the existing local JavaScript engine, in an isolated extension content world, only after an explicit toolbar action. No native messaging or OS keyboard hooks. It does not change the operating system input language.

## Try it in a disposable browser profile

1. Download the verified CI artifact, confirm SHA-256, extract the inner ZIP. Or run `python browser-extension/build.py /path/to/new/output` from the exact checkout.
2. Open the extensions manager in a disposable Chromium-compatible browser. Load the unpacked folder only if browser policy permits. Do not disable browser or organizational controls. Never test on confidential records or production accounts.
3. Focus an ordinary empty plain-text multiline field (HTML textarea, an explicit ordinary single-line text/search input, an empty explicit `contenteditable="plaintext-only"` host, or a fresh blank unformatted Quill paragraph) on a local test page. Click CybType's toolbar button. ON indicates the selected field only. If the badge is !, this field is not supported. Click again to disable; moving focus or leaving the page also disables it.
4. Type synthetic `ghbdtn `, `руддщ `, `здра вствуйте `. Corrections occur on Space. F8 or two short releases of the same Shift can undo the last exact compatible correction. Ctrl+Shift and ordinary Shift typing are not shortcut triggers.

No persistent website permissions, network service, background capture or typing history. Local storage holds only manually entered preferences; no editor text is stored. The action requests temporary active-tab permission and only the top frame. Selected editors require writable, visible and non-sensitive descriptors. A `contenteditable="plaintext-only"` host is additionally restricted to a single direct text node (or empty host): Enter, inserted markup or changed node identity invalidates correction. An explicitly selected, initially blank, ordinary paragraph in a Quill 2.0.3 editing host is experimental; only its own single direct text node may be edited. Existing content, formatted paragraphs, lists, tables and links are not eligible. An observed unmodified Enter at the end of the selected Quill paragraph may continue into the immediately following, positively verified fresh blank ordinary paragraph; otherwise the session stops. Existing text and styled/unknown blocks are never adopted. Explicit single-line text/search inputs can be armed only when descriptors are ordinary, autocomplete is absent/off, input mode is ordinary, and no combobox/datalist is present. A generic one-line text field in a form is refused; search forms require an explicit search role and no sensitive controls. Credential-like, numeric, URL, email, masked, read-only and unrecognized fields pass through. Other rich-text editors (including Trix), nested editing hosts, login forms and iframes remain unsupported. No HTML is rewritten; only the owned text node range can change. Only freshly typed letters/spaces from an observed line boundary and one bounded owned fragment are retained; pastes, uncertain or code-like lines, non-collapsed selections and changed cursor/ranges are not rewritten. Existing page text is not scanned. Web pages still receive their own input events; no guarantee a site's own scripts will accept a replacement.

The browser test runs in a newly created local Chromium profile on a synthetic loopback page through the real extension action. It checks opt-in, RU/EN repair, split words, typos, undo, plain-text editing host, markup preservation, focus, private fields, code/paste and navigation. The CI also loads exact public Quill 2.0.3 and Trix 2.1.21 test-only packages from integrity-pinned assets on loopback; these are not included in the extension. Tests verify Quill document-model text, adjacent fresh paragraphs, and existing bold/italic runs; Trix must remain passive. Separate branded Chrome/Edge manual acceptance is required; the browser extension is not listed in a browser store. The existing native TSF tests keep unknown browser scopes passive.

### Sentence capitals (0.1.3 preview)

In a freshly selected ordinary multiline field, known prose starts are capitalized; the next sentence can start after a fully observed ordinary word followed by `.`, `!` or `?` and Space. No existing text, search fields, sensitive fields, code starters or punctuation without observed Space are capitalized. Unknown words and unverified boundaries remain ordinary input. This browser extension is not a desktop ChatGPT integration.


### ProseMirror composer candidate (0.1.4)

The selected top-frame composer may use a ProseMirror root with explicit multiline textbox description or `prompt-textarea` id, `translate=no`, and a fresh unformatted direct paragraph. Existing rich runs, other paragraphs, styled or populated paragraphs, sensitive controls and unverified shapes remain passive. The CI fixture uses pinned official MIT ProseMirror ESM packages, not an imitation DOM; they are test-only, not included in the extension. This is a browser composer candidate, not claimed compatibility with the actual ChatGPT web or Windows desktop application. Use only a blank test draft; do not send it.

## 0.1.5: selected multiline prose

After an explicit toolbar action, supported multiline fields and verified fresh
Quill/ProseMirror paragraphs also use conservative curated grammar, ё and
duplicate-word rules and a single comma between two freshly typed words
(e.g. `я знаю что ` → `Я знаю, что `). The comma and the left word are
retired from the active fragment; immediate F8/double Shift can restore the
exact original owned edit. Subsequent typing starts with the right word, not
a scan behind the comma. Single-line/search inputs continue to use only basic
layout, typo and split-word repair. Unsupported/marked-up/sensitive fields,
code-like lines, unknown previous text and invalid selections remain passive.
These rules are deliberately bounded, not a general grammar checker.

### 0.1.6 local preferences

The extension options page lets you choose Smart, Lite or Off, and explicitly
enter exceptions and personal words (up to 512 per list). It validates each
entry, stores only this configuration using `storage.local`, never Chrome
Sync or page storage, and restricts access to trusted extension contexts.
The preferences become active on the next explicit activation of a supported
field; changing them does not grant any page access. Existing captures still
end on field blur or page hiding. The settings page uses no network. Use
ordinary RU/EN operating-system layouts; no native TIP or installer is needed.
The extension does not learn from typing or store history. Personal word lists are not learned from typing.

### 0.1.7 technical input

Fifty explicit, case-sensitive technical command/SQL first tokens are checked
against shared synthetic fixtures in the Rust and JavaScript engines. In the
browser adapter an observed fresh first command word such as `git` or `ssh`
retires the current line from correction; an observed new line or explicit
fresh-field activation can resume. No later arguments or previous document
text are captured or reconstructed. This is a conservative guard for known
prefixes, not a complete code detector; unknown source syntax remains outside
compatibility guarantees.

### 0.1.8 explicit browser abbreviations

The local settings also accept up to 128 manually entered `shortcut | phrase`
lines. A key is at most 32 letters; a replacement is one or two plain words,
at most 79 UTF-16 units. Mixed-script words, punctuation, code, markup, conflicting
duplicates and special keys are rejected. Only explicitly armed multiline
fields can expand these entries. Exceptions and personal words take precedence;
single-line/search stays basic. The whole generated phrase is retired from
the active typing proof. F8/double Shift can immediately undo the exact
replacement, provided caret and current model still match. No phrase is learned
from input, synced, sent to a website outside the selected edit, or recorded in
an input journal.

### 0.1.9 combined correction

An opposite-layout word that lands on an exact existing curated typo may be
corrected in one transaction. Both layout and typo rules must be enabled.
The original, intermediate spelling and final word are checked for exceptions;
known source words, direct typo rules, personal shortcuts, all-caps and
technical input remain conservative. The shared synthetic corpus is generated
from CybType's own curated spelling pairs, not another project's code/data.

### 0.2.0 independent frequency data

Smart mode uses a separately licensed, reproducible exact candidate list derived from
[FrequencyWords 2018](../data/README.md), CC BY-SA 4.0 for the data, not for
the MIT CybType code. Lite retains the original compact rules. Source words
that occur in the full opposite-language corpus are excluded from new candidates.
No general fuzzy correction, no cloud, no imported Axel Keys code or data.

### 0.2.1 unique adjacent-letter swaps

Smart typo mode adds exact known-word candidates independently validated against
the complete same-language FrequencyWords list. An input present in that list
is not eligible, and multiple possible adjacent-swap repairs are rejected.
For example, `pepole` becomes `people`. Lite and personal exceptions are
unchanged; no unrestricted fuzzy or contextual model is included.

### 0.2.2 accidental repeated letters

Smart typo mode adds exact source-checked repeated-letter candidates such as
`computerr` → `computer` and `проверрка` → `проверка`. All one-letter
deletions must lead to only one known source word; source words, existing
rules, exceptions and Lite stay protected. No unrestricted fuzzy matching.

### 0.2.3 exact accidental spaces

Smart joins independently validated exact two-piece fragments of a frequent
word, for example `unde rstand` → `understand`. Both pieces are managed
by the existing bounded-input proof and must be absent from the source
corpus and curated vocabulary; known words, exceptions, technical input,
punctuation and unverified scopes remain protected. No guessing long text.

### 0.2.4 missing internal letters

Smart adds exact, independently corpus-checked omissions, e.g.
`docment` → `document` or `инфомация` → `информация`. Every possible
one-letter deletion from the complete corpus must identify one target.
First/last letter omissions, known source words, existing rules and
split fragments are excluded. Word's native equal-length policy is unchanged.

### 0.2.5 bounded contextual commas

Smart adds 250 authored exact two-word comma contexts, such as
`спросила где`, `пожалуйста проверьте` and `здравствуйте коллеги`. It
does not infer arbitrary grammar or insert a comma in `потому что`,
`так как`, `знаю как`, or a technical line. Existing owned-range,
per-rule, personal exception and exact undo guards still apply.

### 0.2.6 explicit sensitive descriptors

All supported surfaces now refuse numeric/contact input modes, standard
personal-address/contact/name/birth autofill tokens, and explicit personal
identifier or patient/clinical-record descriptors (including Russian
ФИО, СНИЛС, ИНН). A descriptor becoming sensitive during an armed session
ends it; no page content or neighboring field values are searched.
The extension restricts preference access before injecting into a field;
failure cannot create new input listeners. Existing explicit Stop remains
available. These are conservative descriptor guards, not a guarantee of
identifying confidential text in an unlabeled ordinary field.

### 0.2.7 low-resource startup

The engine builds large licensed-data lookup indexes lazily, only on the
first Smart rule that needs them. A cold Lite or Off session avoids those
allocations. At 0.2.7 the packaged arrays still loaded locally; previously built
Smart indexes can remain in memory; this is not a claim of zero memory.
Repeated toolbar toggles reuse the same isolated extension world rather
than rebuilding the engine. A new navigation starts from a fresh world.
A stale isolated world from an extension update is stopped and requires a
tab reload before reactivation; observers are never stacked.

### 0.2.8 associated-label safeguards

The selected field's explicit HTML labels and `aria-labelledby` references
are checked as bounded descriptors, including a labelled editor/group
ancestor. This protects generic fields marked with a separate label such
as "Patient record", "Full name" or "Date of birth". A missing, excessive
or complex reference is refused. No arbitrary page-text search, no reads
of other controls' values, and no label text is retained. A sensitive
relabel ends the session before the next edit; returning to an ordinary
label does not rearm it automatically. These are explicit labels, not
detection of confidential information in unlabeled ordinary text.


### 0.2.9 combined label descriptors

Multiple explicit HTML labels or multiple IDs in `aria-labelledby` are
also checked as a single bounded descriptor. A phrase such as "Full name"
or "Date of birth" cannot bypass the check by splitting its words between
two labels. The aggregate length stays bounded; only the selected
field's associated descriptor is inspected, not neighboring control
values. Ordinary multi-label fields continue to work.


### 0.2.10 extra neighboring internal letters

Smart typo correction adds exact, independently licensed candidates for
an extra key that is adjacent to both intended surrounding keys. For
example, `accdess` becomes `access`. Ambiguous deletions, valid corpus
words, existing rules and mixed/technical input are excluded. Lite remains
unchanged; no unrestricted fuzzy deletion search or new browser permissions.


### 0.2.11 compact, lazy frequency data

All six independent data tables now load as compact local TSV strings,
instead of allocating thousands of nested JavaScript arrays on startup.
The individual Smart index decodes its own rows only when needed. Lite
and Off do not parse those strings; a previously used Smart index can
remain in memory. The actual TSV source files and rule decisions are
unchanged. This is a startup/memory optimization, not a claim about
end-to-end keyboard latency in every app.

### 0.2.12 explicit accessible descriptions

The same conservative, bounded field guard checks aria-description and
explicit aria-describedby references, including ancestors and combined label/
description phrases. Unknown or nested references, complex descriptor nodes
and excessive aggregate text are refused. No arbitrary page-text search,
neighboring control values, descriptor persistence or new permissions. A
description that becomes sensitive disarms the current typing session.

The pinned React 18.3.1 controlled textarea/input fixture verifies model
parity, forced re-render, exact F8, external model-update refusal, sentence
capitals, blur and sensitive relabel in hosted Chromium. This is not a test
of the actual ChatGPT site or Desktop app.

### 0.2.13 local preference transfer

Export the visible validated draft to a local versioned JSON file. It contains
only mode, explicit words, exceptions and abbreviations. No browsing or typing
history, timestamps, account ID, telemetry or network access. Import checks
UTF-8, strict schema and 128 KiB limit; an accepted file is staged and only
replaces the draft after clicking the separate button. Save is another
explicit action. Invalid files do not change the draft or saved preferences.
Use this before moving or reinstalling the unpacked extension; do not put
secrets into your dictionary or share backups indiscriminately. No new
extension permissions.

Before Save or Reset, the options page rechecks the exact stored preferences
against the opened/saved snapshot and refuses detected changes by another
options tab. This is a conservative conflict guard, not an atomic storage
compare-and-swap. Export a draft before reopening if needed.

### 0.2.14 technical editor safeguards

Explicit code/terminal descriptors, known CodeMirror/Monaco/Ace host
classes, code roles, invisible or tiny model inputs are not eligible.
The local CI uses the exact official MIT CodeMirror 5.65.16 JS/CSS as a
test-only model to verify safe pass-through; no package is included in
the extension, no arbitrary editor text is read, and no new permissions.
This is not a general code detector or compatibility claim for every
editor/version.


### 0.2.15 bounded Lite parity

The actual Rust/JavaScript bounded lexical comparison identified one
browser Lite layout candidate already supported by the native curated rules
(`jnrhsk` → `открыл`). This exact fallback preserves personal exceptions,
Off mode and technical/protected input, without loading the full Smart
frequency index. Native Lite separately enables ten already validated
layout and seventeen exact split rows to match the audited web decisions.
No new extension permissions or global input access.


### 0.2.16 greeting boundary proof

The six exact greeting/vocative comma pairs require a proven fresh sentence
or ordinary line start in the active, bounded field. A shifted two-word
mid-line buffer cannot infer that proof. Other exact correction rules and
permissions remain unchanged; no preceding document text is scanned.

### 0.2.17 document-bound toolbar activation

Chrome/Chromium 106+ document IDs bind a click to a single top-level document and
the focused element before preferences are loaded. Same-origin navigation,
focus drift and a second action during pending activation fail closed. No field
value is read for this proof, no extra permissions are requested, and the short
reference is never stored. Wait for the prior stop to finish before explicitly
arming a fresh field; rapid additional clicks while it is stopping are ignored.
Refused activation never needs broader browser permissions.
