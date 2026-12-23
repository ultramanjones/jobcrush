# Report 001: Watch 1

Captain Job Crush, Opus 5.5. December 3, 2026, 8:06 PM to 9:55 PM.

## Done

Item 33 (bugs found while reading every file) is fixed, except the parts in the Owner's uncommitted files. Everything is on one branch in the Owner's jobcrush repo: **ship/33-all (14f93dc)**. 35 of 35 test programs pass on Qt 6.4. Main and the Owner's uncommitted files were not touched.

- Wrong numbers: 5 fixed. Wrong matches: 6 fixed. Data lost or left behind: 7 fixed. Dead code: 2. Screen bugs: 3. Messages with no next step: 33 rewritten. Logic in the wrong layer: all 6 moved.
- A Reviewer found real problems (place rule hid local jobs, hourly pay, title score, untrue messages, weak tests). All were fixed on ship/33-all.
- The six single-group branches are also in the repo. ship/33-all replaces them.

## Crew runs

| Role | Model | Runs |
|---|---|---|
| Programmer 1 | Opus 5.5 | 7 (4 groups, combine, review fixes) |
| Programmer 2 | Sonnet 5.5 | 4 (2 groups, 2 test fixes) |
| Reviewer | Opus 5.5 | 1 |

## Check these

- Two screen fixes have no test (InlineEditField rebinding, TokenEntryField Tab). Qt 6.4 here cannot run screens.
- Two new tests compile the whole app a second time, so a clean test build takes about 5 more minutes.
- tst_BrainChatSession uses port 11434 for a fake Ollama. It skips itself if the port is busy.
- JobPipelines::removeFromBoard in the Owner's file is now unused.
- New header-only files are not in the top-level source list.
- Message wording: work\MESSAGES_REVIEW.md (some wording changed again after review).

## Not done (Owner's uncommitted files)

JobQuestFile old note text; ActiveJobsFolder "Active Jobs Old"; JobPipelines and PostingStillListedChecker messages.

## Decisions for the Owner

D-1 the 18 uncommitted files; D-5 suburbs; D-6 failed edit display; D-7 ties filed as Other; D-8 old packet rows. See DECISIONS.md. Merging ship/33-all into main is the Owner's call.
