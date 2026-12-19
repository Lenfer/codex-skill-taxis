# TX-048 — independent Goldfish code review (18 Dec 2026)

**Verdict: changes requested.** One material defect in publication under concurrent installation.

- The publisher moves the existing bundle aside, moves the new bundle in, then independently repeats that operation for CLI. No cross-process lock spans these operations. Two installs of differing versions can both report success and leave a mismatched GUI/CLI pair. This was reproduced with a temporary instrumented copy of `src/ergasis/publish-macos-bundle.cmake`, inserting only a two-second scheduling delay after A publishes its bundle. B then completed through the unmodified script and A resumed. Both returned 0, final GUI marker B and CLI marker A. Serialize publication and rollback by a stable lock keyed to the destination prefix. The lock must stay valid for any pending waiter.

Other observations and checks:

- `Ergazis.app` and `ergasis.app` are distinct spellings (`z` versus `s`), even on case-insensitive APFS. Sequential migration preserves legacy directory and previous CLI on failure. Both new Python tests passed with CMake in the existing candidate toolchain PATH.
- CLI install RPATH is `@executable_path/../Ergazis.app/Contents/Frameworks` in the deployed binary. `codesign --verify --deep --strict` on the deployed application and `codesign --verify --strict` on the deployed CLI returned zero. Info.plist identifier is `local.taxis.ergasis`.
- New CI path matches the final bundle. No stale production references were found beyond deliberate references to the staging/legacy package. The opener prioritizes the new path, falls back to the old path and respects an explicit override. No Windows/Linux distribution or release archive naming changes in the diff.
- Both supplied screenshots `/private/tmp/tx048-candidate/deployed-hover-{1,2}.png` show the exact tooltip `Ergazis`. Screenshot inspection alone does not independently establish process identity or restart history.
- A failed publish leaves the unique staging directory for inspection even on successful rollback. This can accumulate Qt copies after repeat failures, but no incomplete published pair remains under the sequential failure paths tested.

No repository files were modified and no GUI tests were run by this reviewer.

## Follow-up — locking fix

**LGTM.** The stable per-prefix `file(LOCK ... GUARD PROCESS)` is acquired before inspecting or moving either public target. Its lifetime includes all backup, publication, rollback, manifest and temporary cleanup operations. The new regression pre-holds the lock, starts two real publishers, verifies neither can touch the public pair until release, then verifies both complete successfully with a consistent pair and unchanged lock inode. All three Python tests passed with the same candidate CMake toolchain (0.499s). I independently repeated my previous forced-interleaving reproduction after the fix: both installers returned 0; final GUI B and CLI B. `git diff --check` also passed. The original material defect is resolved.
