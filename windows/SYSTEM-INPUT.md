# System input redesign (experimental branch)

This branch addresses the operating-system text-service layer, not a
connection to ChatGPT, an individual editor or a website. The previous
`preview/word-unified` branch is the rollback base; do not install this
branch until the applicable native acceptance tests have passed.

## Architecture

1. **OS attachment.** Windows activates the registered CybType Text Services
   Framework (TSF) input profile. The sink may attach in a nonsecure,
   identified nonblocked process even when assistance is paused. Attachment
   alone grants no permission to edit and is not a global keyboard hook.
2. **Live admission.** A single control-panel switch enables all compatible
   routes. The master permission is disabled at startup, enabled last and
   disabled first; failed partial enables roll back. Each down/up callback
   checks the live owner, consent, mode, app exclusions and foreground
   before processing the key. A closed gate cancels pending operations
   and ends only the service's own previous composition without reading
   new document content.
3. **Capability checks and edit transaction.** The current TSF context must
   prove editable ordinary text, exact focus and selection/caret identity.
   Ordinary TSF fields share the same composition/rules/undo path, regardless
   of application name. Legacy Notepad and verified Word retain their
   separately bounded compatibility proof, not a new registration or UI
   switch. The actual edit still rechecks scope. Protected, ambiguous,
   private, URL, disabled and unsupported fields remain literal.
4. **Rules remain separate from host transport.** The Rust correction core,
   dictionary, shortcuts, undo and local trainer remain the same. In the
   redesigned client there is no ChatGPT-specific diagnostic or activation
   button. No global key capture, clipboard polling, document scan, network
   service, background typing history or credential parsing is introduced.

## Acceptance gates

* Reproduce the old bug on an unlisted synthetic executable: activate the
  TSF profile with system mode off, type literal input, then enable mode
  without changing application, focus or selected profile.
* Require corrected input, exact undo, literal continuation if paused
  mid-word, literal input while off, and correction after resuming.
* Require literal password, ambiguous and URL fields; preserve earlier
  cross-context, punctuation, shortcut, exact undo and Notepad regressions.
* Verify one actual panel switch enables and disables every compatible route,
  and that partial initialization leaves the permission closed.
* Independently verify x86/x64 builds and an actual isolated Word document
  before replacing the already-tested Word preview. CI without installed
  Word is not evidence that Word passed.

## Limits

This is a system text service **selected by Windows as an input profile**.
It does not automatically modify the two built-in stock keyboard profiles.
The stock-layout requirement is not solved, and neither is full coverage of
all applications: Windows must deliver a usable TSF text store with positive
safety evidence. Do not silently add keyboard layouts, remove stock layouts
or replace them when testing. No user PC changes are necessary for these
CI tests. A build passing this suite is an experimental candidate, not a
universal compatibility guarantee.

Official API background:
- https://learn.microsoft.com/en-us/windows/win32/tsf/text-service-registration
- https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-activateprofile
