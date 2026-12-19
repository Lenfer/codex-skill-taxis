# TX-063 · Final actual candidate release verification

The tested source was the actual project root `/Users/lenfer/_work/01-active/codex-skill-taxis`, branch `codex/epic/TX-063`, HEAD `35f01bb31f39d0d2dd959a34b0c1b84c54997520`, plus the reviewed root integration changes already present in its working tree. HEAD remained identical throughout and the index was empty at the beginning and end. No project sources, board cards, memory, Git staging or installed application were modified by this verification.

All **191/191 build-input SHA-256 checks matched** before configuration, after full native/package tests, and after stress. The exact manifest `/private/tmp/tx063-final-handoff/final-build-inputs.sha256` has SHA-256 `0c8020d7050a92fb915903a05340c5667ab2019ef68c1bbc69bd6a786a1f859a`. Logs are `input-check-before.log`, `input-check-post-native.log` and `input-check-after.log` in this directory. Built and packaged executable digests are in `binaries.sha256`.

## Release build and package

Fresh out-of-tree native arm64 Release build in `build/` with Qt 6.8.3 from the verified local SDK. CMake used `-DCMAKE_BUILD_TYPE=Release -DERGASIS_FETCH_YAML_CPP=ON -DFETCHCONTENT_SOURCE_DIR_YAML_CPP=<local checkout> -DERGASIS_BUILD_DESKTOP_TESTS=ON -DERGASIS_DEPLOY_QT=ON` and explicit local SDK prefix. The yaml-cpp 0.8.0 checkout was clean at `f7320141120f720aecc4c32be25586e7da9eb978`, with `YAML_BUILD_SHARED_LIBS=OFF` confirmed in `build/CMakeCache.txt`. No network was used. Configuration and build (parallel 5) exit 0, `config.log` and `build.log`. No rebuild between regression groups.

| Check | Result | Evidence |
|---|---|---|
| Full Cocoa native desktop `python3 -B src/ergasis/tests/test_desktop.py build/ergasis-smoke shots/full` | Exit 0, 37 PASS, 183.27 s, 120 captured files | `full-native.log`, `shots/full/` |
| CLI exact source `python3 -B src/ergasis/test_cli.py build/ergasis-cli` | Exit 0, 2 PASS summaries, 4.09 s | `cli.log` |
| CMake install to disposable `package/` | Exit 0, Ergazis.app and bin/ergasis-cli | `install.log` |
| Strict deep app signing and strict CLI signing | Both exit 0, valid on disk | `codesign-app.log`, `codesign-cli.log` |
| Packaged dependencies | Qt 6.8.3, no dynamic yaml-cpp dependency | `otool-app.log`, `otool-cli.log` |
| Packaged CLI help and read-only `--project <actual project> check`, cleared Qt/DYLD environment | Both exit 0, board `{"errors":[],"ok":true,"repairs":[]}` | `package-cli-help.log`, `package-cli-board-check.log` |
| Packaged Cocoa startup, cleared Qt and DYLD paths | Exit 0, native window and legacy board opened, 0.90 s | `package-startup.log` |
| 10,000 actual card YAML files, 9,999 active and one complete, 1360/1024/810 header geometry | Separate offscreen stress on same final executable, exit 0, 40.59 s | `stress.log`, `shots/stress/` (six frames) |

## Native coverage and limitations

The full run passed on its first and only attempt, with the stock test runner using native Cocoa and its existing software Quick renderer / explicitly scoped offscreen modes. It exercised legacy YAML, task links and journal recovery, Board read/checkpoints, native Dock and project badges, project removal/rollback/fallback/restart, local writes, both strict links groups, TX044 scroll and TX049 drag/atomic planning, TX050 shell/modal/focus/wheel/Due/pins, TX051 headers and active counts, TX052 real and synthetic Changes counts (99,999), TX053 six project sidebar/Dock aggregate checkpoints plus reads/rollback/restart, galleries 0/1/2/3/12 and TX018 reports/Markdown/review. All 37 PASS lines are in `full-native.log`. Informational Qt font alias and animation timer messages occurred, and the invalid planning inputs were expected rejection cases. No FAIL, traceback, timeout or retry occurred.

The separate bounded stress runner copied from the previous integrated TX051 fixture (`/private/tmp/tx063-051-preflight/stress_bounded.py`) generated 10,000 disposable YAML cards and exercised actual final `--workspace-headers` mode, including its strict geometry assertions. Screenshots at 810 px for Board and Table were visually inspected, including 9999 active, 9994 Backlog, Completed 1/10000 and all right header commands. No overlaps in those headers. Stress used `QT_QPA_PLATFORM=offscreen` separately from the full Cocoa suite. Maximum RSS 450,297,856 bytes. Windows/Linux CI was outside this local macOS verification.
