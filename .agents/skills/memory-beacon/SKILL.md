---
name: memory-beacon
description: Maintain a project's file-based PARA memory across chats. Find active decisions and their evidence, record owner choices, and reconcile changed sources.
---

# Memory Beacon

Use the project selected in `memory/beacon.json`. Answer in the user's language. Start with the SessionStart handoff, or run `./.bin/beacon start` when it is missing. Read the active register and follow its source links for details. Other projects have their own registers and budgets. Use the approved review as evidence for a visual, and follow its code and test references when discussing implementation.

## Before recording a decision

Identify the owner's choice and its effect on the current specification. When it conflicts with an existing requirement, keep the active decision. Save the proposal, the conflict and the exact specification path in the daily note, and ask the owner to resolve it. A draft stays a proposal. Reconfirmation of the same choice keeps its existing ID.

When an instruction supports two procedures with different results, name both procedures and ask which the owner intends. For example, comparing a reading after reopening could mean reading the saved value or making a new measurement. Wait for the answer before creating a decision document or card. Preserve the original words and the open question in the daily note and summary. Use the user's language for the handoff. The watchdog reads “Open question” and “Открытый вопрос”.

Once the choice is clear, record it in the same turn. Missing equipment can delay verification while the decision itself is accepted. Write the decision under the configured `decision_dir` (create the directory when needed) with the owner, their words or source, and the chosen procedure. Add a milestone to `memory/projects/<project>/items.yaml` using the register's existing ID convention. Each card has `id`, `fact`, `category`, `status` and `source`. Link a replaced card with `status: superseded` and `superseded_by`. Keep earlier cards and source documents intact. Keep the blocker in the handoff. When the owner answers an open question, append the resolution to the journal, keep the original question in its history and remove the question from the current summary.

Then run `./.bin/beacon pin <decision-path> --input <specification-path>` with each relevant source as a separate `--input`. This saves the reviewed version even if Git's object store is read-only. Finish with `./.bin/beacon start`, inspect warnings and report the decision ID.

## When a source changes

REVIEW lists the path, the old and new versions and the affected cards and decisions. Read the changed passage. For a changed fact, preserve its existing card and wording, mark it superseded, link its replacement, and add the new active card with a new ID. Keep unrelated facts and decisions intact. Put the exact supporting excerpt in a `quote` field on a sourced text fact. For a paraphrase, keep its wording in `fact` and its literal evidence in `quote`. Update the summary if needed. After this reconciliation run `./.bin/beacon pin <source>`, then `./.bin/beacon start`. Record the outcome and outstanding questions.

Keep data gathering and proposals distinct from confirmed findings. Record the evidence for each finding. Read `source_dirs` in `memory/beacon.json` to find the project’s incoming documents. Keep sources and code at their project paths and cite paths relative to the repository root. Keep dated working notes at `memory/YYYY-MM-DD.md`, preferences at `memory/MEMORY.md`, and the current handoff in the project summary.
