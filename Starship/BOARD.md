# Task Board

States: TODO, READY, IN PROGRESS, IN REVIEW, WAITING FOR OWNER, DONE, FAILED

| # | Task | Backlog item | Role | Depends on | Gate | State | Notes |
|---|---|---|---|---|---|---|---|
| 1 | Install Qt, build main, run ctest, one offscreen picture | M0 | Captain | | GREEN | DONE | 12 of 12 tests pass on Qt 6.4. No screen pictures until Qt 6.5. |
| 2 | Wrong numbers group (salary parse, file size, hourly pay, title score, double count) | 33 | Programmer | 1 | GREEN | DONE | branch ship/33-wrong-numbers, 5b095d3. Review comes at the end of M1. |
| 3 | Rest of item 33, group by group | 33 | Programmer | 2 | GREEN | IN PROGRESS | Wrong matches DONE (ship/33-wrong-matches, 282f36d). Next: data lost or left behind. |
| 4 | Review M1 | 33 | Reviewer | 3 | GREEN | TODO | |
| 5 | Small features | 30, 36, 34, 35, 29 | Programmer | 4 | GREEN | TODO | |
| 6 | Owner's 18 uncommitted files on main | | Owner | | RED | WAITING FOR OWNER | DECISIONS D-1 |
| 7 | Which job sites | 2 | Owner | | RED | WAITING FOR OWNER | backlog question |
| 8 | AI credits for hiring-system name | 13 | Owner | | RED | WAITING FOR OWNER | backlog question |
| 9 | ChatGPT sign-in now or wait | 4 | Owner | | RED | WAITING FOR OWNER | backlog question |
