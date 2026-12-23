# Playbook: Desktop App Ships

This is the playbook for ships that build a desktop application. It is the app version of `video-games.md`. A Captain starting an app mission reads this in dry dock, after the protocol and the Translator.

First written December 3, 2026, for the Job Crush ship (Qt Quick and C++, Windows and Linux).

Status: living document. Add to it at the end of every app ship.

A note on names. In this protocol the Translator fits the rules to one AI product (`translators/claude.md`). A playbook fits the rules to one kind of work. This file is the playbook for apps.

## What changes from a game ship

| On a game ship | On an app ship |
|---|---|
| A level or a milestone is the unit of work | A backlog item is the unit of work. The item keeps its number in the app's own backlog file |
| Playtest bots walk the level | Unit tests check the logic. User goal tests drive the real screens |
| The Owner plays a build on his phone | The Owner runs a build on his own computer when he chooses |
| A bug is a stuck spot or a bad jump | A bug is a wrong number, lost data, a crash, or a screen that lies |
| The game starts empty each round | The app holds the user's real data. Losing it is the worst failure |
| Feel and fun need the Owner | Looks and ease of use need the Owner, but only now and then |

## The Owner's standing orders for app ships

1. **Need the Owner rarely.** The crew tests the app itself. The Owner runs it when he chooses.
2. **Move fast.** One backlog item should take an agent minutes to an hour, not days.
3. **Reports name every crew run** by role, model, and effort.
4. **No progress messages.** Speak at the end of a watch, or when a decision is needed.
5. **The app's own backlog stays the master list.** The ship's BOARD points at backlog numbers. It does not copy the items.

## Before engage: questions for any app project

1. **Can the crew build and test the app without a person?** It needs the compiler, the framework, and the test runner, all from the command line. For Qt: install Qt with `aqtinstall`, then `cmake`, then `ctest`. Screens run with `QT_QPA_PLATFORM=offscreen`, so the crew can open a page and save a picture of it with no monitor. If any part fails, say so in the plan. That part of the testing falls back to the Owner.
2. **Is there a build server?** Job Crush has GitHub Actions that build and test on every push. That is a second check, but pushing is RED. The crew must not depend on it.
3. **What already exists?** Read the README, the backlog, the research file, the architecture notes, the Owner's programming best practices, and the tests. Read them before proposing a crew.
4. **Is there unsaved work in the Owner's copy?** Run `git status`. Files the Owner changed and did not commit are his. The crew never edits, stashes, or commits them. The crew works on its own branch or its own copy.
5. **Which items need the Owner's answer?** The backlog may already list them. Those go in DECISIONS.md and stay RED.

## How to build

1. **Follow the app's own architecture.** Job Crush uses VVMLM: View, ViewModel, Logic, Model. A feature puts each piece in its own layer. The View holds no business logic.
2. **Follow `Cleere_Programming_Best_Practices`.** Every crew member who writes code gets a copy in the brief.
3. **One branch per backlog item.** Name it `ship/<number>-<short-name>`, for example `ship/33-salary-parse`. The Owner's main branch is never touched by the crew. Merging into main is RED.
4. **Every change comes with a test.** A bug fix comes with a test that failed before the fix and passes after it. The Reviewer checks that the test really failed first.
5. **Write the joins first.** When two crew members work at once, the Captain writes down the class names, signals, and file formats they share before either starts.
6. **Comments, commit messages, and backlog text are plain English** at a 5th grade level. No jargon, no flourishes.

## How to test

1. **Unit tests for every Logic and Model class.** They use Qt Test and run under `ctest`. They never touch the network and never touch the user's real files. Job Crush has `tests/IsolatedTestSettings.h` for this. Use it.
2. **Job sites are tested with saved answers.** Save one real reply from a job site as a test file. The test reads the file, not the site. Live sites change and block bots.
3. **User goal tests** (`work/USER_GOALS.md`) replace playtest goals. Each goal is pass or fail, and specific enough to fail. Examples: add a job and see its card in the Interested column; move it to Applied and see today's date stamped on it; close a job and see the reason saved in JobQuest.txt; restart the app and see everything still there.
4. **Screen pictures.** Open each changed page offscreen, save a picture, and put the pictures on one contact sheet per run. The Reviewer looks at them. This catches cut-off text, overlapping parts, and empty pages.
5. **Data safety test on every change to a saved file format.** Load a file in the old format, save it, load it again. Nothing may be lost. A change to the JobQuest.txt format is YELLOW.
6. **Review milestones, not every task.** A milestone is a group of backlog items. The Reviewer is a fresh agent that did not write the code.
7. **The crew cannot judge how a screen feels to use on a long day.** That is left to the Owner, and only when he chooses.

## Gates for app ships

On top of the protocol's Always RED list:

- **RED:** pushing to GitHub; making a version tag (a tag starts the Windows installer release); merging into main; using the Owner's API keys or accounts; anything that spends AI credits; anything that needs a lawyer; touching the Owner's real Job Crush data folder; changing the Owner's uncommitted files.
- **YELLOW:** adding a new library; changing a saved file format; changing what the app sends over the network.
- **GREEN:** code, tests, and docs on a ship branch, with all tests passing.

## Running the crew

1. When work fails review, resume the same crew member with the review in hand.
2. Commit on the ship branch after every crew run.
3. Delete permission is off in the crew shell, so git leaves `.lock` files. The Captain moves them into `_to_delete\`, keeping their folder path, after each git command.
4. Build in a folder the user does not use, for example `build-ship\`. Never write into the Owner's `build\` folder.

## Lessons from the Job Crush ship (December 3, 2026)

1. **Getting the code to the cloud workspace.** Make a git bundle of the branch in the ship's work folder, stage that one file, and clone from it. This works even when the latest commits are not pushed to GitHub.
2. **Getting Qt.** The crew shell on the Owner's computer cannot reach download.qt.io. The cloud workspace cannot either, and downloading tool programs from GitHub was refused. Ubuntu's own packages work, but they are Qt 6.4. The tests build and run on 6.4. The app needs 6.5 to start, so screen pictures need another way to get Qt 6.5 or newer.
3. **Bring work back as a branch.** Fetch the crew's branch from a bundle into the Owner's repo. This adds the branch without touching his working folder or his uncommitted files.
4. **Ask the Owner in the app's own words.** Owner's correction, Dec 3, 2026: questions that used code names ("campaign", "packet rows", "document kind", "uncommitted files") could not be answered. Name things the way the screen does: "a job card on the board," "the documents you got ready for that job," "the Pro Docs page." Say what each file or change does for the user, not its class name.
5. **Never delete user data on the crew's own judgment.** Owner's correction, Dec 4, 2026: the crew read "a removed card leaves its documents in the database" in a bug list and made removal delete them. The Owner wanted them kept as a record. A bug list is not an order to delete. Any fix that deletes or stops keeping user data is RED: ask first, in plain words.
