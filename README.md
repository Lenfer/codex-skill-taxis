<img src="design/assets/taxis-phalanx-readme.png" alt="TAXIS" width="324" height="112">

# Taxis · Project structure for Codex

Taxis helps you organize project documentation, design files and research. A handoff includes the agreed Elephant & Goldfish Model (EGM) documents and editable designs when available. The name comes from the Greek word for order and arrangement.

Open this repository in Codex and try `$project-structure Check this project's structure and list any discrepancies.` To request changes, specify the target project and the scope of the work.

## From idea to task

Describe the idea in chat, even before a repository exists. Taxis helps draft a brief and define the smallest experiment that could disprove the idea. Agree on what would justify continuing, changing direction or stopping.

Taxis uses [LPlan](src/project-structure/references/planning.md) whenever you need to decide scope, behavior, appearance or acceptance criteria, including during review, design or implementation. EGM chooses the engineering workflow and depth for the current task. LPlan shows each recommendation with a collapsed explanation in Visualize. Reply directly in chat without a form or a separate prompt. Use your own words or use `3b` to accept the first two recommendations and choose option B for the third. Later items stay open. Questions stay in chat. A direct request to do work uses one Ergasis card unless you opt out. If intent is unclear, Taxis asks first. As soon as the chat has its own task ID, it takes the title `ID — short name`. Clear fixes skip the discussion.

Every change starts with updated documentation and an independent EGM Goldfish review of affected scenarios. Visual changes then go through Design and approval in Penpot before implementation. Test the task and related behavior on the final version. Run the full project suite on each release candidate. See the [change process](docs/designs/taxis.md#порядок-любого-изменения).

## Repository map

| Path | Contents |
| --- | --- |
| [docs/](docs/README.md) | EGM documentation, including specifications for Taxis, Ergasis and the task card |
| [design/](design/README.md) | Original designs and working copies of incoming designs |
| [eisodos/](eisodos/) | Original source materials, including the project brief |
| [ergasis.yaml](ergasis.yaml) | Task index for the project board |
| [ergasis/](ergasis/) | YAML task cards and their attachments |
| [memory/](memory/README.md) | Memory Beacon setup and status |
| [src/](src/) | Skill source, Ergasis, tests and deployment scripts |
| [AGENTS.md](AGENTS.md) | Project rules for contributors and agents |

Create `design/` and `src/` when you have the first design or code to store. Keep local commands in `.bin/`. Use `_outputs/` for exports, `_reports/` for reports, `_research/` for experiments and `_work/` for intermediate files. Git ignores these local directories except for the root `.bin/beacon` launcher.

## Ergasis task board

[Download Ergasis](https://github.com/Lenfer/codex-skill-taxis/releases/latest) for macOS on Apple silicon, Windows x64 or Debian 13 on amd64. The macOS and Windows archives include the desktop app and the CLI. The Debian package uses the system Qt runtime and declares its dependencies for APT.

Open a folder containing `ergasis.yaml` to load the project. The [Qt Quick client and CLI](src/ergasis/) share the same YAML files. You can switch between the board, table and timeline, open a task card, edit its details, manage links and attachments, join a discussion and review work. Create tasks from a Codex chat using the CLI.

- Task IDs stay fixed. Each due date is a single calendar date. Comments support replies and retain their IDs when edited.
- Expanding a change list marks only the events in the current selection as viewed. Set `ERGASIS_REDUCED_MOTION=1` to keep the indicator static.
- The task card records status changes, review decisions and completion in the task history.

The [business requirements](docs/designs/ergasis-business.md) describe acceptance scenarios. The [task card specification](docs/designs/ergasis-card.md) covers visual Markdown editing in descriptions and comments, including lists, bold, italic, underline, strikethrough and editable tables pasted from the clipboard. It also covers description checklists and inserting images by pasting, dragging or selecting a file, then moving or resizing them in the editor.

### Work with tasks

Run the CLI from the project root or pass `--project DIR` to select another project. The local Taxis checkout uses `.bin/ergasis-cli` after installation. Release archives include the CLI under `bin/`.

```sh
ergasis-cli find
ergasis-cli show TX-007
ergasis-cli check
ergasis-cli create --caption "Check task links" --description "Verify dependencies against the index" --type task --tag ergasis --tag cli
```

Use `find` to search, `show` for a summary and `check` to validate the project. Run `sync` to preview repairs and `sync --apply` to write them. See `--help` for the full command list.

Every new task needs a type of `feature`, `epic`, `task` or `bug`. Add tags for components, sections or importance when useful. Repeat `--tag` for multiple tags. Edit the type and tags in task properties or use `ergasis-cli update ID --type TYPE --tag TAG`.

On macOS, if Ergasis is installed in the global skill, run `~/.codex/skills/project-structure/scripts/open-ergasis.sh /path/to/project` to open a project. Supply more paths to open several projects, or omit them to reopen the last project.

### Build and package

Use a C++20 compiler, CMake 3.21 or later, Qt 6.8 with Quick, Quick Controls 2 and SVG support, and yaml-cpp 0.8. Set `CMAKE_PREFIX_PATH` if Qt or yaml-cpp is installed in a custom location. To fetch yaml-cpp during configuration, add `-DERGASIS_FETCH_YAML_CPP=ON` to the first command.

```sh
cmake -S src/ergasis -B src/ergasis/_dist -DCMAKE_BUILD_TYPE=Release
cmake --build src/ergasis/_dist --config Release
cmake --install src/ergasis/_dist --config Release --prefix src/ergasis/_dist/package
```

The installed macOS bundle is at `src/ergasis/_dist/package/ergasis.app`. To build a Debian 13 package, configure with `-DERGASIS_DEPLOY_QT=OFF`, build and run `cpack --config src/ergasis/_dist/CPackConfig.cmake -G DEB -B src/ergasis/_dist/package`.

The [pre-commit hook](src/ergasis/hooks/pre-commit) checks the staged snapshot. Run it manually with `python3 src/ergasis/hooks/pre-commit`. Put `ergasis-cli` on `PATH` or set `ERGASIS_CLI` to its absolute path. CI checks the committed project and runs the [CLI integration tests](src/ergasis/test_cli.py).

## Organize a new project

Initialize Git locally, including for research projects. In `.gitignore`, put `.bin/`, `!/.bin/`, `/.bin/*` and `!/.bin/beacon` on consecutive lines. From the project root run `python3 .agents/skills/project-structure/scripts/setup_beacon.py PROJECT_ID` with the installed Taxis package. On another machine pass `--installer /path/to/memory-beacon/install.py`. This activates Memory Beacon with incoming files in `eisodos/` and decisions in `memory/decisions/`. Repeat after cloning. Review the SessionStart hook in Codex before trusting it.

Group code under `src/` by component, such as `api/`, `backend/`, `crawlers/`, `frontend/`, `admin/`, `backoffice/`, `site/` or `landing/`. Keep component tests alongside the code and cross-component tests in `src/tests/`. Keep stack configuration, dependencies, local builds (`_dist/`) and temporary files (`_tmp/`) under `src/`. Put deployment scripts in `src/deploy/` and CI configuration where the provider expects it.

## Branches and releases

When working without a card by request, use a short name in place of the ID and record both branches in the report. Give each tracked task its own branch named `codex/<type>/<ID>`, such as `codex/bug/TX-042`. Branch from `dev` or the immediate parent branch. Once the task is accepted, merge it back into that branch. Merge the parent into its own base only after the parent is accepted. Promote tested release candidates to `master` and tag releases there. GitHub Actions checks both branches. Projects with deployment environments can deploy successful builds from `dev` to development and from `master` to production. Taxis itself only needs CI and release packaging.

## Review temporary files

Ask `$project-structure` to review temporary files. Taxis checks their age and references in the project and active chats, then saves a dated report in `_reports/taxis-cleanup/`. Deleting files requires a separate request. See the [cleanup procedure](src/project-structure/references/cleanup.md).

## Validate the skill

Run these checks from the repository root with Git and Python 3.9 or later.

```sh
python3 src/deploy/check.py
python3 src/tests/test_cleanup.py
```
