# Playbook: Video Game Ships

What the first game ship (Sootfoot, November 29, 2026) taught. A Captain starting any video game mission reads this in dry dock, after the protocol and the Translator.

Status: living document. Add to it at the end of every game ship.

## The Owner's standing orders for game ships

1. **Need the Owner rarely.** The crew tests the game itself. The Owner plays when he chooses, and a few words of feedback is enough. Only accepting the finished game is a hard stop.
2. **Move fast.** A task a human programmer would take a day or a sprint on should take an agent minutes to an hour. Run independent work at the same time.
3. **A playable build the Owner can open on his phone,** at one private link that keeps getting updated.
4. **Reports name every crew run** by role, model, and effort.
5. **No progress messages.** Speak at the end of a watch, or when a decision is needed.

## Before engage: questions for any game project

1. **Can the game run without a person?** The crew needs to start the game, press buttons, read the game state, and save pictures, all from the command line. Find out how for this engine before engage:
   - Browser games: headless Chrome. Proven on Sootfoot.
   - Unity: batch mode, play mode tests, and builds from the command line. Not yet proven on a ship.
   - Roblox: a way to run Luau scripts and tests outside Roblox Studio. Not yet proven on a ship.
   If the answer is no, say so in the plan. That part of the testing falls back to the Owner.
2. **Can the Owner play it on his phone?** If not as a web page, how?
3. **What already exists?** For a project the Owner started earlier, read it before proposing a crew.

## How to build

1. **Write a technical rules page first** (`work/TECH.md`) before crew work at the same time: folders, file formats, and the exact joins between parts built by different crew members. On Sootfoot, three crew members built three parts at once and they fit on the first try because the joins were written down first.
2. **Keep game rules apart from drawing and input.** Rules that run without a screen can be tested and played by a bot in seconds.
3. **Put every tuning number in one settings file,** with a plain comment on each line.
4. **Expose the game state for tests:** state name, lives, score, player position. Add a way to skip the title screen.
5. **Build the play tools early,** next to the game, not after it:
   - a bot that plays the rules with no screen and reports jumps, deaths, close calls, and stuck spots;
   - a driver that plays the real build, presses real keys and touches, saves frames, and makes one contact sheet per run;
   - a goal list (see below).
6. **Mark the end of any test area.** The Owner hit the closed end of the test room and took it for a blocker.

## How to test

1. **Pass-or-fail playtest goals** (`work/PLAYTEST_GOALS.md`), specific enough to fail: jump to get an item, kill an enemy by landing on it, reach the end within a time limit, lose all lives and see game over, no stuck spots. Every result comes with proof. A failure says whether it is a code bug, a design problem, or a tool limit.
2. **Review milestones, not every task.** The first review on Sootfoot caught two real phone problems before the Owner saw them.
3. **Check phone layout in screen pixels,** not page pixels. A phone has 2 to 3 screen pixels per page pixel.
4. **The crew cannot feel a real thumb on a real screen.** That is the one test left to the Owner, and only when he chooses.

## Running the crew

1. When work fails review, resume the same crew member with the review in hand. It already knows the code, so this costs less than a fresh start.
2. On Claude, Chrome's profile folder must go in `/tmp`. Some ship folders cannot hold it.
3. Record frames with Chrome's screencast, not screenshots. Screenshots made key presses land late, and long replays failed. With screencast, a full-level replay won on PC, matching the bot's run to within 4 px.
4. Touch input in headless Chrome arrives 22 to 52 ms late, so long touch replays drift. Use short touch scripts to check the touch buttons. Use keys at phone size for long runs.
5. Usage on Sootfoot: watches 1 to 3, with up to 3 agents at once on Opus 5.5 and Sonnet 5.5, used about 15% of a Max plan's weekly limit. That figure includes the Owner's other use that weekend.

## Result of the first game ship

Sootfoot, November 29, 2026: a small browser platformer, from concept to a finished game the Owner played on his phone, in about 2 hours over 3 watches and 18 crew runs. The Owner's verdict: jumps felt good, nothing impossible, "pretty good." He stood the ship down because a small platformer is not a product. The protocol was the point.


## Lessons from Fear the Dark, the mansion (December 1, 2026)

1. **A level that is a real place needs rules for use, not only for looks.** Every room has a type and a minimum size for that type, from a real source, plus room for the game's avatar, which is wider than a person. Closets open only into rooms. Halls lead somewhere. Every stair arrives in a real room or a hall that serves rooms.
2. **The Owner's walk is a test to replace.** Build a walker bot that walks the built level from the spawn point and reports what a person would notice. Prove it by making it find the faults the Owner found.
3. **Check the built pieces, not only the plan.** A renamed wall made a window lose its upper half. Every check passed on the plan data. Compare built pieces before and after every change.
4. **Save everything in the repo and commit after every crew run.** A laptop restart erased a finished design that sat in a temporary folder.

## Owner's rule: room for a third-person camera (December 13, 2026)

Owner's words: "Don't make 1 block wide canyons. Even 2 blocks wide. That's not wide enough." And: "walls that are like 5 blocks, 10 blocks high, straight up on either side. You can maybe have that on one side, but you can't have it on both sides." Games avoid this unless they have very fancy cameras or go first person. Our games stay third person.

1. Flat worlds: every spot a player can stand on sits inside a 3 by 3 patch of standable ground. No path is narrower than 3 blocks anywhere.
2. A wall more than 2 blocks taller than the path stands on one side only. The opposite side stays 2 blocks or lower, or open. This applies where the ground between the two walls is 6 blocks wide or narrower; a valley wider than 6 may have tall walls on both sides (Owner confirmed 6, Dec 13 10:17 PM).
3. Space tunnels: at least 5 blocks across, with no narrow spots (Captain's number for "many blocks wide"; the Owner may change it).
4. A generator test checks every map against this. A failing map is thrown out and made again.

Why: on December 13 the Owner played walking worlds with 1 to 2 block paths between 3-block walls. No camera could see him or the path. Two camera fixes failed before the space itself was fixed. Fix the space first; a camera cannot cure a level that is too closed in.
