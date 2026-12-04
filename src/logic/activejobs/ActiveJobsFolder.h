#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include "../../model/ActiveJobFolder.h"
#include "../../model/JobPosting.h"
#include "JobFolderReader.h"
#include "JobQuestFile.h"

class ActiveJobFolderRepository;
class JobPipelines;
class JobPostingRepository;
struct TargetedJob;

// ActiveJobsFolder
//
// Keeps the board and the Active Jobs folder the same.
//
// Job Crush cannot see every job board. People find jobs on FlexJobs,
// ZipRecruiter and many other sites, often with an outside AI doing the work.
// The Active Jobs folder is how those jobs reach the board: each job is a
// subfolder holding a JobQuest.txt file, and any AI that can write a text file
// can add a job or change one. Resumes and cover letters go in the same
// subfolder, so the user always knows where to find them.
//
// It works in both directions:
//  - A JobQuest.txt that is new or has changed is read, and the board follows
//    it. Windows says when a file changes; Job Crush waits one second after
//    the last change before reading, so a half-written file is never read.
//    On launch every file's last-changed time is compared with the one saved,
//    to catch changes made while Job Crush was closed.
//  - A card the user moves, dates or writes notes on is written back into its
//    JobQuest.txt. Every card on the board gets a job folder, so this is true
//    for jobs Job Crush found itself as well.
//
// If both change at once, the newest change wins.
//
// What it never does: delete anything. A folder the user deletes is not made
// again, and a card taken off the board leaves its folder where it is.
//
// Reading hundreds of folders takes time, so the work runs in three steps,
// and the window keeps answering through all of them:
//  1. JobFolderReader copies and reads the folders on a background thread.
//  2. This class puts what was read on the board, a short slice at a time.
//     The database and the board belong to the main thread, so this step
//     cannot move to the background. Between slices the window redraws and
//     answers clicks.
//  3. Every card with no job folder gets one, again a short slice at a time.
// While the work runs, isBusyWithFolders is true and folderWorkProgressChanged
// says how far along it is.
class ActiveJobsFolder : public QObject {
    Q_OBJECT
public:
    ActiveJobsFolder(JobPipelines &pipelines,
                     JobPostingRepository &postingRepository,
                     ActiveJobFolderRepository &activeJobFolderRepository,
                     QObject *parent = nullptr);

    // Stops the background thread. Waits for the folder it is copying or
    // reading right now to finish, so no file is left half copied.
    ~ActiveJobsFolder() override;

    // Reads which folder the user chose last time. Called once from the
    // composition root.
    void loadFromSettings();

    // Makes the folder if it is not there, starts reading every job folder in
    // it, gives every card on the board a job folder, and starts watching for
    // changes. Called once from the composition root, after the board is
    // loaded. It returns before the reading is done. folderWorkFinished says
    // when it is.
    void startKeepingTheBoardAndFolderTheSame();

    // Where the Active Jobs folder is.
    QString folderPath() const;

    // Where it is when the user has not chosen: Documents/Job Crush/Active Jobs.
    static QString defaultFolderPath();

    // Moves Job Crush to a different Active Jobs folder. The old folder is
    // left exactly as it is. The board's cards get job folders in the new
    // one. Returns false with the reason when the folder cannot be used, or
    // when Job Crush is still busy with the folders.
    bool setFolderPath(const QString &newFolderPath, QString &reasonText);

    // Starts bringing in job folders from somewhere else: a folder of job
    // folders, or one job folder. Each one is COPIED into the Active Jobs
    // folder, so the originals are never changed. Older folders that have a
    // HOW TO APPLY.txt instead of a JobQuest.txt are read too, and get a
    // JobQuest.txt in the copy.
    //
    // Returns false, with the reason in reasonText, when the import cannot
    // start. Returns true, with a sentence saying it started, when it can.
    // importFinished says what happened when it is done.
    bool importJobFolders(const QString &chosenFolderPath, QString &reasonText);

    // True while Job Crush is copying, reading or writing job folders.
    bool isBusyWithFolders() const;

    // The step the folder work is on, for example "Reading job folders".
    // Empty when Job Crush is not busy.
    QString folderWorkStepText() const;

    // How far along the step is: folderWorkDone counts up to folderWorkTotal.
    // Both are 0 until the step knows how many folders it has.
    int folderWorkDone() const;
    int folderWorkTotal() const;

    // How many job folders the Active Jobs folder holds.
    int jobFolderCount() const;

    // What the last look at the folder found, in one sentence.
    QString lastLookText() const;

    // One sentence per job folder that needs fixing, each starting with the
    // folder's name. Empty when every folder is fine.
    QStringList folderProblemSentences() const;

    // The full path of the job folder for one card, or empty when the card
    // has none.
    QString jobFolderPathForCard(qint64 jobApplicationId) const;

    // The text the user pastes into an outside AI. See AiBuddyInstructions.h.
    QString instructionsForAnOutsideAi() const;

    // Starts reading every job folder that is new or has changed, then gives
    // every card that has no folder one. The watcher calls this one second
    // after the last change on disk. The tests call it directly and wait for
    // folderWorkFinished. If the folder work is already running, then another
    // look runs as soon as it is done.
    void lookAtEveryJobFolder();

signals:
    void folderPathChanged();

    // Something about the folder changed: the count, the problems, or the
    // last-look sentence.
    void folderStatusChanged();

    // The folder work started, moved on, or stopped.
    void folderWorkProgressChanged();

    // The folder work is done. isBusyWithFolders is false again.
    void folderWorkFinished();

    // An import started by importJobFolders is done. reasonText says what
    // happened, in one or more sentences. jobsBroughtIn is how many job
    // folders were copied in.
    void importFinished(const QString &reasonText, int jobsBroughtIn);

private:
    // The steps of the folder work, in order.
    enum class FolderWorkStep {
        Idle,
        // JobFolderReader is copying or reading on the background thread.
        WaitingForTheReader,
        // The readings are going on the board, a slice at a time.
        PuttingJobsOnTheBoard,
        // Cards are getting job folders, a slice at a time.
        MakingJobFolders
    };

    // The watcher saw a change. Starts the one-second wait again.
    void somethingChangedOnDisk();

    // The board changed. Writes the change into the job folders, unless the
    // folder work is running. The folder work writes every card when it gets
    // to step 3, so nothing is missed.
    void whenTheBoardChanges();

    // Writes each card's column, applied date and notes into its JobQuest.txt
    // when they differ from what was last written. Makes a job folder for any
    // card that has none.
    //
    // timeLimitMilliseconds is how long it may work before it stops. -1 means
    // no limit. Returns true when every card was handled, and false when it
    // stopped early. It always handles at least one card that needs work
    // before it stops, so calling it again always gets further.
    bool writeBoardChangesToFolders(qint64 timeLimitMilliseconds);

    // Step 1. Hands the folder to JobFolderReader. importFromFolderPath is
    // empty, or the folder the user picked to import.
    void startFolderWork(const QString &importFromFolderPath);

    // JobFolderReader sent progress.
    void whenTheReaderMakesProgress(int requestNumber, const QString &stepText,
                                    int foldersDone, int folderCount);

    // JobFolderReader is done. Starts step 2.
    void whenEveryJobFolderIsRead(int requestNumber, const JobFolderLookResult &lookResult);

    // Step 2. Follows readings until the slice time runs out, then asks the
    // event loop to call it again. Starts step 3 after the last reading.
    void followSomeReadings();

    // Puts one reading on the board.
    void followOneReading(const JobFolderReading &reading);

    // Step 3. Makes job folders until the slice time runs out, then asks the
    // event loop to call it again. Finishes after the last card.
    void makeSomeJobFolders();

    // Sets the watcher, the counts and the sentence for the Settings page,
    // and says the work is done.
    void finishFolderWork();

    // Sets the step and the count, and sends folderWorkProgressChanged.
    void setFolderWorkProgress(FolderWorkStep step, const QString &stepText,
                               int foldersDone, int folderCount);

    // How many cards on the board have no job folder.
    int cardsWithNoJobFolder() const;

    // Points the disk watcher at exactly these paths.
    void watchThesePaths(const QStringList &pathsToWatch);

    // The import's result in one or more sentences.
    static QString importSentenceFor(const JobFolderImportOutcome &importOutcome);

    // Reading one file.

    // A known folder's file changed. Moves the card, sets its date and notes,
    // and corrects the job's facts, to match the file.
    void followChangedFile(ActiveJobFolder &link, const JobQuest &quest,
                           const QDateTime &fileChangedTimestamp,
                           const QString &folderName);

    // A folder Job Crush has not seen before. Ties it to the card for the same
    // job if there is one, or puts a new card on the board. False when it
    // could do neither; the problem list or the log says why.
    bool putNewFolderOnTheBoard(const QString &folderName, const JobQuest &quest,
                                const QDateTime &fileChangedTimestamp);

    // Every job posting Job Crush has, read from the database the first time
    // it is asked for in each look, and kept until the look ends. Reading it
    // once per new folder would read thousands of postings hundreds of times.
    QList<JobPosting> &postingsForThisLook();

    // Writing one file.

    // Makes a new job folder and JobQuest.txt for a card that has none.
    void makeJobFolderForCard(const TargetedJob &targetedJob);

    // A job folder is tied to a card, but its JobQuest.txt is gone. Writes the
    // file again from the card, so the folder and the card agree. Returns
    // false when the folder is not tied to a card on the board, or the write
    // failed.
    bool writeMissingQuestFileFromCard(const QString &folderName);

    // Everything a card knows about its job, as a JobQuest.
    static JobQuest questForCard(const TargetedJob &targetedJob);

    // Saves JobQuest.txt in one job folder and hands back the file's new
    // last-changed time. False, with a log line, when the write failed.
    bool writeQuestFile(const QString &folderName, const QString &fileText,
                        QDateTime &fileChangedTimestamp);

    // A folder name Windows accepts and no folder in Active Jobs has yet.
    QString uniqueFolderNameFor(const QString &wantedName) const;

    // The saved link for one folder name or one card, or nullptr.
    ActiveJobFolder *linkForFolder(const QString &folderName);
    ActiveJobFolder *linkForCard(qint64 jobApplicationId);
    const ActiveJobFolder *linkForCard(qint64 jobApplicationId) const;

    // Adds "folder name: sentence" to the list the Settings page shows.
    void reportProblem(const QString &folderName, const QString &problemSentence);

    JobPipelines &board;
    JobPostingRepository &postingRepository;
    ActiveJobFolderRepository &linkRepository;

    // The folder the user picked. Empty means the default folder.
    QString chosenFolderPath;

    // One link per job folder. A link ties a folder name to a card, and holds
    // what was last read from or written to the file, so a change on either
    // side can be spotted.
    QList<ActiveJobFolder> links;
    QFileSystemWatcher diskWatcher;
    QTimer waitForWritingToStop;

    // False until the composition root calls
    // startKeepingTheBoardAndFolderTheSame. Nothing is read or written before.
    bool hasStarted = false;

    // The background thread and the reader that lives on it. The reader is
    // deleted by the thread when the thread stops.
    QThread folderReaderThread;
    JobFolderReader *folderReader = nullptr;

    // Counts up by one for each request sent to the reader. An answer with
    // any other number is old and is thrown away.
    int lastLookRequestNumber = 0;

    // Where the folder work is, for the progress bar.
    FolderWorkStep folderWorkStep = FolderWorkStep::Idle;
    QString folderWorkStepWords;
    int folderWorkFoldersDone = 0;
    int folderWorkFolderCount = 0;

    // True when another look was asked for while the folder work ran, or when
    // a file changed while it was being read. Another look starts one second
    // after the work is done.
    bool lookAgainWhenDone = false;

    // What the reader sent, while step 2 works through it.
    JobFolderLookResult pendingLook;
    int nextReadingIndex = 0;

    // Step 3: how many cards had no job folder when step 3 started.
    int cardsWithNoFolderAtStart = 0;

    // See postingsForThisLook.
    QList<JobPosting> postingsKnownThisLook;
    bool postingsLoadedThisLook = false;

    // What this look has found so far. They replace the values below when the
    // look is done, so the Settings page never shows half a look.
    int foldersSeenThisLook = 0;
    int jobsAddedThisLook = 0;
    int jobsChangedThisLook = 0;
    int questFilesWrittenAgainThisLook = 0;
    QStringList problemsThisLook;

    // What the last look found, for the Settings page.
    int jobFoldersSeen = 0;
    QString lastLookSentence;
    QStringList problemSentences;
};
