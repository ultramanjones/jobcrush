# Decisions

**D-1 (Dec 3).** The jobcrush folder has 18 changed files on main that are not committed (board columns, JobQuest file, posting checker, pipelines page, BACKLOG.md and more; about 1,440 lines added). The crew will not touch them. It works on its own branches from the last commit (a49289b). Are these yours, and do you want them committed first? Until you say, new ship work will not include them.

**D-2 to D-4.** The three questions already written in BACKLOG.md under "Needs a decision from Ultra": items 2, 13 and 4.

## From the Reviewer, item 33 (Dec 3, 9:20 PM)

Captain's calls (crew fixes these on ship/33-all; the Owner may overrule):
- Title score: skip the quarter cut only when every target word matched. "Sales Engineer" must not score like "Software Engineer".
- Hourly pay: multiply by 2080 only when the figure is under 1,000. "$90,000 per year, 40 hours per week" became $187 million.
- Place rule: match on the city part, after dropping zip codes, USA, and filler words (Greater, Area, Metro, City, Bay Area). Treat Saint/St and Fort/Ft as the same. Check the state only when both sides name one, so Portland OR no longer matches Portland ME. Every case the Reviewer listed must match again.
- Messages: use the real names on screen ("Scout now", "Experience & Education"). Remove "The other sites still work"; the app cannot know that. Fix the folder message and the photo case. Drop "Add the note again".
- Tests: fix the Discoveries row test so it fails on the old code. Add a test that the chat shows the reply's suggested step.
- Campaign delete: move the packet-and-campaign delete into the Logic layer.

**D-5. Should "Pittsburgh, PA" match suburbs like Cranberry and Verona?** The new rule says no; those jobs go to "Outside your area". Matching suburbs needs a list of nearby towns or a distance check.
**D-6. A school or work edit that fails to save.** Keep the typed text and show "not saved", or go back to the saved value? Today the user is told nothing.
**D-7. A tie between two document kinds now files the document as "Other".** Keep it?
**D-8. Old leftover packet rows from deleted campaigns.** They may hold cover letters you wrote. Clean them up, or leave them?

## Owner's answers (Dec 3, 10:21 PM)

- D-5: YES. "Pittsburgh, PA" should match suburbs like Cranberry and Verona.
- D-6: a field that fails to save gets a red outline and a message, like normal form checks.
- D-1, D-7, D-8: the Owner could not answer, because the questions used code names. Asked again in plain words.

D-1 in plain words: the 18 files are the Nov 30 fix "Loading a big Active Jobs folder no longer freezes the window" (270 folders went from a 23-second freeze to about 6 seconds, with a progress bar in Settings). BACKLOG.md already calls it shipped, but it was never committed.

## Owner's answers (Dec 4, 4:48 AM)

- D-1: commit the 18 files. Done: eab153b on main.
- D-7: keep it. A file whose name fits two kinds is filed as "Other" and the user picks.
- D-8: asked again. The question is only about documents left behind by cards removed BEFORE the fix. From now on they are deleted with the card.
- Plan approved: (1) commit the 18 files, (2) put item 33 on top in a test branch and run the tests, (3) set up a separate folder with that branch. The Owner clicks through in Qt Creator (4). Then the Captain merges into main (5).

## Owner's correction (Dec 4, 4:50 AM)

- The Owner never asked for a job's documents to be deleted when its card is removed. Keep them; the user may want to see what they sent. The deletion added in item 33 is being undone on ship/33-test. D-8 is closed: nothing is deleted.
- New order: when an old job comes off the board, move its files out of the active folders into an archive folder (or at least offer that), so old files do not crowd the active ones or confuse what is active. This joins backlog item 35 (archive of applied jobs), whose design is already settled in BACKLOG.md.
