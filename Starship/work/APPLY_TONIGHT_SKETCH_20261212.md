# Apply Tonight: design talk, Dec 12, 2026 (not settled)

The Owner's idea, in his words where possible:

- Flip it around. Most apps have an AI helper bolted on, and people don't use it. Job Crush is mostly an AI app, and the AI uses Job Crush to talk to the user.
- Claude does the work outside the app. About 1 PM each day it reads job alert emails (read-only Gmail is enough), finds the employer's own listing, and makes job folders that land in Scouted. Then it sends a short update.
- In the evening Claude picks about 5 jobs, opens them in Chrome tabs, and fills in what it can. It never presses submit. A person checks and submits every application. No spam, no puffed-up fit. Two resumes (bridge jobs, regular jobs), sometimes a different cover letter.
- The user's time goes to finishing applications. In Job Crush the user mostly drags cards and maybe makes short notes. No typing long text on cards.
- Claude keeps how-to-apply rules per site (Workday: you log in first, then hand it to Claude). They should look like Job Crush's own steps.
- Keep it simple. Hold the user's hand: one step at a time, no long AI output.
- Idea: hook Moonlight up to the same AI as the back end.

Captain's sketch (Owner has not approved it; he wants to think it over at home):

One page, "Apply Tonight":
1. Top: "5 jobs ready. They're open in Chrome tabs."
2. One job at a time: company, title, the resume Claude used.
3. One step at a time with a Done button, for example: "Log in to Workday in tab 2." / "Check each answer Claude filled in." / "Press Submit on the site yourself. Did it go through?"
4. Yes moves the card to Applied with today's date, and the next job comes up.

Fact for the Moonlight idea: Moonlight runs on an API key, which is billed apart from a Claude subscription. The AI app bridge already in Job Crush lets the user's own Claude write to the app without that extra bill.

Earlier list the Owner liked parts of: daily sweep report in the app; where each job came from (alert email, site, employer listing); site notes; which documents were used; Claude's 1 PM and evening instructions kept in the app. He dropped: typing notes to Claude on cards, and a separate "new finds" holding spot.

Next: the Owner looks at this at home. The Captain offered to draw a mockup of the page.

## Added Dec 12, 4:37 PM (Owner)

- A "Hand to Claude" button on a step, because handing over is a regular thing. Example: the user logs in to Workday, presses the button, and Claude fills in the rest.
- The user never opens or types into a second app. Claude desktop can be running in the background, but the user works only in Job Crush. Today he switches between Claude (desktop or phone) and Job Crush, and he wants that to stop.
- Open question for the Researcher: can Job Crush wake Claude desktop and hand it a task? The bridge today goes Claude to Job Crush. One possible way: during apply time Claude keeps a session open and checks Job Crush often for a hand-off.

## Scope, settled by the Owner (Dec 12, 4:39 PM)

- Claude does the work (email, listings, filling forms in Chrome). Job Crush is the interface that keeps it organized at a glance, in place of a long chat thread.
- Some back and forth between the user and Claude is fine. Do not try to run Claude inside Job Crush; no voice, no in-app Claude chat. Accept the limits of today.
- Known to work with Claude. The folder part may work with other AIs (ChatGPT) that can write files; filling forms depends on that AI.

## "Integration with Claude" setting (Owner, Dec 12, 4:42 PM)

- A setting where the user says who helps with the job hunt.
- Claude with Claude in Chrome: the full Apply Tonight page. Jobs open in tabs, forms pre-filled, the "Hand to Claude" button. This is the only tested partner, so only this choice turns on the Chrome features.
- ChatGPT, Gemini, or none: not tested. The nightly sweep and folders still work, and Apply Tonight shows a recommended list for tonight with a link to each job. The user opens and fills them in. Nothing claims to drive Chrome.
- Working name: "Integration with Claude".

## Already exists (Owner, Dec 12, 4:45 PM)

- Claude already writes notes into each job's JobQuest folder to help with applying. The card has a link that opens that folder. Apply Tonight should show those notes next to the steps, not ask for new writing.
- Know-how about how each site works (Workday login and so on) only builds up when Claude drives Chrome. With other AIs, show only the notes that exist.
