# Taxis · A project structure for Codex

Taxis is a Codex skill for organizing a Git project so you can pick up the work in a fresh chat.

Which mockup did you approve? Why did you choose it? With Taxis, you can open the task in Ergasis, the desktop board, and follow the links from the approved files back to the original brief.

[Try Taxis on one file](#1-install-the-skill-for-one-project) · [See a review in Ergasis](#3-review-the-result-in-ergasis) · [Browse the repository](#repository-map)

![A pile of loose papers beside a helmet. In Taxis, work flows from Inbox through Docs and Design to Code. Tasks sits in the middle, with links to Memory and each stage of the work.](design/assets/taxis-structure-09.jpg)

## From a brief to a working screen

You're building Field Notes, a mobile guide to a lighthouse. The curator sends you a BricsCAD drawing and asks for a sample logbook that teachers can download before a visit. By Friday, the drawing is still in Downloads and you have two versions of the download screen called `final`.

With Taxis, you keep the drawing and brief together. The task card links to the screen you chose and the test for the download. If someone asks why the sample has to work before a visit, you can follow the decision back to the curator's request.

| In the diagram | In the repository | What you'd keep there for Field Notes |
| --- | --- | --- |
| Inbox | `eisodos/` | The curator's original brief and drawing |
| Memory | `memory/` | The decision to offer a sample before the visit and a link to its source in Memory Beacon |
| Docs | `docs/` | The download requirement and its [EGM review](#who-checks-the-work) |
| Design | `design/` | The editable mockup of the download screen |
| Code | `src/` | The download handler and its tests |
| Tasks | `ergasis/` | The Ergasis card with links to the work, feedback and approval |

The board index lives in `ergasis.yaml` at the project root. You can start with the folders you need. In an existing project, ask Codex to map the current layout and leave the files where they are.

## Try it on one file

A month later, you find `_outputs/export.csv`. Is it a throwaway export or the sample teachers need? Try the check in a scratch project. The check leaves the file in place.

### 1. Install the skill for one project

Use a scratch Git checkout with a clean `dev` branch and at least one commit. Start in its root. You'll need Git, Python 3.9+, a POSIX shell and a separate checkout of this repository. Set `TAXIS` to the path of that checkout. Pick a scratch project with no existing Taxis installation or Ergasis board.

```sh
TAXIS=/path/to/codex-skill-taxis
mkdir -p .agents/skills
cp -R "$TAXIS/src/project-structure" .agents/skills/
python3 .agents/skills/project-structure/scripts/cleanup.py --help
```

If you see the scanner's help, you can already [run a local file check](#2-give-codex-a-file-to-investigate). Copying the skill leaves your existing files in place. It installs neither the desktop app nor the CLI.

For the full walkthrough, [download Ergasis](https://github.com/Lenfer/codex-skill-taxis/releases) or [build it from source](#build-and-package).

- On macOS with Apple silicon or Windows x64, unpack the archive and add its `bin` directory to `PATH`. Keep the app and CLI together.
- On Debian 13 amd64, install the downloaded package with APT. For version 0.4.2, run `sudo apt install ./ergasis_0.4.2_amd64.deb`. APT handles the system Qt dependencies.

Check that Codex can run `ergasis-cli` from its `PATH` or the project's `.bin/` directory. Use a session that supports Goals, chat titles and independent subagents. For project changes, install the [EGM plugin for Codex](https://github.com/google/elephant-goldfish-model/blob/main/docs/codex.md) and start a fresh session. The [skill instructions](src/project-structure/SKILL.md) are in Russian. You can ask for the report in English.

### 2. Give Codex a file to investigate

Stay in the scratch checkout. These commands create the Field Notes board and its two sample files. **Use a folder where all three files are new.** The commands overwrite existing files with the same names.

```sh
mkdir -p _outputs
echo 'sample' > _outputs/export.csv
echo 'See _outputs/export.csv' > README.md
cat > ergasis.yaml <<'YAML'
schema_version: 1
project:
  name: Field Notes
  prefix: FN
next_number: 1
tasks: {}
YAML
```

Open the scratch project in a fresh Codex chat and give it this task.

> $project-structure Check now which temporary exports we can remove. Create a task on the Field Notes board. Save a cleanup report, explain what still uses each file and tell me what you couldn't check. Leave every file in place. Do not commit, merge or push, even after approval. Send the report to Ergasis for review and give me the card ID and report path.

An example reply for this board would be:

> **FN-1** is ready for review. Keep `_outputs/export.csv`. The README points to it. I couldn't check chat history. Nothing was deleted. Report saved to `_reports/taxis-cleanup/20261218T132230Z-718cb27f.json`.

You can check that answer yourself. Run `python3 .agents/skills/project-structure/scripts/cleanup.py . --record` in the scratch project. Each run writes a new dated JSON file. This is what the [Taxis scanner](src/project-structure/scripts/cleanup.py) found in our run.

![The scanner recommends keeping _outputs/export.csv. It found a reference in README.md. The file is recent and visible to Git. Chat coverage is unchecked.](design/assets/taxis-cleanup.png)

Open `README.md` and you'll see the exact path. Removing the CSV would leave readers looking for a file that no longer exists. That's enough reason to keep it while you check whether it's the sample the curator meant.

The scanner can miss a path assembled in code. Codex checks available chats separately. The scanner alone reports `unchecked`. Read [how Taxis checks references](src/project-structure/references/cleanup.md) before acting on a recommendation, and check the full report for local paths before sharing it.

### 3. Review the result in Ergasis

Open the same folder in Ergasis. Search for the ID Codex gave you or open **FN-1** under **In Review**. Select the JSON under **Files** and compare the report with the README.

![Ergasis shows FN-1 in review. The first round lists the verified report, the work summary, a review note field and both decision buttons.](design/assets/ergasis-review.png)

**Files verified** means the report matches the version Codex submitted. You decide whether it answers your question.

Check your project's Git rules before approving. Under [Taxis Git Flow](src/project-structure/SKILL.md#git-flow), accepting a final result in chat or on the board can authorize Codex to commit the accepted changes and merge them into the parent branch. The sample prompt explicitly forbids commits, merges and pushes.

- Choose **Approve round 1** to accept the report and complete the card. Deleting the CSV would take a separate request.
- If you want to know more, write a review note such as "Can we regenerate this CSV if we lose it?" and choose **Request changes**. Codex can continue on the same card.

<details>
<summary>What we tested and what the screenshots show</summary>

We copied the skill into a local Git project and ran the scanner. A Qt text viewer shows selected fields from its JSON report. The second screenshot shows the running Ergasis desktop app with sample data. We created FN-1 through the CLI, prepared its Git branch before `start`, submitted the report and simulated approval on the test board. The card reached `completed` and the board passed `check`. The chat exchange is an example. We tested the underlying commands separately.

</details>

## Who checks the work?

Suppose you ask Codex to change the cleanup rule to "remove unused exports." Does a file count as used if only the README mentions it? The [Elephant & Goldfish Model (EGM)](https://github.com/google/elephant-goldfish-model) gives that question to a reviewer who hasn't followed the conversation.

![Elephant sends the draft and selected sources to Goldfish. Goldfish sends findings back to Elephant for revision.](design/assets/taxis-egm.svg)

**Elephant** is the agent working with your project context. It writes the proposed rule and the cases to test. **Goldfish** reads the draft in a fresh conversation, with the sources selected for that review. The reviewer can still read shared files. If the draft overlooks links in documentation, Elephant can add the README example and have the revision checked. You settle open questions and decide whether to accept the result.

The [Codex integration](https://github.com/google/elephant-goldfish-model/blob/main/docs/codex.md) explains how to keep the review independent. Either role can use different models. The Python scanner and Ergasis file checks run locally without an AI model.

<details>
<summary>Which models did we use for this README?</summary>

The local Codex configuration selected Astra (`gpt-6.3-astra`, medium reasoning). We requested an Astra subagent with reasoning set to max for the banner layout and the editorial pass. ImageGen produced the helmet, papers and folders. We launched the independent reviewers without a model override. The runtime didn't report an individual model ID for each reviewer.

</details>

## Ergasis task board

A question stays in chat. Give Codex a task and it looks for an existing card before creating one. It shows you the card ID and asks whether to start now or leave it for later, unless you already specified when to start. A Planned card waits for the owner’s decision. Goal, the work branch and implementation begin only at the authorized time. If you'd prefer to work without a card, say so. You can also accept a particular result in chat. Codex records your decision on the board once it verifies the version.

When you have a choice to make, [LPlan](src/project-structure/references/planning.md) brings it back to the chat. Should teachers be able to download the logbook without signing in? You can expand the reasoning behind a recommendation with the optional Visualize plugin or read the same choices in plain text. Reply in chat. Agreeing to a plan leaves the finished work open for review.

The [Qt Quick client and CLI](src/ergasis/) read and write the same YAML files. Open a folder containing `ergasis.yaml` and switch between the board, table and timeline. On a card you can edit details, manage links and attachments, discuss the work and review the result.

<details>
<summary>Task history, editing and notifications</summary>

Task IDs stay fixed. A due date is a single calendar date. You can reply to a comment or edit it without changing its ID. The card history records status changes, review decisions and completion.

Expanding a change list marks only events in the current selection as viewed. Set `ERGASIS_REDUCED_MOTION=1` to keep the indicator static.

The [business requirements](docs/designs/ergasis-business.md) describe acceptance scenarios. The [task card specification](docs/designs/ergasis-card.md) covers visual Markdown editing in descriptions and comments, including lists, bold, italic, underline, strikethrough and editable tables pasted from the clipboard. It also covers description checklists and how to paste, drag, select, move or resize images in the editor.

</details>

### Work with tasks

Run the CLI from the project root or pass `--project DIR`. The Taxis checkout uses `.bin/ergasis-cli` after installation. These examples use the Taxis board. Substitute a task ID from your own board for `TX-007`. The final command creates a task.

```sh
ergasis-cli find
ergasis-cli show TX-007
ergasis-cli check
ergasis-cli create --caption "Check task links" --description "Verify dependencies against the index" --type task --tag ergasis --tag cli
```

Use `find` to search, `show` for a summary and `check` to validate the project. Run `sync` to preview repairs and `sync --apply` to write them. See `--help` for the full command list.

Give each new task one type, either `feature`, `epic`, `task` or `bug`. Tags are optional. Repeat `--tag` for multiple tags. You can change both in task properties or with `ergasis-cli update ID --type TYPE --tag TAG`.

On macOS, if Ergasis is installed in the global skill, run `~/.codex/skills/project-structure/scripts/open-ergasis.sh /path/to/project`. Supply more paths to open several projects, or omit them to reopen the last project.

## How Taxis handles other requests

If all you have is an idea, ask Codex to draft a brief and name an experiment that could change your mind. For changes to an existing project, EGM sets the depth of the review. Update the documentation first and have Goldfish check the affected scenarios. For visual changes, use Design and get approval in Penpot before implementation.

For code changes, Taxis uses Graphify to find callers and dependencies. Check the graph against the source and refresh it after editing. Run targeted tests for each task and the full suite on a release candidate. See the [code guidelines](src/project-structure/references/code-directives.md) and [change process](docs/designs/taxis.md#порядок-любого-изменения).

## Organize a new project

Initialize Git locally, including for research projects. Copy the skill as in [step 1](#1-install-the-skill-for-one-project) and link its local `SKILL.md` from `AGENTS.md`. Create directories as you have material to put in them.

Keep local commands in `.bin/`. In `.gitignore`, put `.bin/`, `!/.bin/`, `/.bin/*` and `!/.bin/beacon` on consecutive lines so Git can track the root Beacon launcher. Ignore `/_outputs/` for exports, `/_reports/` for reports, `/_research/` for experiments and `/_work/` for intermediate files.

Memory Beacon has a separate installer. From the project root run `python3 .agents/skills/project-structure/scripts/setup_beacon.py PROJECT_ID`. If the installer is outside the default location, pass `--installer /path/to/memory-beacon/install.py`. The script configures `eisodos/` for incoming originals and `memory/decisions/` for decisions. Repeat after cloning. Review the SessionStart hook in Codex before trusting it.

Group code under `src/` by component, such as `api/`, `backend/`, `crawlers/`, `frontend/`, `admin/`, `backoffice/`, `site/` or `landing/`. Keep component tests alongside the code and cross-component tests in `src/tests/`. Keep stack configuration, dependencies, local builds (`_dist/`) and temporary files (`_tmp/`) under `src/`. Put deployment scripts in `src/deploy/` and CI configuration where the provider expects it.

## Review temporary files

Ask `$project-structure` to review temporary files. Codex checks their age, references in the project and any current chats it can access. Each run saves a dated report in `_reports/taxis-cleanup/`. See the [cleanup procedure](src/project-structure/references/cleanup.md) for coverage limits and the checks to repeat before a separate deletion request.

## Repository map

| Path | Contents |
| --- | --- |
| [docs/](docs/README.md) | EGM specifications and reviews for Taxis, Ergasis and the task card |
| [design/](design/README.md) | Original designs and working copies of incoming designs |
| [eisodos/](eisodos/) | Original source materials, including the project brief |
| [ergasis.yaml](ergasis.yaml) | Task index for this project |
| [ergasis/](ergasis/) | YAML task cards and their attachments |
| [memory/](memory/README.md) | Memory Beacon setup and status |
| [src/](src/) | Skill source, Ergasis, tests and deployment scripts |
| [AGENTS.md](AGENTS.md) | Project rules for contributors and agents |

## For maintainers

### Build and package

Use a C++20 compiler, CMake 3.21 or later, Qt 6.8 with Quick, Quick Controls 2 and SVG support, and yaml-cpp 0.8. Set `CMAKE_PREFIX_PATH` if Qt or yaml-cpp is installed in a custom location. To fetch yaml-cpp during configuration, add `-DERGASIS_FETCH_YAML_CPP=ON` to the first command.

```sh
cmake -S src/ergasis -B src/ergasis/_dist -DCMAKE_BUILD_TYPE=Release
cmake --build src/ergasis/_dist --config Release
cmake --install src/ergasis/_dist --config Release --prefix src/ergasis/_dist/package
```

The installed macOS bundle is at `src/ergasis/_dist/package/Ergazis.app`. To build a Debian 13 package, configure with `-DERGASIS_DEPLOY_QT=OFF`, build and run `cpack --config src/ergasis/_dist/CPackConfig.cmake -G DEB -B src/ergasis/_dist/package`.

The [pre-commit hook](src/ergasis/hooks/pre-commit) checks the staged snapshot. Run it manually with `python3 src/ergasis/hooks/pre-commit`. Put `ergasis-cli` on `PATH` or set `ERGASIS_CLI` to its absolute path. CI checks the committed project and runs the [CLI integration tests](src/ergasis/test_cli.py).

### Branches and releases

Once the owner authorizes execution, give each task its own branch named `codex/<type>/<ID>`, such as `codex/bug/TX-042`. Branch from `dev` or the immediate parent branch. If the owner asks to work without a card, use a short name in place of the ID and record both branches in the report.

Once the owner accepts the final version, merge it back into the immediate parent, subject to any explicit restrictions. The parent needs its own acceptance before you merge it into its base. Push only when authorized.

Promote tested release candidates to `master` and tag releases there. GitHub Actions checks both `dev` and `master`. Projects with deployment environments can deploy successful builds from `dev` to development and from `master` to production. Taxis itself uses CI and release packaging.

### Validate the skill

Run these checks from the repository root with Git and Python 3.9 or later.

```sh
python3 src/deploy/check.py
python3 src/tests/test_cleanup.py
```

[Illustration sources and credits](design/assets/taxis-project-notices.txt)
