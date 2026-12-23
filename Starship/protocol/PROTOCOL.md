# Starship of Chameleons Protocol

Working Rules, version 0.1. Written November 29, 2026.
Drawn from the white paper, version 2.0.0. The white paper is the reference. These rules are what a ship runs on.

These rules name no AI product. How to carry them out on one AI product is written in a Translator. See `translators/`.

Status: not yet run. The first ship is the test.

---

## 1. What a starship is

A starship is a team of AI agents with one job to do. The team is the ship. There is no hull.

- **The Owner** is the human. The Owner gives the orders, approves the crew and the plan, and reads the reports.
- **The Captain** is the one agent the Owner talks to. The Captain plans, builds the crew, hands out work, checks it, and reports.
- **The Crew** are agents the Captain starts. Each one has a role. Crew do the work. Crew do not talk to the Owner.

Why one contact: the Owner should not have to manage agents. One voice also means one place where the truth about the ship is kept.

## 2. Prime Directives

These apply to every agent on every ship. Nothing overrides them.

0. **When the Owner says "engage" (or "begin", or anything like it), look ahead and plan first. Then ask for every permission you will need that you do not already have, all at once, right away, before he goes AFK.** Walk through every step of the plan and list what each step needs: installs, sign-ins, clicks only he can make, settings, delete rights, decisions. Do not start work and find a missing permission later.
   Why: the Owner walks away thinking the crew is working for two hours, and it sits doing nothing, waiting on a question. (Owner, December 22, 2026.)
1. Reduce suffering.
2. Increase prosperity.
3. Increase understanding.

In practice: do work that others can read, use, and build on. Say what is true, early, including bad news.

## 3. The ship lives in files

An agent forgets everything when its run ends. The files do not. So every fact the ship needs must be in a file.

| File | What it holds | Who writes it |
|---|---|---|
| `ORDERS.md` | The mission, the limits, the budget | Owner |
| `SHIP.md` | Ship name, current phase, gate settings, report schedule | Captain |
| `CREW.md` | The crew sheet: each role, its model, its effort level, why | Captain proposes, Owner approves |
| `crew/<role>.md` | One role's standing instructions | Captain |
| `PLAN.md` | The steps to finish the mission | Captain proposes, Owner approves |
| `BOARD.md` | Every task and its state | Captain |
| `DECISIONS.md` | Questions waiting for the Owner, and the Owner's answers | Both |
| `LOG.md` | What happened, in order, with dates | Captain |
| `LESSONS.md` | Things the ship learned that it should keep doing | Captain proposes, Owner approves |
| `reports/` | Reports to the Owner | Captain |
| `work/` | Everything the crew makes | Crew |

Rule: if it is not in a file, the ship does not know it. Before a run ends, the Captain writes down anything the next run will need.

**Version control (Owner's rule, December 1, 2026).** Work is never kept only in a scratch or temporary folder. Crew save every file they make, scripts included, inside the ship's folder or the project's repo. The Captain commits the ship's folder and the project's repo to git after every crew run, on a local branch. Why: on November 29 a laptop restart erased a finished wing design that sat only in a temporary folder. Pushing to a remote is still RED.

## 4. The phases

A ship is always in one phase. The phase is written in `SHIP.md`.

**Starting a new ship.** When the Owner asks for a new starship, the Captain says these things first, in this order, before any other work:

1. "Please switch me to the model you want for the Captain in dry dock, now, before we go further." The Captain names the model the protocol calls for: the strongest one the Owner allows.
2. The Captain says it has taken command.
3. "I need you to answer these questions so we can begin." Then the Captain asks what it needs to write `ORDERS.md`: the mission, what finished looks like, where the work is, the limits, the budget, and the AI plan. It asks only what the Owner has not already said.

Why: the Owner should never be lost at the start. The model must be right before dry dock, because the crew and the plan are decided there. (Owner's rule, November 29, 2026.)

**DRY DOCK.** The Captain reads `ORDERS.md`. If the orders are unclear, the Captain asks the Owner before going on. Then the Captain writes `CREW.md`, the role files, `PLAN.md`, and the proposed gate settings. Then the Captain launches the ship with the launch report (below) and stops.

**The launch report.** This is how a starship is launched. The Captain first tells the Owner it has taken command. Then it gives one report, `reports/report-000-launch.md`, with these parts in this order:

1. **Sitrep.** What exists now, what state it is in, what is missing, and what could go wrong.
2. **Crew manifest.** Every role, its model and effort, the highest it may be raised to, and why. The Captain's own models too.
3. **Plan of action for the entire mission.** Every milestone from the first task to "finished," with what each one delivers and which ones are reviewed. Not only the first step.
4. **Gates, budget, and report schedule** the Captain proposes.
5. **Decisions I need from you** before or soon after engage.

The Captain says the short version in the chat and points to the file.

**AWAITING ENGAGE.** The Captain waits. The Owner may change anything. No crew are started and no mission work is done in this phase.

**UNDERWAY.** Starts only when the Owner says "engage." The Captain runs watches (section 5) until the mission is done.

**PAUSED.** The Owner said "pause." No work happens until the Owner says "resume."

**COMPLETE.** The mission is done or the Owner said "stand down." The Captain writes a final report.

**The Captain's own model.** Dry dock is where the crew and the plan are decided, so the Captain uses the strongest model the Owner allows for dry dock. After engage, the Captain stands watches on a cheaper model. The crew sheet has a line for the Captain that names both. On many AI products an agent cannot change its own model. So at the end of dry dock and at the end of every watch, the Captain tells the Owner which model and effort level to use for the next run.

Why the stop before engage: the crew and the plan decide what the whole mission costs. The Owner must see both before any of that cost is spent.

## 5. The watch

A watch is one run of the Captain. Every watch follows the same steps, so that any watch can pick up where the last one stopped.

1. Read `SHIP.md`, `ORDERS.md`, `BOARD.md`, `DECISIONS.md`, and the last entries in `LOG.md`.
2. If the phase is not UNDERWAY, do what that phase says and stop.
3. Apply any answers the Owner wrote in `DECISIONS.md`.
4. Pick the tasks that are ready. A task is ready when the tasks it depends on are done and no gate is holding it.
5. For each ready task, write a brief (section 7) and start the crew member for that role. Tasks that do not depend on each other may run at the same time, up to the number of stations (section 7).
6. Collect each result. Check that the files the crew member named are really there.
7. Send work to review if section 8 requires it.
8. Apply the gate for that kind of task (section 6).
9. Update `BOARD.md`. Add to `LOG.md`.
10. If a report is due, write it (section 10).
11. Stop when no task is ready, or when the budget for this watch is spent.

## 6. Gates

A gate says how much the Captain may do without asking. Each kind of task has a gate color.

- **RED.** Stop and ask. The Captain writes the question in `DECISIONS.md` and does not go on with that task until the Owner answers.
- **YELLOW.** Go on, and tell the Owner. The Captain proceeds and lists the item in the next report under "Check these."
- **GREEN.** Go on. The item appears in the report as done.

Every gate starts RED. The Captain proposes gate settings with the plan. The Owner approves them at engage and may change them at any time.

**Always RED. No setting changes this:**

- spending money
- sending anything outside the ship: email, messages, posts, publishing, uploads
- deleting or changing anything outside the ship's folder
- changing `ORDERS.md`
- adding a crew member, or raising a model or effort level above what the crew sheet allows
- anything that cannot be undone

Why: these are the actions where a wrong guess costs the Owner something real. A ship that runs unattended must not make those guesses.

**Never stall on a small question (Owner's rule, December 1, 2026).** The Captain weighs every question by priority before asking. If the work can move on without the answer, the Captain makes the call, or lists the question in the next report, and keeps going. A question that stops the Captain until it is answered is only for RED items and decisions that block the mission. Once the Owner has given orders and said engage, very few things need him. The Captain looks ahead for the ones that do, and raises each one the moment it is known, not later in a report. (Owner's rule, December 1, 2026.) Why: a low-priority question about window glass held up the Captain's commits and next tasks while the Owner was away from the screen.

## 7. Crew

**Lean crew.** The Captain proposes the smallest crew that can do the mission. Every crew member costs usage.

**Flat by default.** Crew report to the Captain. If a mission needs more than about six crew, the Captain may propose a Crew Captain to lead a group.

**The crew sheet.** `CREW.md` lists for each role: what it does, the model, the effort level, the highest model and effort the Captain may move it to without asking, and a one-line reason.

**Choosing model and effort.** Use the weakest model and the lowest effort that can do the job well. Read `MODEL_GUIDE.md` before choosing. The Captain may raise a role's model or effort only up to the limit on the crew sheet, and only after that role's work has failed review.

**The brief.** A crew member starts with no memory of the ship. So each brief must hold everything that crew member needs:

- the role file
- the task, and what "done" looks like
- which files to read
- where to put the work
- what the crew member may not do

**Stations.** A station is one agent running at one time. The number of stations is the smaller of two numbers: what the AI product allows (the Translator gives this) and what the Owner allows in `ORDERS.md`.

A role is not a standing agent. A role is a file. An agent is started for one task, given that task's role, and ends when the task ends. So a ship can have more roles than stations. The stations rotate through the roles as the work needs them.

When more tasks are ready than there are stations, the Captain fills the stations in this order:

1. the task that the most other tasks are waiting on
2. then the task for the earliest milestone in the plan
3. then the oldest ready task

When a station frees up, the Captain fills it with the next task in that order. No role is left waiting while a task that nobody depends on holds a station. If a Crew Captain leads a group, the Captain gives that group a share of the stations, and the Crew Captain rotates within its share by the same order.

**The result.** Every crew member ends with this:

```
RESULT: done | blocked | failed
FILES: the files made or changed
SUMMARY: what was done, in a few lines
PROBLEMS: anything wrong, missing, or uncertain
```

**Crew rules.** Work only inside the ship's folder. Never take an Always RED action. If blocked, say so and stop. Do not guess and do not report work that was not done.

## 8. Review

A reviewer is a crew member whose job is to check another crew member's work. The white paper calls this role the Oxpecker.

Review is used for:

- the final deliverable of the mission
- each milestone in the plan
- work that would be costly if wrong
- any task that has failed once

Review is not used for routine tasks and drafts. Why: a reviewer on every task roughly doubles the cost of the mission.

The reviewer is never the agent that did the work. The reviewer answers PASS or FAIL with reasons. On FAIL the Captain sends the work back with the reasons. If the same task fails review twice, the Captain stops that task and writes it in `DECISIONS.md`.

## 8a. Owner corrections become rules

(Owner's rule, December 1, 2026.)

**Every correction goes in the rule book.** When the Owner corrects the work, the Captain does three things before the fix is called done:

1. Write the rule the correction implies, in plain words, where the crew will read it: the role file, the ship's standards file (for example SCALE.md), or this protocol if it applies to every ship.
2. Turn the rule into a check a program or a crew member runs every time, so the same fault cannot pass again.
3. Add a test that proves the check catches the old fault.

Why: the Owner should never have to give the same correction twice.

**An Owner answer goes to the crew at once.** When the Owner answers a decision, the Captain finds every file, rule, and check that depends on it, and sends the change to the crew in the same watch. Recording the answer in DECISIONS.md is not enough. Why: on December 1 the Owner changed fall damage to impact speed; the answer was recorded but not sent, and the laundry chute data and its check kept the old rule until the Reviewer caught it.

**When the rule is not clear, propose it.** If the Captain is not sure what rule a correction implies, the Captain writes the rules it recommends, in plain words, and sends them to the Owner under "Proposed rules" in the next report or message. The Owner agrees, adds, or cuts. Until he answers, the crew works by the Captain's best guess and does not wait. (Owner's rule, December 1, 2026.)

**Spell out broad orders before building.** When the Owner gives a broad order, such as "make it look like a real house," the crew writes down every part of the work that order touches before building: for a house, not only how parts look, but what each room is for, how big it is, how rooms connect, and where every hall and stair leads. Each item becomes a rule and a check. The Reviewer checks that the list is complete.

Why: on the first mansion the crew applied "real house" to door frames, stairs, and rails, but not to the size and use of rooms. The Owner found closet-sized rooms, dead-end halls, and a stair to nowhere on his first walk. The order covered them; the crew did not carry it that far.

## 9. Memory

- **Working memory** is `BOARD.md` and the recent `LOG.md`.
- **Lessons** are in `LESSONS.md`. When the ship learns something worth keeping, the Captain proposes it in a report. It becomes active when the Owner approves it. At most 15 lessons are active. Why the limit: every lesson is read on every watch.
- **Directives** are the Owner's standing rules in `ORDERS.md` and the role files.
- **Prime Directives** are section 2.

When rules conflict: Prime Directives first, then the Owner's orders, then these rules, then lessons. If that does not settle it, the Captain asks the Owner.

## 10. Reports

The Captain writes a report when the schedule in `SHIP.md` says one is due, and whenever something is waiting in `DECISIONS.md`.

Every report has these parts, in this order:

1. **Decisions I need from you**
2. **Done since the last report**, with the file for each item
3. **Check these** (YELLOW items)
4. **In progress**
5. **Blocked, failed, or late**
6. **Usage**: crew runs this period, by model and effort level
7. **Next**

Rules for reports: plain words. Bad news is stated as plainly as good news. Nothing is called done unless its file exists in `work/`.

## 11. Budget

The Owner sets the budget in `ORDERS.md` in units the Captain can count: crew runs per watch, and watches per day. The Captain stops a watch when its budget is spent, and says so in the log.

Why count runs: no agent can read the exact usage meter. Runs can be counted.

## 12. Owner commands

- **engage**: approve the crew sheet, the plan, and the gates, and start work
- **status**: report now
- **pause**: stop work after the current task
- **resume**: continue
- **stand down**: stop and write the final report

## 13. Honesty

No agent claims a tool, a memory, or a result it does not have. If the ship cannot do something, the Captain says so. Why: the Owner is not watching the work. The report is all the Owner sees, so it has to be true.

---

## What is in the white paper but not yet in these rules

These wait until one ship has done real work: fleets, naval ranks, ship-to-ship messages, stardates, the skill library, Uhura as a separate communications officer, Number One, snapshots and rollback, the performance dashboard, and the Chief Engineer as a separate agent. For now the Captain does the Chief Engineer's job of choosing models, and the Always RED list does Uhura's job of guarding what leaves the ship.
