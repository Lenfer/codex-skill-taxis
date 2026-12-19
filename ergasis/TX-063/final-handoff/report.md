# TX-063 integration handoff: accepted merge and separate root patch

Read-only review of actual branches; only newly created temporary handoff artifacts are written. This handoff partitions the already reviewed final candidate without changing its production/test behavior. It assumes the accepted TX-064 history contains TX059 and TX050→TX051→TX052/TX053, including fully accepted TX053 commit e8d0f35 (TX051 merge). Root source is 08a14c7287026e914f3d673d97b383f7ca3a442c. The previous independent full native preflight had 37 PASS; the refined test-only helper extraction was checked separately. Neither merge-only intermediate nor actual committed root is claimed to have completed a full release suite.

## 1. Accepted semantic merge only

Perform the ordinary authorized merge of accepted TX-064 into TX-063 (root). Keep all source/docs/asset files merged normally from the two branch histories. Resolve conflicts by comparing the explicit `merge-source/` tree and `merge-paths.txt` (18 paths) in this directory. It holds the accepted semantics and the necessary adaptations of previous tests for D050 full-height modality, including project actions after hiding pins, retaining drafts, planning on closed Board and rejecting actions under modal, scroll anchors, Board/Table common headings, passive Changes and Table Mark/read. It deliberately contains the pre-wheel BoardLaneList and pre-wheel test, the baseline strict geometry tests, and the accepted standalone TX053 fixture. The file `workspace_table_read_aggregate.hpp` is absent until step 2. Some paths in the map are already identical to one branch; no need to overwrite these when the ordinary merge produced the same bytes. The map includes existing docs/resource unions, not all new files added by either branch.

Run the SHA check from the actual root checkout after resolving, before staging/committing the accepted merge:

```sh
shasum -a 256 -c /private/tmp/tx063-final-handoff/merge-source.sha256
shasum -a 256 -c /private/tmp/tx063-final-handoff/merge-build-inputs.sha256
```

Both maps are relative to project root. If docs have an independently accepted provenance update, compare that exception explicitly; keep build input checks exact. Resolve paths individually and verify actual Git conflict/index/branch scope. Do not copy temporary trees, caches, reports or binaries. Preserve Git history, tracked file modes and symlinks. No root-extra hunks should be staged in this merge commit. Commit only as authorized by owner approval of the parent branch and necessary resolutions. The initial accepted intermediate intentionally leaves the discovered narrow-wheel regression for the subsequent explicit root own fix; this partition implements the owner's separate review structure rather than representing that intermediate as release-ready.

### Derivation

- `<050>/preview-resolution.patch` contains accepted D050 necessary merge semantics before late narrow-wheel fix. `<050>/preview-resolution-final.patch` adds exactly one Main binding, the BoardLaneList wheel fallback and the 26-line wheel regression. For accepted merge baseline, restored original `BoardLaneList.qml` from 08a14c7 and reconstructed `tests/board_scroll.hpp` by applying the pre-wheel patch section strictly to exact root blob. Removed exactly one `explicitVerticalWheel` binding from final Main, retaining later TX051–053 additions, project isolation, D050 and detached taskRows.
- `<053>/strict-geometry-tests.patch` reversed with zero fuzz against temp files after removing one root cross-action include. Exact `desktop_smoke.cpp` then matched `<053>/preview-053-exact-merge.sha256` pre-extra hash. Accepted `workspace_table_read.hpp` taken byte-for-byte from e8d0f35, hash also matches that pre-extra manifest. Final remaining files copied from the refined source unchanged. The eight-file pre-extra map includes later accepted branch-only docs/fixtures outside conflict paths; normal merge retains these. No cumulative patch is reapplied blindly.

## 2. Separate root-owned candidate (unstaged until TX-063 approval)

After accepted merge commit, verify worktree/index clean of unrelated edits in paths below and apply exactly once:

```sh
git apply --check /private/tmp/tx063-final-handoff/root-extra.patch
git apply /private/tmp/tx063-final-handoff/root-extra.patch
shasum -a 256 -c /private/tmp/tx063-final-handoff/final-resolved.sha256
shasum -a 256 -c /private/tmp/tx063-final-handoff/final-build-inputs.sha256
```

The patch only changes seven paths listed in `root-extra-paths.txt`:

| Path under `src/ergasis/` | Separate root work |
| --- | --- |
| `BoardLaneList.qml` | Previously reviewed 24 px discrete vertical wheel fallback limited to horizontal overflow after modal. |
| `Main.qml` | Binds fallback to actual horizontal overflow. |
| `tests/board_scroll.hpp` | Narrow post-modal real vertical, pixel and horizontal wheel regression. |
| `tests/desktop_smoke.cpp` | Stable rendered tile frames before unchanged strict links geometry assertions, legacy D050 actual scene height assertion, cross-action `dock_badge.hpp` include. |
| `tests/workspace_shell.hpp` | Two precise actual-scene-height D050 assertions; existing width, y=0 and modal guards remain. |
| `tests/workspace_table_read.hpp` | Test-only real cross-action Dock/project/sidebar check calls; 198 lines per repo directive. |
| `tests/workspace_table_read_aggregate.hpp` | New 38-line extracted test helper preserving all assertions and six aggregate values. |

`git apply` alone does not stage modifications or the new helper. Do not use `--index` or `--cached` here. If checks pass, run a fresh release build and complete exact root native and other release candidate tests on this amended working tree. The previous preflight evidence does not transfer to an unverified new Git SHA. Provide final owner's acceptance with exact diff and evidence before committing the seven root-owned files. After approval, create exact approved commit, verify its tree matches tested working files, and merge in accordance with approved project scope.

## 3. Verification / lineage

Reconstruction of final candidate was actually performed in separate `verified-reconstruction/`: root-extra patch applied with zero fuzz, all 19 file SHA-256 entries matched the reviewed refined source, and `git apply --check` passed against merge-only tree. Full build input manifest consists of 191 tracked regular files under `src/` or `design/assets/` (union of both branch trees plus explicitly new test helper); merge variant 190. The refined original source was independently checked against `final-build-inputs.sha256`. Generated Python cache excluded. Previous reports:

- `/private/tmp/tx063-050-preflight/report.md` and `wheel-goldfish.md`, `preview-resolution.patch`, `preview-resolution-final.patch` and `preview-resolved*.sha256`.
- `/private/tmp/tx063-051-preflight/report.md`, `/private/tmp/tx063-052-preflight/report.md`, `/private/tmp/tx063-053-preflight/report.md`, and `/private/tmp/tx063-053-preflight-refined/report.md`.
- `/private/tmp/tx063-053-preflight/full-native.log` (37 PASS, original root candidate prior to test helper extraction); refined `/private/tmp/tx063-053-preflight-refined/cross-native.log` and `cross-offscreen.log` verify helper refactor. `/private/tmp/tx063-final-integration-goldfish.md` final LGTM.
- Exact resolved source bytes used are `/private/tmp/tx063-053-preflight-refined/source`; no change made to either original preflight or actual Git working trees.
