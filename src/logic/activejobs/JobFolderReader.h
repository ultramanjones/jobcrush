#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>

#include "JobQuestFile.h"

// JobFolderReading
//
// What one job folder held when JobFolderReader looked at it. Plain data.
struct JobFolderReading {
    // What JobFolderReader found in the folder.
    enum class WhatWasFound {
        // JobQuest.txt was read. readResult holds what it says.
        QuestFileRead,
        // JobQuest.txt still has the last-changed time Job Crush saved the last
        // time it read or wrote the file. It was not read again.
        QuestFileUnchanged,
        // The folder holds no JobQuest.txt and no HOW TO APPLY.txt.
        QuestFileMissing,
        // The folder holds a HOW TO APPLY.txt and no JobQuest.txt.
        OlderLayoutOnly,
        // JobQuest.txt is there, but it could not be opened.
        CouldNotOpen,
        // JobQuest.txt changed while it was being read. What was read may be
        // half of the old file and half of the new one, so it is thrown away.
        // Windows tells Job Crush about the change, and the next look reads it.
        ChangedWhileBeingRead
    };

    // The job folder's name inside the Active Jobs folder.
    QString folderName;

    WhatWasFound whatWasFound = WhatWasFound::QuestFileMissing;

    // The last-changed time of JobQuest.txt, taken BEFORE the file was read.
    // If the file changes after this time, then the file's time no longer
    // matches this one, and the next look reads the file again.
    QDateTime fileChangedTimestamp;

    // What JobQuest.txt says. Only filled in when whatWasFound is
    // QuestFileRead.
    JobQuestFile::ReadResult readResult;
};

// JobFolderLookRequest
//
// What ActiveJobsFolder asks JobFolderReader to do. Plain data.
struct JobFolderLookRequest {
    // The Active Jobs folder: the folder that holds one subfolder per job.
    QString activeJobsFolderPath;

    // For each job folder Job Crush already knows, the last-changed time its
    // JobQuest.txt had when Job Crush last read or wrote it. The key is the
    // folder's name in lower case, because Windows does not care about case in
    // a name. A JobQuest.txt that still has the same time is not read again.
    QHash<QString, QDateTime> knownFileTimestamps;

    // True when at least one card on the board already has a job folder. Then
    // a missing Active Jobs folder is not made again. An empty new folder
    // would look as if the user had deleted every job in it.
    bool cardsAlreadyHaveFolders = false;

    // Empty, or a folder the user picked in Settings with "Import a folder".
    // When it is set, its job folders are copied into the Active Jobs folder
    // before anything is read.
    QString importFromFolderPath;
};

// JobFolderImportOutcome
//
// What happened when job folders were copied in. Plain data.
struct JobFolderImportOutcome {
    // True when the request asked for an import.
    bool importWasAsked = false;

    // One sentence when nothing could be copied at all, for example because
    // the picked folder holds no job folders. Empty otherwise.
    QString refusalSentence;

    int jobsCopied = 0;

    // Job folders skipped because the Active Jobs folder already has a folder
    // with the same name.
    int jobsAlreadyThere = 0;

    // One sentence per job folder that could not be copied, starting with the
    // folder's name.
    QStringList jobsThatFailed;
};

// JobFolderLookResult
//
// Everything JobFolderReader found in one look. Plain data.
struct JobFolderLookResult {
    // The Active Jobs folder that was read. ActiveJobsFolder compares it with
    // the folder it uses now, and throws the result away if they differ.
    QString activeJobsFolderPath;

    // Whether the Active Jobs folder could be read.
    enum class ActiveJobsFolderState {
        // It was listed. readings holds every job folder in it.
        WasRead,
        // It did not exist, no card needed it yet, and it could not be made.
        CouldNotBeMade,
        // It is gone, and cards on the board have job folders in it. It may
        // have been moved, or be on a drive that is not plugged in.
        IsMissing,
        // It is there, but the system would not list what is in it.
        CouldNotBeRead
    };
    ActiveJobsFolderState folderState = ActiveJobsFolderState::WasRead;

    // One reading per subfolder of the Active Jobs folder, sorted by name.
    QList<JobFolderReading> readings;

    // Every path the disk watcher should watch: the Active Jobs folder, each
    // job folder, and each JobQuest.txt.
    QStringList pathsToWatch;

    JobFolderImportOutcome importOutcome;
};

Q_DECLARE_METATYPE(JobFolderLookRequest)
Q_DECLARE_METATYPE(JobFolderLookResult)

// JobFolderReader
//
// Does the slow disk work for ActiveJobsFolder on a background thread, so the
// window never stops answering while Job Crush reads hundreds of job folders.
//
// It copies job folders in when the user imports them, lists the Active Jobs
// folder, and reads each JobQuest.txt that changed. It never touches the
// database or the board. Those belong to the main thread. ActiveJobsFolder
// takes the readings and puts them on the board itself.
//
// It sends progressMade as it goes, so the Settings page can show how far
// along it is.
class JobFolderReader : public QObject {
    Q_OBJECT
public:
    explicit JobFolderReader(QObject *parent = nullptr);

    // Does everything the request asks for, then sends everyJobFolderRead
    // with the same requestNumber. Runs on the background thread.
    void readEveryJobFolder(int requestNumber, const JobFolderLookRequest &request);

    // The words for each step, used in progressMade. ActiveJobsFolder uses the
    // same words for its own steps, so they all read alike.
    static QString copyingStepText();
    static QString readingStepText();

    // Saves fileText as JobQuest.txt in jobFolderPath. QSaveFile writes beside
    // the file and swaps it in at the end, so a program reading at the same
    // moment never sees half a file. Hands back the file's new last-changed
    // time. False, with a log line, when the write failed. Safe to call from
    // any thread, because it touches nothing but the one file.
    static bool writeQuestFile(const QString &jobFolderPath, const QString &fileText,
                               QDateTime &fileChangedTimestamp);

    // True when the folder is there and the system lists what is in it. An
    // empty list alone does not prove that, because Qt also gives an empty
    // list for a folder it is not allowed to open. Safe to call from any
    // thread.
    static bool canListFolder(const QString &folderPath);

    // A name Windows accepts for a folder. The characters it refuses are taken
    // out, and so are trailing dots and spaces, which it quietly drops.
    static QString folderNameWindowsAccepts(const QString &wantedName);

signals:
    // How far along the work is. stepText names the step, for example
    // "Reading job folders". foldersDone counts up to folderCount.
    void progressMade(int requestNumber, const QString &stepText, int foldersDone,
                      int folderCount);

    // The look is finished. Sent once per call to readEveryJobFolder.
    void everyJobFolderRead(int requestNumber, const JobFolderLookResult &lookResult);

private:
    // Copies the job folders in request.importFromFolderPath into the Active
    // Jobs folder.
    JobFolderImportOutcome copyJobFoldersIn(int requestNumber,
                                            const JobFolderLookRequest &request);

    // Reads one job folder.
    JobFolderReading readOneJobFolder(const QString &activeJobsFolderPath,
                                      const QString &folderName,
                                      const QHash<QString, QDateTime> &knownFileTimestamps) const;

    // Sends progressMade if enough time passed since the last one, or if this
    // is the last folder. Sending it for every folder would flood the main
    // thread with hundreds of signals it has to redraw for.
    void reportProgress(int requestNumber, const QString &stepText, int foldersDone,
                        int folderCount);

    // When progressMade was last sent, in milliseconds since the epoch.
    qint64 lastProgressMilliseconds = 0;
};
