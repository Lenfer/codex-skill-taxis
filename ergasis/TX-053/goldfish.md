# TX-053 independent implementation Goldfish review

**LGTM.** Reviewed exact TX-053 candidate in worktree `/Users/lenfer/.codex/worktrees/tx053/codex-skill-taxis`, based on ed56fa5773f16d706410ba8d2b124a500556171d, including Main.qml, native runner and new test/fixture, header assertions and EGM/Design documentation. Independent pre-production review is `/private/tmp/tx053-goldfish.md`.

## Verified

- Shared `MarkAllRead` retains the Board control's visibility, identity, accessibility description, appearance and keyboard command. Table uses the same synchronous `workspace.markBoardChangesRead()` on the current project; `workspace.tasks` (all active known tasks) determines availability, independently of Due or visible rows. No backend, persistence or schema changes. TX046 delegates that same API to per-project clearing and unread-count updates upon root integration.
- Table hides the action when trimmed search is nonempty; normal zero remains disabled even when completed-task events exist. Captures focus before synchronous changes and restores it to visible enabled Due only if the same project/table is active, no modal, the button was focused and becomes disabled. Failure leaves enabled action and focused retry. Native fixture checks empty Due, hidden active events, same-ID other project, completed events, keyboard/Tab and mouse click, restart and subsequent new event, failure/retry and unchanged task YAML, row identity/index, scroll position, view, filter and project. Native before/after screenshots and badge assertions demonstrate cleared active cells and retained completed events.
- D050 modal retains underlying geometry and prevents action during card display. Native assertions at 1360/1024/810 verify exact Due/Mark/Open positions and Mark width/height; search, disabled and modality states captured. Visually inspected native enabled-810, scope-focus and accepted Penpot 07-due-scope. Tooltip now uses dark rounded #272727 surface, #484848 border, 32px height, 12px text, right edge aligned to Open tasks, matching accepted design.

## Findings resolved during review

1. Initial Table toolbar addition triggered Qt layout polish cycling during native exposure; exact base comparison distinguished it from baseline fixture behavior. Correction sets only Table Flow Layout.preferredWidth to zero with fillWidth retained, decoupling the allocated width/spacer from preferred geometry. Reviewed minimal correction; three-width native assertions pass.
2. Original attached tooltip rendered white, inconsistent with the accepted Penpot dark tooltip. Corrected by scoped Table-only ToolTip with explicit style and geometry; visually re-reviewed final screenshot. Board appearance stays consistent. Test pins an actual task before asserting Tab skips disabled Mark to enabled Open tasks, matching real control behavior.

## Native verification evidence

Final exact candidate log `/private/tmp/tx053-table-native-final.log`:

- PASS TX053 actual Table and Board scope, empty and hidden Due, search, focus, modality, read rollback and retry, stable viewport, project isolation and new event.
- PASS TX053 checkpoint restart, subsequent event, completed and other-project isolation.

Final images `/private/tmp/tx053-native/table-read-{all-unread,all-cleared,enabled-810,scope-focus,search-hidden,modal-810}.png`. Root integrated project/Dock counters and full release candidate regression remain for parent task. No remaining implementation or visual findings. Reviewer made no source, Git, GUI or board changes.

## Final strengthened test review

Production QML SHA-256 `6eadd886e8dd56286c15685707a50527a12a922679a47a0365bffcb212b56d4c`, final native test header SHA-256 `2b8524447cce569c9b52623a951c18bd83acb717bc192d6242384919d94dca28`. Production implementation is the same code reviewed above. Test-only additions use actual pointer coordinates for both empty-result clearing and retry, verify underlay Due and Mark disabled, verify active focus belongs to the pinned/unpinned card hierarchy, and explicitly exercise 8 forward plus 8 reverse Tab transitions at each of 1360, 1024 and 810 (48 total). Checks are valid, genuinely exercise the UI and preserve scope of the native fixture. Exact strengthened candidate passed both groups in `/private/tmp/tx053-table-native-exact.log`.

Regression evidence: `/private/tmp/tx053-board-native-final.log` (three PASS), `/private/tmp/tx053-changes-native.log` (PASS), `/private/tmp/tx053-headers-native.log` (PASS). Existing TX050 shell test initially failed at `Tab escaped modal to underlay` in `/private/tmp/tx053-shell-native.log`, passed on unchanged-candidate native retry in `/private/tmp/tx053-shell-native-retry.log` and offscreen in `/private/tmp/tx053-shell-offscreen.log`; accepted base native also passed in `/private/tmp/tx053-shell-accepted-base.log`. A later candidate confirmation failed at the known `D050 drawer geometry` assertion (`/private/tmp/tx053-shell-native-confirm.log`). These intermittent shell results must be disclosed. The strengthened direct Table-modal regression passed 48 focus transitions and geometry at all accepted sizes, making the targeted TX053 result LGTM. Full integrated release regression remains required by the already agreed tree plan.
