# TX-051 · Independent Goldfish pre-production review

**Verdict: LGTM.** The draft is ready for production. This review covers the proposed specification only. Implementation and native evidence remain for the next review.

## Inputs inspected

- `/private/tmp/tx051-candidate/spec.md`.
- Root task `ergasis/TX-051.yaml`, `ergasis/TX-063/tx050-053-plan.md`, decisions `memory/decisions/d051-053-table-refinements.md` and `d050-full-height-modal.md`. Beacon start reports zero errors and warnings.
- Exact TX-050 base `3f265fe` in worktree `tx051/codex-skill-taxis`, `src/ergasis/Main.qml` lines 54–120, 699–785 and 1121–1200.
- Approved editable Penpot readback `ergasis/TX-063/tx051-053-design/penpot/readback/{01-board-seven,02-table-seven,08-search-due}.json` and supplement `ergasis/TX-063/tx051-053-d050-handoff/penpot/readback/10-table-modal-1360.json`.

## Findings

No blockers or major findings. The draft meets the task card's requirement for equivalent Board and Table headers and preserves the dependencies.

- Calculation: `workspace.tasks.length - finished` matches the base's sole active-count calculation; completed rows remain present in regular Table and searchable. With seven active and one completed, the approved Penpot Table shows `7 active` and eight rows. Due without a query must change visible table rows only, preserving the global count. Search uses trimmed query and retains complete result coverage. Table Results uses filtered `tableRows`, Board Results uses `visibleTasks` without applying Table Due.
- Visual parity: approved 1360 readbacks show Open tasks at `[1224,46,120,28]` in both views, Board Mark and Table Due at `[1100,46,116,28]`. Draft shared header typography, alignment and separator match the specified geometry. Keep the right edge aligned; wrapped controls at physically constrained width must remain accessible. Existing search, Due sort, Open tasks and Board Mark behavior belong to existing controls. No placeholder for the later Mark control.
- D050: Main.qml already disables the underlay when `modalDrawer` is true, fixes `boardSplit` and `viewSplit` false and places the surface under the workspace bar. The supplemental Penpot geometry derives from full-height D050, replacing obsolete open-card split references. Header/viewport positions must remain the same when opening and closing the drawer; avoid explicit content reflow from modal state. The supplemental table includes Changes and Mark from later tasks, so use it only for the TX-051 header and modality.
- Scope and sequence: TX-052 Changes and TX-053 Table Mark all as read remain separate children. No changes to filter/sort, row status, read actions or notification model are warranted here.
- Readiness: native test plan includes 1360,1024,810, shared active-count values (0,1,7,9999), ordinary and all-completed projects, live/external changes, query with/without Due, no matches, separator geometry and action focus, modal underlay constraints, and prior shell/board scroll checks. These are sufficient regression criteria before reviewing actual code and test output. The physically constrained wrap path should be exercised by the available compact fixture if it is not reachable in the normal minimum window.

No source, Git or GUI changes were made for this review.

## Production static re-review

**Verdict: LGTM; native run still pending at this review.** Reviewed `Main.qml` diff and five related design/spec/test paths in the TX-051 worktree. WorkspaceSummary is shared; original Board heading object name is preserved, and both headings bind to the same active count. Search results use original `visibleTasks` and `tableRows` independently. No model logic, sorting, read actions, modal state, or callbacks were changed. Controls remain the existing native ones, and right-edge layout calculations match the 1360 readback. Flow handles wrap while due sort remains a separate compact control. The new native fixture asserts exact header typography, spacing and divider positions at all three supported sizes, matching table viewport, external completion/reopen, all-completed rows, empty project, 9999, query+Due, and keyboard focus. D050 test checks disabled underlay without movement on open/close. The regular modal and board-scroll smoke should also be run.

Nonblocking coverage observations: add-task updates are inherited from the existing reactive model and not exercised directly by this fixture; compact width under 380 is not reachable at supported window sizes, and compact sorting logic remains unchanged. Test and native screenshot outcome are for the implementation agent to confirm. No changes made.

## Final delta review

**Final verdict: LGTM for the seven-file TX-051 scope.** Rechecked the additional task-creation fixture and the two-line `tests/test_desktop.py` smoke runner registration. HS-009 is written together with a valid index extension and both live counters are asserted at `2 active`. The ordinary desktop smoke now runs the new header scenario. Exact native log `/private/tmp/tx051-native-final.log` records PASS for counts 7/1/0/2, completed and query+Due, external update and new task, header sizes and D050 underlay, keyboard focus. `/private/tmp/tx051-shell-native.log` records PASS for TX050 tabs, Due ordering/filters, explicit pins, discard guard, all-size modal and focus, Board viewport, Tab trap and wheel. `git diff --check` returned clean. Stress fixture output was empty at review time; 9999 remains unverified and is not included in the PASS statement. Compact widths below 380 are not in the supported normal window range. No production or Git changes were made by Goldfish.
