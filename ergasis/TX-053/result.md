# TX-053 · Native implementation and technical acceptance

Branch `codex/feature/TX-053`, worktree `/Users/lenfer/.codex/worktrees/tx053/codex-skill-taxis`, base `ed56fa5` (`codex/feature/TX-051` after accepted TX-052). Eight exact files in `/private/tmp/tx053-review/files.sha256`, JSON manifest and candidate patch adjacent. All eight SHA-256 checks, `git diff --check` and reverse `git apply --check` PASS. No staging, commit or merge performed. Owner acceptance requested by root before merging into TX-051.

## Implementation

- Shared existing Board action now used by Table, with the unchanged public `Workspace::markBoardChangesRead()` API. Current project's active unread task flag derives from full task model, including outside viewport and Due results. Completed and other projects retained. No backend or checkpoint schema edits. Table action disappears only for nonempty trimmed query; zero active unread disables it.
- Approved Due/Mark/Open x positions at each width, 116×28 button, same colors and sizing as Board. Dark Table-only tooltip matches Penpot, provides exact project scope wording; accessibility description identical. Keyboard focus after successful command returns from now-disabled Mark to Due, while a failed write leaves focus available for retry. D050 underlay stays inert and unchanged. Existing TX-052 list context restoration preserves selected row/index and scroll. Explicit `Layout.preferredWidth: 0` prevents the width-dependent Flow spacer from producing a Qt layout negotiation loop; exact TX-052 baseline exposed same mixed fixture, new initial implementation looped, then corrected and actual geometry passed.
- EGM docs and accepted Design handoff first. Source Penpot and D050 decisions recorded in own documents. Design library status current; no new visual concept. Independent EGM preproduction + final code and design review `/private/tmp/tx053-code-goldfish.md`. Graphify rebuilt before/after and identified calls to current and shared `storeChanges`.

## Exact native tests

| Check | Result | Evidence |
| --- | --- | --- |
| TX053 primary actual 40 rows/2 project same IDs, real external edits, hidden and completely empty Due, query/whitespace, accessibility, active/completed counts, three geometries and modal focus, keyboard and mouse, QSettings write failure + exact event rollback, retry, stable viewport/selected ID, new event, Board parity | PASS | `/private/tmp/tx053-table-native-exact.log` |
| TX053 separate process restart, new/completed events persist, active cleared events stay cleared, second project unchanged | PASS | same log |
| TX051 native shared header / Due / counts / focus | PASS | `/private/tmp/tx053-headers-native.log` |
| TX052 native numeric 0/1/3, completed, row, viewport, search, 99999 synthetic stress and modal | PASS | `/private/tmp/tx053-changes-native.log` |
| Board read + restart through original entrypoint | PASS | `/private/tmp/tx053-board-native-final.log` |
| TX050 full D050 shell offscreen | PASS | `/private/tmp/tx053-shell-offscreen.log` |
| TX050 actual native shell, all-size modal focus and wheel | PASS on strict repeat | `/private/tmp/tx053-shell-native-retry.log` |
| TX050 accepted TX052 base native comparison on exact same test | PASS | `/private/tmp/tx053-shell-accepted-base.log` |

Native shell first candidate run hit `Tab escaped modal to underlay` on the Board portion; same candidate immediately passed strict repeat, and exact accepted TX052 baseline passed. Further candidate repeat hit prior known native `D050 drawer geometry` assertion (`/private/tmp/tx053-shell-native-confirm.log`); earlier TX052 diagnostic had actual native content height 840 when requested 850, source binds drawer to exact content height. The isolated TX053-specific native test was strengthened and its exact final run passed 48 Tab/Shift-Tab transitions inside actual Table cards across 1360/1024/810, checking initial/exclusive card focus and disabled Due/Mark, plus pointer read and keyboard activation. This directly exercises new Table control's modality. Native shell intermittency disclosed; no unsupported claim of universal flake-free native D050. Regression native and offscreen shell pass evidence retained. Final integrated release still requires full candidate suite and TX045/046 enhanced project aggregate/Dock behavior using the unchanged shared API on root branch; current task intentionally did not add backend or aggregate schema.

## Native screenshots

- `/private/tmp/tx053-native/table-read-all-unread.png` — visible active and completed unread events with enabled action, wide.
- `/private/tmp/tx053-native/table-read-all-cleared.png` — active count cleared, completed persists and action disabled, narrow.
- `/private/tmp/tx053-native/table-read-scope-focus.png` — all visible rows clear, project-scope action enabled, accepted dark tooltip and keyboard focus.
- `/private/tmp/tx053-native/table-read-empty-due-enabled.png` — entirely empty Due selection with unread outside, project-level action enabled.
- `/private/tmp/tx053-native/table-read-search-hidden.png` — normalized active query hides Mark, other controls preserve position.
- `/private/tmp/tx053-native/table-read-enabled-{1360,1024,810}.png`, corresponding `modal` captures, and `/private/tmp/tx053-native/table-read-cleared.png`.

Native GUI lock released after target and regression checks. No user data touched; fixtures and application preferences isolated. Git candidate source only eight task-scoped files; documentation, QML, native runner and tests. Root owns task cards and cascade approvals.
