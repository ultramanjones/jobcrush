# Report 000: Launch

Captain of the Job Crush ship, Opus 5.5. December 3, 2026. The Owner said "engage" at 7:42 PM.

## Sitrep

- Job Crush is a Qt Quick and C++ desktop app on branch main, last commit a49289b. It has 13 test files and a GitHub build that runs them.
- The backlog is BACKLOG.md in the app folder: 3 items wait for the Owner, 15 are "Next up," and item 33 lists open bugs.
- 18 files on main are changed and not committed. The crew leaves them alone (D-1).
- M0 finding: the crew shell on the Owner's computer cannot download Qt. download.qt.io is not on the network allow list. The cloud workspace can reach conda-forge, which carries Qt 6.8, so the next watch builds there from a clone of the GitHub repo. If that fails, tests only run on GitHub, and pushing is RED.

## Crew manifest

See CREW.md. Captain, Programmer and Reviewer on Opus 5.5. Test Writer and Researcher on Sonnet 5.5. Scribe on Haiku 5.5. One station tonight because of the usage left.

## Plan of action

See PLAN.md. M0 build and test. M1 item 33 bugs. M2 small features (30, 36, 34, 35, 29). M3 bigger features (28, 16, 17). M4 research items (19, 11, 14). The web version, many users, the website and the installer test wait for the Owner.

## Gates

See SHIP.md. Ship-branch code with passing tests is GREEN. Push, tag, merge into main, keys, AI credits, legal and the Owner's data are RED.

## Decisions I need from you

1. D-1: the 18 uncommitted files on main. Commit them first, or leave them?
2. Backlog items 2, 13 and 4, as already written in BACKLOG.md.
