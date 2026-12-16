# TX-024 · Review screenshots

## Decision and scope

The existing [review card](ergasis-card.md) shows the summary and a list of files. A Penpot export can be a PNG just like a capture of a running application. Choosing by extension would present mockups as evidence. The executor must explicitly select real captures, order them and explain each one. The app can validate the bytes and the version, but only the executor can attest to their origin. Keep the existing permissions, source files, review decisions and SHA-256 checks. General Markdown reports belong to TX-021. Board controls and the status header belong to TX-022 and TX-023.

The owner accepted [UX 01, components 02 and screens 03](../../design/ergasis-tx024.md). In a pending round, place the first full frame after Work summary and before a collapsed Files list. Show the caption below it. A single screenshot has no navigation. Without screenshots keep the existing layout and visible files. Show prior screenshots under their own summaries. Keep design files and source code in Files. Preserve comments, changes, keyboard access and the note when a newer round arrives.

Click a frame or Enlarge to open it inside the app. Wrap navigation in both directions with buttons and arrow keys. Escape or Close returns to the selected frame, prior scroll position and focus. Use a flowing layout for long captions and scrolling for content beyond the window. A changed or missing frame must never substitute another image. Let the owner inspect other frames and request changes. Disable approval when evidence fails verification. Historical errors do not invalidate another round. When the active round changes during enlargement, close the viewer before displaying the replacement. Keep the note, reject the old decision and require the reviewer to check the new version. A change to the caption or frame order changes the displayed version even if the image bytes stay the same.

When deleting a task, include its own screenshot copies from every round in the same preview, backup and recovery checks used for local attachments. Leave shared files, source captures and unrelated files alone. Refuse deletion if a private copy lacks a matching Git backup.

## Risks and limits

Limit each PNG to 16 MiB and 32 million pixels, and all screenshots in one request to 64 MiB. These bounds allow 4K captures while limiting the memory used to decode a frame and encode a recovery journal. Reject excessive or invalid input before writing. If storage fails before journal creation, leave the round unchanged. Write the task last. If a copy fails after the journal is saved, report the error and retry the pending transaction on the next project load after free space is restored. Never show a partially recorded round. The task ID in each filename prevents unrelated tasks from sharing a basename.

## Detailed Implementation Plan

1. Extend request-review in cli.cpp with repeatable pairs `--screenshot PATH --caption TEXT` in addition to the required summary and at least one --file. Pair by occurrence, require equal counts and nonblank captions. Only PNG captures inside the project are supported initially. Keep the normal file list separate from explicitly selected input paths. Example from the project root on a disposable task, replacing ID and the input paths with existing files.

   ```sh
   ergasis-cli request-review ID --summary "Checked both menus" --file src/ergasis/Card.qml \
     --screenshot build/left.png --caption "Parent menu" --screenshot build/right.png --caption "Child menu"
   ```

2. In Project::requestReview validate readable project-local files and decode PNG with Qt Gui. Link ergasis-cli with Qt6::Gui in CMakeLists.txt and retain QCoreApplication for headless use. Under the existing project lock, use the transaction journal for new files and the updated task together. Copy each frame into the task attachment directory, such as ergasis/TX-024/TX-024-round-2-1.png. Reject unsafe paths, symlink destinations and overwrites. Preserve earlier rounds. Existing reviews require no migration. A failed input check leaves the task and existing evidence unchanged. The project must include the copies when shared.

3. Keep all SHA-256 values in reviews[].files, including screenshot copies, so existing approval and current-round watchers cover them. Add an optional ordered screenshots sequence of maps with path and caption. Each stored screenshot path must occur once in the round’s screenshots sequence and have a matching key in files. Include the ordered metadata in the displayed version for illustrated rounds. Use the task revision and round number for stale decision protection. In card.cpp expose display files separately and return verified PNG bytes for only the requested frame, from the selected round. Check the bytes on display and enlargement. Reject a malformed reference, missing file or hash mismatch. Recheck the manifest on approval. Preserve return-to-work even on verification failure.

4. Reuse one Qt Quick gallery in Card.qml for pending and previous rounds. Use the existing review arrows and Golos Text. Limit image decoding to the selected frame per visible gallery. Use a modal viewer within the window. Hide the gallery only when the round has no screenshots. Include any new QML in both ergasis and ergasis-smoke resources in CMakeLists.txt. Keep other projects isolated and the original TX-020 unchanged.

5. Test CLI ordering, invalid inputs, cleanup of build inputs, missing or modified copies, blocked approval, return and resubmission. On a disposable project pass actual left and right menu captures through the CLI. At 1024 × 850 and 1360 × 850 verify 0, 1, 2, 3 and 12 frames, long unbroken captions, first, middle and last frames, wrap, keyboard close, scroll, focus, note, approval, history and restart. Compare native captures with series 03. Run the existing CLI and desktop regressions. Record limits and the tested revision in TX-024.

6. Extend deletion planning in project.cpp to collect owned screenshot paths from all reviews alongside attachments. Keep path containment, cross-task references and Git checks. Test owned, shared and unbacked copies, including two tasks at the same round and ordinal, then a screenshot genuinely referenced by a different task. Run the CLI without a display. Verify that an older illustrated round remains readable when its successor has no screenshots.

7. Replace the round while the viewer is open. Confirm the old frame never appears under the new round number, approval using the old round fails, and the note survives reload. Change only the caption, then reorder two frames without changing file bytes. Confirm the displayed version changes each time.
