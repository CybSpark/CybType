# Ordinary keyboard layouts: Office trial

This is a separate, optional approach to CybType without installing any keyboard
profiles. Word's native AutoCorrect engine can use an explicit rule pack with
the normal Windows Russian and English keyboard layouts. This does not change
the active keyboard language. Microsoft documents that the plain-text list is
shared by Office applications that support AutoCorrect; **do not install this
trial into a real Office user profile**.

- [Word plain-text AutoCorrect API](https://learn.microsoft.com/en-us/office/vba/api/word.autocorrectentries.add)
- [Shared AutoCorrect lists](https://support.microsoft.com/en-us/word/add-or-remove-autocorrect-entries-in-word)

The first small pack has only curated, ordinary one-word replacements, including
wrong-layout and spelling examples. It has no monitoring service, global key
hooks, clipboard access, reads of existing documents or networking. It is not a full
CybType engine: no live layout switch, contextual punctuation, word joining,
per-app exclusions, CybType hotkeys or personal dictionary integration. Native
Office may handle capitalization differently; check real behavior before
enabling anything beyond the throwaway profile. Browser extension remains
independent and already works with standard keyboards.

## Disposable profile procedure

Use a virtual machine or a separate disposable Windows user with Word installed.
Close every Office application. Do not bypass execution policy or enterprise
controls.

```powershell
# Pure plan: does not launch Office or change state.
.\OfficeTrial.ps1
# Adds only missing, exact trial entries; never overwrites existing entries.
.\OfficeTrial.ps1 -Action Install -DisposableProfile -ProofingLanguage 1033 -StatePath C:\Temp\cybtype-office-en.json
# After testing in a blank disposable Word document, close Office again.
.\OfficeTrial.ps1 -Action Restore -DisposableProfile -ProofingLanguage 1033 -StatePath C:\Temp\cybtype-office-en.json
```

Run a separate trial with `-ProofingLanguage 1049` and a separate state file for Russian. Restore under the same proofing language and same Windows user. Use matching proofing language in the disposable document. Check ordinary RU/EN profiles and physical typing of `ghbdtn `, `руддщ `,
`превет `, `recieve `; use ordinary Ctrl+Z. Confirm nearby formatting and
other words are untouched. Testing Excel and PowerPoint needs their own
disposable files; Word's API capability does not prove their behavior.
If Office AutoCorrect is disabled this tool refuses instead of toggling it.
Restore removes only entries whose exact spelling and replacement match
confirmed additions from this trial. Existing entries (even identical) are not
claimed. A partial failure leaves a recovery record, and unresolved/pending or
changed entries are never removed automatically. Keep the record until all
confirmed additions are restored. No Windows layout settings are modified. The recovery file contains only the fixed trial pairs, status, proofing language, and current Windows user SID.

The plan and transaction logic can be tested using the fake adapter. Real
Office behavior still requires the isolated test above.

### Inspect before installing

On a disposable profile only, with all Office applications closed, use
`.OfficeTrial.ps1 -Action Inspect -DisposableProfile -ProofingLanguage 1033`
(or 1049). This opens an unsaved blank document to query the fixed rules and
reports Missing, AlreadyMatching or Conflict. It never outputs existing
replacement values, changes the list, or creates recovery state. Plan is
still entirely independent of Office and does not launch it.

Install/Restore holds a same-recovery-path exclusive lock for the entire
transaction; keep the zero-length `.lock` file alongside the recovery
record. An entry that appears after the initial check is recorded Skipped
and is not removed on rollback. This does not make Word's COM API atomic
against external editors or separate recovery paths; use a single disposable
user/profile and run one trial at a time. Do not use this experiment in a
real Office profile.
