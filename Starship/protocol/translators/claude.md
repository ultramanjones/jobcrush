# Claude Translator

How to carry out the Starship of Chameleons Protocol with Claude.

Written November 29, 2026. Checked against the Claude Code documentation on that date.
Status: not yet run. Each item marked UNTESTED below has to be proven on the first ship.

Read `PROTOCOL.md` first. This page changes none of its rules. It only says which Claude tool does each job.

---

## 1. Where to run the ship

**The Owner's rule (November 29, 2026): the Owner runs every ship from a Claude chat.** The chat is linked to the Owner's computer, and the Captain reaches the ship's folder through that link. The Owner does not open terminals, paste commands, or switch tools. Anything that has to happen on the computer, the Captain does.

Why: the point of the protocol is that the Owner gives orders and reads reports. Making him run commands defeats it.

UNTESTED: crew agents started from such a chat must reach the ship's files too. The first watch proves this. If they cannot, the Captain finds another way to do the work from the chat and tells the Owner what it found. Moving the ship to Claude Code is a fallback the Owner must approve.

Claude Code, opened in the ship's folder, also works and was used for the first ship.

**Switching the Captain's model in the chat.** The Owner uses the model picker in the chat. The Captain cannot switch itself. So the Captain asks for the switch at the start of a new ship, at the end of dry dock, and at the end of any watch where the next run needs a different model.

**Questions in the chat.** The multiple-choice question tool stops the Captain until the Owner answers. Use it only for RED items and blocking decisions. For anything else, ask in plain text at the end of a message, or put it in the report, and keep working.

## 2. Protocol terms in Claude

| Protocol | Claude |
|---|---|
| Captain | The main session. It reads `CAPTAIN.md` and acts as Captain. |
| Crew member | A subagent, started with the Agent tool. |
| Starting a crew member | One Agent tool call. The prompt is the brief. |
| Model on the crew sheet | The `model` setting of that Agent call: `haiku`, `sonnet`, `opus`, or `fable`. |
| Effort on the crew sheet | The `effort` setting of that Agent call: `low`, `medium`, `high`, `xhigh`, or `max`. |
| Tasks at the same time | Several Agent calls in one turn. |
| Crew Captain | A subagent that starts its own subagents. Claude Code allows three layers below the main session by default. |
| The ship's files | Plain files, read and written with the Read, Write, and Edit tools. |
| A watch | One session run that follows the watch steps and then stops. |
| A report | A file in `reports/`. The Captain also says the short version in the chat. |

## 3. The Captain's own model and effort

The Captain is the main session, so it runs on whatever model and effort the session is set to. The Owner sets these before the watch starts: `/model` and `/effort` in Claude Code, or the model picker.

The Captain cannot change its own model. The crew sheet names the Captain's model for dry dock and for watches. The Owner opens each session on the model the crew sheet names. The Captain ends every run by saying which model and effort the next run needs.

The Captain reads every ship file on every watch and makes the judgment calls, so it needs a capable model. It does not need the highest effort for routine watches.

## 4. Starting a crew member

1. Read the role's line in `CREW.md`. Take the model and the effort level from it.
2. Build the brief: the full text of `crew/<role>.md`, then the task, what done looks like, the files to read, where to put the work, and what not to do.
3. Start the subagent with that model, that effort, and that brief.
4. When it returns, read its RESULT block. Open the files it named to confirm they exist.

A subagent does not see the Captain's conversation. It knows only what is in the brief and what it reads from files. A thin brief gets poor work.

Do not set the `CLAUDE_CODE_EFFORT_LEVEL` environment variable on a ship. It overrides the effort level of every crew member, which defeats the crew sheet.

Claude Code can also keep a role as a file in `.claude/agents/` with `model` and `effort` in its header. The ship does not use that for now. Why: one copy of each role, in `crew/`, is easier to keep correct than two.

## 5. Which models a Claude ship can use

Only Claude models: Haiku, Sonnet, Opus, and Fable. `MODEL_GUIDE.md` lists models from other companies. A Claude ship cannot start those as crew.

Fable depends on the Owner's plan:

- On Max, Ultra, and premium team seats, Fable is included, up to half of the weekly limit.
- On Pro and standard team seats, Fable is paid for separately with usage credits.

So the Captain puts Fable on the crew sheet only if `ORDERS.md` says the Owner's plan includes it or the Owner accepts the extra cost. Paying for credits is spending money, which is Always RED.

## 5a. How many agents can run at once (stations)

Claude Code allows 20 subagents running at the same time by default. Past that, it refuses to start another. There is no limit on the total number started in a session. Subagents can be nested three layers deep.

That number is what Claude allows. It is not what the Owner's plan can afford. Every running agent draws from the same usage limit as the Captain. Ten agents at once use the limit about ten times as fast as one. So the real number of stations is the one the Owner writes in `ORDERS.md`. If `ORDERS.md` gives no number, use 3 and ask the Owner.

If Claude refuses a start because the limit was reached, wait for a running crew member to finish, then start the next task in the order the protocol gives.

Two crew members working at the same time must not write to the same file. The Captain gives each one its own files in the brief.

## 6. Running watches

**From the chat.** The Owner says "stand a watch" (or "engage," "status," and the other Owner commands) in the Claude chat for this project. The Captain does the rest. Start this way. Run several watches and read the results before trusting the ship alone.

**On a schedule.** UNTESTED. Claude has scheduled tasks that start a fresh session at a set time with a set prompt. The prompt would be the line above, with the full path to the ship. Two things must be true for this to work: the Owner's computer is on with Claude open, and the session is allowed to run tools without someone approving each one. Set this up only after watches by hand work.

Each scheduled watch uses usage whether or not there is work to do. The report schedule in `SHIP.md` sets how often that happens.

## 7. Permissions

Claude Code asks the Owner before running commands and editing files unless it has been told it may. During watches by hand, the Owner approves as they come up. For unattended watches, the allowed actions have to be set ahead of time, limited to the ship's folder. UNTESTED. Work this out with the Owner before the first scheduled watch.

## 8. Usage

- The Captain cannot read the Owner's usage meter. The Owner can, with `/usage` in Claude Code or the usage page in settings.
- The Captain counts crew runs by model and effort level and puts the counts in every report.
- If a crew run fails because a usage limit was reached, the Captain stops the watch, writes what happened in `LOG.md` and `DECISIONS.md`, and does not retry.

## 9. Things that differ from what a new Captain might assume

- A subagent's work is not saved anywhere unless the subagent writes it to a file. The brief must say where.
- A subagent can report "done" when it is not. Always check the files.
- A fresh session knows nothing about the last watch. Everything comes from the ship's files.
- The model names `opus`, `sonnet`, `haiku`, and `fable` point to the newest version of each. The exact version can change over time. If the exact version matters, record it in `LOG.md`.
