# Captain JobCrush Best Practices

Version 0.2, December 15, 2026. Being curated with Matt.

Built on Cleere Programming Best Practices v1 (October 23, 2026), which is
copied here word for word. Rules added by Captain JobCrush are marked
**NEW** and end with a line that says where the lesson came from.

How the crew works with the Owner (talking to him, branches, pushing,
testing discipline, reviews) is in a separate file for every ship:
`protocol/AI_Crew_Best_Practices_20261215.md`.

Review status. Matt has reviewed and approved: sections 1 to 7 and their
NEW rules, the C++ rules, how and when a view updates, background threads,
and the 256-row index rule. Sections marked "Not yet reviewed" are written
out in full but still wait for Matt.

Sections 1 to 7 are the original document, with new rules added at the end
of each section. Sections 8 to 11 are new, for any program. Section 12 is
for Job Crush and apps like it.

----

## The original preamble (Cleere v1)

House law for any project, in any language, on any framework. It comes
from the Author's real professional best-practices work, not from
improvisation. Every piece of code and every review answers to this
document.

----

## 1. The architecture: VVMLM

**View → ViewModel → Logic → Model.**

The program is built in four layers, stacked top to bottom. The View is
the top layer, closest to human eyeballs. The Model is the bottom layer,
close to the metal. Every dependency points downward: each layer uses
the layer below it, and no layer knows anything about the layers above
it.

VVMLM is the rightful successor to MVVM. It is MVVM with the missing
layer named and given a home. MVVM tells you where the view goes, where
the viewmodel goes, and where the data goes — but it says nothing about
where the rest of the program lives. That gap has a name here: the Logic layer.

The stack reads top-down, but it is easiest to learn bottom-up, because
each layer exists to serve the one above it. So this tour starts at the
bottom.

### Model (data core)

The model layer owns the stored data, and it owns everything about HOW
that data is stored. The database connection, the table schema, and
every single query live in this layer, and nowhere else. The layers
above ask this layer for data. They never learn how the data is kept.

Three kinds of thing live here: the database class, data records, and
repositories.

**The database class** opens the connection and creates the tables. It
is the one place that knows the database as a whole.

**A data record** is a plain data type that describes one thing the
program cares about. A job posting record has one field for each fact
about a posting: the company name, the position title, the link. A data
record is only the shape of the data. It has no functions, no queries,
and no knowledge of anything above it.

Data records are the cargo of the whole program. They are created down
here, and they travel upward through every layer — a viewmodel holding a
list of posting records is normal and correct. What must never travel
upward is the machinery: the queries, the connection, the table names.
Those stay locked in this layer.

**A repository** is a class that saves and loads one kind of data
record. The posting repository is the only place in the whole program
that runs queries against the postings table. A layer above calls a
method like `loadAllDiscoveredJobPostings()` and gets back a plain list
of posting records, ready to use. The repository's interface is declared
here in the model. The layers above hold a reference to a repository and
call its methods.

This is what "the database is never the model itself" means. The model
is the data records plus the repositories. The database is a storage
detail hidden inside the repositories. Swap the local database for a
cloud service, and only the repository internals change — every caller
keeps working, unchanged. The full price of this design is small: one
plain data type and one row-to-record converter function per table.

### Logic layer — the whole back end

The Logic layer sits directly on top of the model, and it is the whole
back end of the program. It calls repository methods and receives data
records. It never sees a query, and it never learns which database
answered.

Here is the dividing line between these two layers, and it is worth
memorizing: **the model knows HOW the data is stored. The Logic layer
knows WHAT the data MEANS.** Storing is model work: the connection, the
tables, the queries. Meaning is Logic layer work: scoring a posting,
spotting a duplicate, deciding what has gone stale.

**The Logic layer is NOT just a service layer.** The word "service" describes
maybe a fifth of it, and it implies things that go OUT. Most of this
layer never leaves the machine. The Logic layer holds all of the following:

1. It wraps the model below it, as described above. Nothing above this
   layer ever learns which database is in use.
2. It holds the calculation logic: ranking, scoring, duplicate
   detection, totals — anything that computes an answer rather than
   displays one.
3. It orchestrates. When one operation needs several repositories or
   several outside calls, this layer composes them into one operation.
4. It holds policy and rules: which route is tried first, which
   credential wins, what counts as a duplicate.
5. It holds the outward integrations: HTTP clients and third-party
   APIs. This is the one part that really is a service layer.
6. It translates formats. Vendor JSON comes in, and the program's own
   types go out. No wire format ever leaks upward.
7. It handles caching and freshness. It decides what is still true and
   when to ask again.
8. It keeps long-lived domain state: a running session, a credential
   roster, a user profile — state that outlives any one screen.

Why the name matters: calling this a "service layer" causes a
specific, predictable failure. If the layer is "for services," then a calculation is not a
service call, so it has nowhere to go — and it drifts up into the
viewmodel, because that is the nearest place with a pulse. Three months
of that and the viewmodels are god objects — bloated classes that do
everything — and the layering is decorative. Naming the layer for 
everything it holds leaves the drift nowhere to start.

**Which layer talks to the cloud?** Ask whose data it is. If the app's
OWN data lives in the cloud — the same records that sit in the local
database today — then connecting to that cloud is model work. The
repository keeps the same face, and only its insides change from local
queries to network calls. If the cloud belongs to someone else — an
outside service answering questions — that is not storage of our data.
That is the outside world, and talking to it is Logic layer work. The
pocket test: code whose job is "save and load our data records" belongs
in the model, no matter what wire it uses. Code whose job is "go ask
the world something" belongs in the Logic layer.

### ViewModel

The ViewModel sits above the Logic layer and directly below the view. Its
job is to take prepared data from the Logic layer and organize it into
exactly the form the view wants to display. That is the whole job:
translation and organization only. If a piece of code computes
something, it does not belong here — it belongs down in the Logic layer.

A viewmodel knows nothing about the UI framework. It is headless, which
means it can run and be unit-tested with no UI attached at all. A
viewmodel is named for the data it serves, never for a diagram word or
a screen name. `SessionJobListViewModel` is a good name.
`AboutPageViewModel` is not.

**Names are not entanglement. Bindings are.** If a viewmodel's wording
drifts toward the screen it serves, that is not the crime. The crime is
a reference pointing the wrong way. The view binds down to the
viewmodel — that is required, and it is the whole mechanism. The
viewmodel never binds, connects, or refers up to the view. Not a
reference, not a callback, not an event subscription. Keep that arrow
one-way and the view stays removable, and removable is the test that
matters.

**One page, several viewmodels.** A page usually has sections, and each
section gets its own viewmodel. That is the healthy arrangement. Keep
those viewmodels as separate classes, side by side, and let the page
bind each section to its own viewmodel. Never nest viewmodels inside
other viewmodels to bundle a page together. When one page's viewmodels
multiply, you may group them in a subfolder under the viewmodel folder
so they are easy to find — but do not name the viewmodel files to match
the view.

**The shortcut this architecture forbids.** Most frameworks will
happily let a viewmodel query the database directly, and it works. Do
not do it. The moment a viewmodel runs a query, it knows the database
exists, so swapping storage now means rewriting viewmodels. It also
needs a real database just to be tested. And the next calculation finds
a cozy home right next to that query, which is how the drift into god
objects begins. The layered version costs about twenty extra lines per
table. Pay it.

### View

The view is the top layer. It is everything the person sees and
touches, and it holds zero business logic — no rules, no calculations,
no decisions. The view only shows what it is given and passes along
what the person did. The view must be fully replaceable: you can rip the face off the
app and everything underneath still works. View objects never talk to
each other. When a view wants to navigate somewhere, it signals that
wish up to the top-level view, and the top-level view switches the page.
Views never reach sideways.

### Straight-line logic

Logic flows straight up and down. Calculations belong down in the
Logic layer and the data core. There are no sideways shortcuts at any
layer.

### Composition root

The application entry point builds everything by hand, in order: first
the database, then the repositories, then the Logic layer classes, then the
viewmodels, then the UI. This happens in exactly one place. There is no
dependency-injection framework and no container. A human wires the
constructors together, and that is the whole system.

### Project structure

The folder tree states the architecture. Each layer gets its own folder:

    view/
    viewmodel/
    logic/
    model/

A newcomer learns the architecture by looking at the directory, before
opening a single file. The invariants below are folder rules, so the
folders must exist for the invariants to be checkable.

View gets a folder too. It is the top layer and it can feel like the
project itself, but the face is supposed to be replaceable — and a face
that lives in one folder is a face you can actually rip off. The
composition root sits beside the four folders, inside none of them.

### The checkable invariants

Claims cost nothing. Verifiable claims are what convince engineers. Each
of these can be checked mechanically, and every review checks them:

- No database query exists above the model layer.
- No UI-framework import appears inside the viewmodel layer.
- Nothing in the model layer includes anything from the layers above it.
- The project has exactly one composition root.

### NEW: Work that spans two kinds of data lives in the Logic layer

A repository saves and loads one kind of data record. When one action must
change two kinds, such as a job card and the documents staged for it, a
Logic class does it, and it calls both repositories inside one transaction. A
repository never reaches into another repository's table.

Learned from: the item 33 review. A repository that deleted rows from a
second table was moved into a new Logic class, CampaignRemover.

### NEW: When a program uses background threads

These rules apply when a program uses background threads, in any language.
They say what to think about, not one recipe. Each thread is designed for
its own task. The Qt way is named where it matters.

1. **The main thread keeps the window alive.** The main thread draws the
   window and answers the user. Any job that could keep it busy for more
   than a tenth of a second runs on a background thread. Examples: reading
   many files, saving many records, calling a website.
2. **Few background jobs, each one named. Only the composition root
   creates threads.** Each background job is its own class, named for its
   job. The composition root (in Job Crush, `main.cpp`) creates each one and
   its thread. No other file creates a `QThread`, a `std::thread`, or calls
   `QtConcurrent::run`. A reviewer checks by searching the code for those
   three names. Do not add a background job when the work is fast enough
   for the main thread.
3. **Design each thread for its task.** A thread that reads files and a
   thread that draws graphics need different designs. Before adding a
   background thread, write a comment at the top of its class that answers
   four questions: What does it do? What does it own? What messages does it
   send? What messages does it receive?
4. **A thread owns what it uses, and it does not wait on other threads.**
   It has its own database connection and its own objects. It never
   touches an object that belongs to another thread. It talks to other
   threads only by messages (in Qt, signals). It sends a message and keeps
   working. If it needs an answer, the answer comes back later as another
   message. A thread that stops to wait for another thread defeats the
   reason it exists. The one exception is shutdown, when the program waits
   for each thread to finish cleanly.
5. **Results come back as messages, in batches.** The background job sends
   its results to the main thread as messages (in Qt, queued signals). It
   sends them in batches, so the window redraws once per batch, not once per
   item. Only the main thread changes what the user sees.
6. **Reading while writing.** When a background job writes to the database
   while the window reads from it, turn on the database setting that allows
   that. For SQLite, that is WAL mode.
7. **A table that can hold more than 256 rows gets an index.** Add an
   index on each column the program uses to look things up, such as a
   job's link. A table that stays at 256 rows or fewer needs no index. This
   indexes everything that needs it, and maybe a few that do not, which is
   fine. A database index works like the index at the back of a book: a
   lookup jumps straight to the row instead of reading every row, so a loop
   over many items stays fast. Example: checking 7,000 new jobs against
   3,000 saved jobs without an index meant reading all 3,000 rows for each
   new job, and the window froze. With the index, each check is one quick
   jump.

Learned from: two freezes in Job Crush. A sweep froze the window until
saving moved to a background thread and a lookup used its index. Importing
270 job folders froze it for 23 seconds until the reading moved to a
background job and the cards came back in batches.

### NEW: More checkable invariants

Add these to the list that every review checks:

- No file in the viewmodel folder names a repository. Viewmodels reach data
  only through the Logic layer.
- No QML file decides anything for the program. QML holds layout, theme
  colors, animation, and the words on its own labels. It does not hold:
  - a list of choices the program depends on, such as the list of AI
    providers or the order of document kinds;
  - a calculation or a comparison that picks an answer, such as which
    document kind comes next;
  - a wording rule, such as choosing "a" or "an".
  Each of those lives in C++ in the Logic layer and reaches the page
  through a viewmodel. A reviewer checks by reading each QML file for
  arrays of program data, `if` or `switch` that pick an answer, and
  string building.
- Every source file, header-only files included, is listed in the build's
  source list, so it shows up in Qt Creator.

Learned from: item 33, "Logic sitting in the wrong layer". Five viewmodels
called repositories, and two QML pages held rules. After the fixes, several new
header-only files were missing from the source list.


---

## 2. Naming

Naming is one of the most important aspects of coding. All the rest is
plumbing.

Names are long, explicit, and descriptive — compound German words built
from plain English. Write `stagedApplicationPacket`, never `sap`. Names
are always camelCase, never snake_case. The one exception is Python: 
in Python, use snake_case for functions and variables, to match the 
language’s own style. (Python does not enforce snake_case, but some 
common code checkers, like Pylint, will flag camelCase. Having AI use 
snake_case in Python saves those headaches. I guess they figured that a
Python is a snake thus snake_case.)

**The compound word is the method, not the goal. OBVIOUS is the goal.**
A long name can still say nothing:
`documentTextExtractionResultHandlerConfiguration` refuses to abbreviate
and is still unclear. The test is simple: a reader can say what the thing
IS after reading the name once. Length is what you get from refusing to
abbreviate. It is not a target to hit.

In-house creations get distinctive identity names that separate them from
framework and library APIs. A `WindowCommander` is unmistakably yours. A
`WindowManager` could be anyone's.


---

## 3. Readability

**Code is written for programmers, not for the machine. If we were
writing for the machine, we would write in binary. Always remember that
you are writing code for human eyes and human understanding.**

Readability is the top priority. Clarity outranks efficiency, always,
because without clarity there is no efficiency of communication. A
micro-optimization that hurts readability is rejected. Optimize only
proven hot spots.

If you absolutely must make a portion of code intricate and difficult to
understand at a glance, such as a complex mathematical calculation, a shader, or
something like them, then you MUST attach a comment section that clearly
describes every jot and tittle of the underlying algorithm. No exceptions.
If you edit a line of code you must check the above comment and make sure that
your changes are reflected in the comment.

Do not take clever shortcuts. Terse-clever code is pooping on your
project.

SOLID principles apply. Dependency injection is used sparingly: it means
constructor injection, wired by hand, in the one composition root, and
nothing more.

Do not write spaghettios code. Separation of concerns does not mean
confetti. Size each class to its responsibility instead of shattering
everything into tiny fragments.

### NEW: The C++ rules

These are standard C++ practice. The ones marked with a bug name were
learned the hard way on Job Crush.

- **No raw `new` without an owner.** A QObject gets a Qt parent. Anything
  else lives in a `std::unique_ptr` or by value. Nobody calls `delete` by
  hand.
- **Mark constructors that take one argument `explicit`**, so the compiler
  never converts a value behind the reader's back.
- **Use `enum class`**, never a plain `enum` or a bare number, for a fixed
  set of states such as a pipeline stage.
- **Mark every override `override`**, and every method that changes nothing
  `const`.
- **A function that can fail says so in its return type**: a `bool`, a
  `std::optional`, or a result type. Mark it `[[nodiscard]]` so a caller
  cannot ignore the answer. Learned from: a batch of found jobs was counted
  as saved when the database refused to save it.
- **Pick number types for the biggest real value.** Money and file sizes use
  `qint64`. Parsing a number checks for overflow, and a number too big to
  store is never turned into 0. Learned from: "$120,000.50" was read as
  12000050, and a number too big for an int became 0.
- **Unit math uses named constants** such as `bytesPerMegabyte`, and rounds
  on purpose, in one written-down way. Learned from: file sizes showed 0.1 MB
  too low.
- **Every magic number is a named constant with a comment** that says what it
  is and where it came from, for example `fullTimeHoursPerYear = 2000` (40
  hours a week for 50 weeks; two weeks left unpaid because hourly work
  often pays nothing for vacation, and life happens).
- **No `using namespace` in a header.**
- **Zero warnings.** Build with warnings on. A clean build shows no
  warnings at all, so a new one stands out the moment it appears. Each
  warning is fixed. If one truly cannot be fixed, it is turned off in that
  one spot, with a comment that says why. Rows of warnings scrolling past on
  every build hide the one that matters.


---

## 4. Plain language in writing

Commit messages, code comments, specs, and reports get short, plain
English. Say what you mean. Write like Hemingway.

The writer thinks about a sentence once. Every reader after that pays the
cost again, in full — including the writer's future self, who is a
stranger to the code by then. A reader who fails twice does not give up.
They build a guess about what the sentence means and write new code on
top of the guess, and the confusion multiplies into everything
downstream.

Use short sentences, with one idea in each. Use the normal word: say
"fixed," not "healed." If a sentence sounds like writing, cut it and say
the plain version. Use a metaphor only when it makes something clearer
AND everyone already knows it.

### NEW: Clear and explicit, everywhere, including talk with the Owner

Everything above applies to every piece of writing: code comments, commit
messages, specs, reports, and every message an AI crew or Captain sends the
Owner. Be clear and explicit. Define every term. If the reader has to work
out what the words mean, the writing failed.

When talking to the Owner about the app, name things the way the screen
names them: "a job card on the board", "the Pro Docs page", "the documents
you got ready for that job". Code names such as "campaign" and "packet rows"
stay in the code. Say what a change does for the user, not which class
changed.

Learned from: December 3. Three questions used code names, and Matt could
not answer them.


---

## 5. Git workflow

**If it builds and runs, push it. Period.**

There are no qualifications. Not "once I like it." Not "after I finish
the screen." The only gate is that the program builds and runs after your
changes.

Always build and run BEFORE you commit and push. Never commit unverified
code. Push early and often. Every delivered increment should BE a
pushable green state.

### NEW: Watch the build lights

The rule above stands: if it builds and runs, push it. Code that builds is
work saved, and tests can be fixed after.

Watch the build server's lights too. When the build goes red, find out why
the same day. If a test fails, write it down as an open item with the test's
name, and fix it soon, so the next real failure does not hide behind an old
red light.

Learned from: December 12. A pushed commit had one failing test, and
GitHub's build went red on Windows and Linux. The failing test pointed at a
real bug, which was then fixed.

### NEW: AI crews in the repo

AI crews follow `protocol/AI_Crew_Best_Practices_20261215.md`: each task on
its own branch, the Owner's uncommitted work left alone, and the Owner
deciding every merge and push. Line endings are set once, in
`.gitattributes`, so git does not warn about them on every commit.


---

## 6. UI feedback

**Never use a spinner. Ever.** A waiting state must say something true:
real progress with real numbers, skeleton content, streamed text, or an
animation that shows the actual work being done.

The app never looks frozen. Startup is near-instant. Settings apply
instantly, with no Apply/OK ceremony.

**Guardrails advise, never decide.** The app looks out for the user, but
it never makes choices for the user. Warn about a likely mistake, but
never block the action, and never pop up modal ceremony.

**Stupid-proofing means not making the user FEEL stupid.** You cannot
cure stupid, and that was never the real job of stupid-proofing.
When the app shows an error or a warning, the message states facts about 
the situation — "that looks like a Gemini key" — and never passes a verdict 
on the person. When the user makes a mistake, the app helps them recover 
from it and never punishes them for it. For instance, the app keeps what 
they typed instead of erasing it, points out what looks wrong, offers the 
fix, and lets them carry on.

**Never give a vague rejection.** Every message the app shows says
plainly what happened, says why when the why is actionable, and ends with
a next step the person can actually take — the specific thing that works,
not "try again."

**When all else fails, be helpful.** A limit is never announced without a
button that gets past it, when such a button exists.

### NEW: The screen never claims more than it knows

The user trusts what the screen says. Every mark, word and number on it
must be true at the moment it is shown.

1. **A status mark shows only what a real check confirmed.** Show a check
   mark, a green light, or a word such as "Connected" only after the app
   tested the thing and the test worked. A filled-in setting is not proof.
   Example: show "Connected to the printer" only after the app reached the
   printer, not because a printer name is saved.

2. **"Could not check" has its own look and its own words.** Every check
   has three possible results:
   - checked, and it is fine;
   - checked, and there is a problem;
   - could not check at all.
   Show the third result differently from the first two, and say in words
   that the answer is unknown. Never let it look like "fine". Example: a
   backup app that cannot reach its server does not show "All backed up".
   It shows "Could not reach the backup server. It is unknown whether your
   files are backed up."
   Space-saving example: give each of the three results its own small icon,
   such as a check, a warning sign and a question mark, with a hover tip
   that says in a few words what it means: "Checked: still open", "Checked:
   posting is gone", "Could not check: Job Crush can't read this site". The
   icon keeps the row small, and the tip makes the state clear.

3. **A number on screen matches what is on screen.** A count in a label,
   such as "Outside your area (12)", equals the number of rows the user
   sees under it. Count each item once, even when it arrived from two
   places.

Learned from: Job Crush. A brain's check mark had to wait for a real test
call. Cards on sites Job Crush cannot read looked like cards that were
checked and fine. A tab count counted a job twice when two sites found it.

### NEW: How the app talks

These rules add to "Never give a vague rejection" above.

1. **The app never says "I".** It talks about itself by name, in the third
   person, and to the user as "you". A program is not a person. Example:
   "Job Crush can't check this one", not "I can't check this one".
2. **Every button label is an action.** It says what happens when it is
   pressed. Examples: "Mark it as sent", not "I've sent it". "Search the
   web for it", not "More options".
3. **A message uses the names the screen uses.** If the button says "Scout
   now", the message says "press Scout now again", not "sweep again". If
   the tab says "Experience & Education", the message names it exactly that
   way, so the user can find it.
4. **A message never claims what the app cannot know.** Example: when one
   job site fails, the message does not say "The other sites still work".
   The app does not know that, and it is false when the whole internet
   connection is down.
5. **A message never points at something that is not there.** It never
   says "press the Add button" on a screen with no Add button.

Learned from: Job Crush. Rules 1 and 2 came from the change "Job Crush no
longer says I" (October 27, 2026). Rules 3 to 5 came from the review of the
rewritten messages (December 3, 2026).

### NEW: How and when a view updates

These rules hold in any language. Qt calls its update system signals.
Other frameworks use events or observers. The rules are the same.

1. **Every change goes through the update system.** When code changes a
   value that a view shows, the code announces the change through the
   update system: in Qt, by emitting the property's NOTIFY signal. This
   includes the first time the value is loaded, for example when settings
   are read at startup. A change that skips the update system leaves the
   view showing old data.
2. **Update on change, never on a timer.** The class that owns the data
   announces each change once. A view that is on screen updates when it
   receives that announcement. No view and no class re-checks data on a
   timer to see whether it changed. Polling wastes time and power.
3. **A view that is not on screen may wait.** It does not have to follow
   every change. It may load fresh data when it is opened.
4. **Each view states which way it updates,** in a comment at the top of
   its viewmodel: "updates live" or "loads when opened". Example: the job
   board updates live while a sweep adds jobs, because the user is
   watching it. The Stats page loads when opened.
5. **The outside world is the only exception.** A job site or another
   service cannot announce its changes to the app, so the app asks it. It
   asks only when the user presses a button or at a set time, such as a
   daily sweep. It never asks in a loop.

Learned from: Job Crush loaded the saved Moonlight tips choice at startup
without emitting its signal, so the Settings page showed the wrong choice.
Matt added rules 2 to 5 on December 14.

### NEW: Saves are visible, failed or not

The user must know at once whether what they entered was saved.

1. **A failed save marks the field.** The exact field that did not save
   gets a red outline.
2. **A short message sits right under that field.** It uses the space
   already there, in one short sentence: what happened and what to do.
   Example: "Not saved: the database was busy. Press Save again." Anything
   longer goes in a hover tip on that message, not under the field.
3. **The app never writes over what the user is typing.** Auto-fill is
   allowed before the user starts, such as filling a common field from
   earlier entries. Once the user clicks into a field and it has focus, the
   app stops filling it. After a failed save, the user's text stays exactly
   as typed.
4. **A save that worked is confirmed where the user can see it.** Examples:
   a small green check beside the field, or a short note that fades away.
   Pick what fits the screen. The confirmation never blocks the screen and
   never needs a click to close, as section 6 says: no modal ceremony.
5. **A failed save never looks saved.** Nothing on screen suggests it
   worked.

Learned from: Job Crush item 33. An edit to a school or a job could fail and
still look saved. Matt's answer on December 4: a red outline and a message.
Rules 2 to 4 refined by Matt on December 14.


---

## 7. Error handling and logging

**Error messages are clear and exact.** That rule covers the log as much
as the screen.

The code detects errors itself. Every operation that can fail is checked
right where it happens, and a failure is logged at that spot. A failure
is never swallowed, and never left to surface three layers later as a
mystery.

Every error log line answers three questions: what went wrong, where in
the code it happened, and which object ran into the trouble. This line
answers all three:

    SettingsFileReader::loadSettingsFile: could not open
    "preferences.ini" — the file does not exist

A log written this way is a map. The reader walks straight to the
failing method and the exact object that hit trouble. A log line that
only says something failed leaves the reader searching the whole
program.

### NEW: A count says what really happened

A total of "saved" or "new" items counts only what was really saved. When a
batch fails, it counts as failed, and the open transaction is rolled back.

Learned from: when a batch of 200 jobs failed to save, it was still counted
as saved and new, and the open transaction blocked the next batch.

---

## 8. NEW: The user's data

*Not yet reviewed by Matt.*

1. **The program never deletes the user's data on its own judgment.**
   Deleting something, or no longer keeping it, is the Owner's decision.
   Old things move to an archive. They are not destroyed.
   Learned from: removing a job card also deleted that job's documents. Matt
   wanted them kept as a record of what was sent.

2. **The database grows. It never breaks old data.** A new field is a new
   column with a default value. When an older database opens, the program
   adds the column. A test opens a database from before the change and
   checks that every record still loads.

3. **Every fact has one place where it is kept for real.** That place is
   called its source of truth. Other places show a copy. When the two
   disagree, the source of truth wins, and a change made anywhere is written
   to the source of truth at once. Each project writes down the source of
   truth for its main facts. (Job Crush's are in section 12.)

4. **An import never makes up a value.** When the incoming data does not say
   something, that fact stays empty. A guess is never saved as a fact.
   Learned from: an import guessed "Applied" for a job folder that had no
   status, saved the guess, and moved a Closed job back to Applied.

5. **Files are written safely.** Write to a temporary file first, with
   `QSaveFile` in Qt. Replace the real file only when the whole write
   worked. To check that a file was written, check the write, not that a
   file exists at that path.
   Learned from: a PDF check passed because an old PDF was already there.

6. **Writes that belong together happen all at once or not at all.** Put
   them in one database transaction. If any step fails, roll back every
   step.

---

## 9. NEW: More Qt and QML rules

*Not yet reviewed by Matt.* Screen updates are covered in section 6, and
background threads in section 1.

1. **Give every viewmodel property its real type in QML,** such as `int`,
   `string` or `bool`, never `var`. Then a wrong type shows up as an error
   at once, not as a blank field later.
2. **Never break a binding by accident.** A QML binding keeps a value tied
   to another value, such as a text box tied to the saved text. Assigning a
   value in JavaScript cuts that tie, and the box stops following the saved
   text. When code must set a bound value, it sets the tie again with
   `Qt.binding()`.
   Learned from: an edit box stopped showing its saved text.
3. **Tab always moves to the next field.** A key handler that does not use
   a key sets `accepted = false`, so Qt passes the key on.
   Learned from: a tag entry field trapped the Tab key.
4. **Each list role has one meaning, written in the header.** A role is a
   named column of data that a QML list reads, such as "company name". Two
   roles never return the same thing.
   Learned from: two source-name roles returned the same text.
5. **No hard-coded colors.** Every color comes from the theme.
6. **Build against the lowest Qt version the project supports.** Write that
   version in the README and in the build file, and test with it.
   Learned from: Job Crush needs Qt 6.5, and a crew could only get 6.4.
7. **The app keeps its files where `QStandardPaths` says.** Tests use their
   own temporary folders and settings, never the user's.

---

## 10. NEW: Testing the code

*Not yet reviewed by Matt.* The crew's testing discipline (a test that fails
first, a separate reviewer, saying what was never tested) is in the AI crew
file. These rules are about the test code itself.

1. **One test program per class under test,** in the `tests` folder, run by
   `ctest`.
2. **Tests build the Logic and Model classes on their own,** with no window.
3. **A test that needs a database makes a new one in a temporary folder.**
   A test that needs settings uses isolated test settings.
4. **A test that needs an outside service reads a saved reply from a
   file.** It never calls the real service.
5. **Use a table test for inputs with many forms.** One test holds a list of
   inputs and the answer expected for each, such as many ways of writing a
   city. Adding a case is adding one line.

---

## 11. NEW: Reading text from the outside world

*Not yet reviewed by Matt.* This is text the program does not control:
postings, emails, imported files, names that users type.

1. **Match whole words.** A whole word is the full word, not a piece of a
   longer word. Looking for "lead" must not find it inside "Leadership".
   Learned from: "Leadership Institute" was read as a job title.
2. **Make both sides look the same before comparing.** Turn both into the
   same form first: the same capital letters, the same spacing, the same
   short forms, such as "St." and "Saint", or "PA" and "Pennsylvania".
3. **Check the number, not only the word.** A word can appear for other
   reasons. Before reading pay as hourly because the text says "hour",
   check that the number is small enough to be an hourly rate.
   Learned from: "$90,000 per year, 40 hours per week" was read as
   $187 million a year.
4. **Decide ties on purpose.** When an input fits two answers equally, a
   written rule picks the answer, or the user does. The order of a list
   never decides.
   Learned from: a "Reference letter" was filed as a cover letter.
5. **Decode coded text in one pass.** Some formats store characters as
   codes, such as `&amp;` for `&`. Decode once, left to right. Decoding twice
   turns real text into the wrong text.
6. **Know which parts of a web link name the thing.** Some parts of a link
   only track clicks and can be dropped. Parts that name the item, such as a
   job id, are never dropped.
   Learned from: two different jobs ended up with the same link.

---

## 12. NEW: Job Crush, and apps where an AI does the work

*Not yet reviewed by Matt.* These rules are for Job Crush and for apps built
the same way: an outside AI does the work, and the app shows that work to
the user.

1. **The AI does the work. The app shows it at a glance** and hands things
   off. It is not an app with an AI helper added on.
2. **A person checks and submits everything that goes out under the user's
   name.** The app never sends an application. No spam, and no puffed-up
   fit.
3. **The files the AI writes have one written format,** kept in one place
   in the code. The instructions the user gives the AI come from that same
   place, so the two can never disagree. In Job Crush that place is
   `AiBuddyInstructions`, and the file is `JobQuest.txt`.
4. **Read only official data services and published feeds.** No scraping
   of web pages.
5. **A new outside service plugs in at one seam.** Adding a job site or an
   AI vendor is one new class and one line to register it. Nothing above
   that seam changes.
6. **A feature tested with only one AI is turned on only for that AI.**
   With any other AI, the app offers a simpler version that is true.
7. **Job Crush's source of truth:** each job's `JobQuest.txt` file is the
   source of truth for that job. The card on the board shows what the file
   says. A change made on the card is written to the file at once.
8. **Money is whole dollars.** Salaries are compared in whole dollars, and
   hourly pay counts 2000 hours a year (40 hours a week for 50 weeks).

Learned from: the Apply Tonight design talk (December 12), the re-import fix
(December 12), and Matt's answers on December 14.
