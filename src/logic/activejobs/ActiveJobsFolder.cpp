#include "ActiveJobsFolder.h"

#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

#include "../../model/ActiveJobFolderRepository.h"
#include "../../model/JobPostingRepository.h"
#include "../jobscout/DuplicateJobDetector.h"
#include "../pipelines/CampaignRemover.h"
#include "../pipelines/JobPipelines.h"
#include "AiBuddyInstructions.h"
#include "OlderJobFolderReader.h"

namespace {

const QString folderPathSettingKey = QStringLiteral("activeJobs/folderPath");

// How long to wait after the last change on disk before reading. An AI or an
// editor often saves a file in several steps, and a file read halfway through
// is a file read wrong.
constexpr int quietMillisecondsBeforeReading = 1000;

// The board stores an applied date at noon. A date stored at midnight can slide
// to the day before when it is read in another time zone; noon has twelve hours
// of room either way. JobPipelines uses the same hour, so the two always agree.
constexpr int appliedHourOfDay = 12;

// The whole file as text. fileWasRead is false when it could not be opened.
// The caller says what went wrong, because only it knows which folder this is.
QString readWholeFile(const QString &filePath, bool &fileWasRead)
{
    QFile file(filePath);
    fileWasRead = file.open(QIODevice::ReadOnly);
    if (!fileWasRead) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

QDateTime lastChangedTimeOf(const QString &filePath)
{
    // A fresh QFileInfo every time. QFileInfo remembers what it read, and a
    // remembered time is how a change gets missed.
    return QFileInfo(filePath).lastModified();
}

// Who made a job, as Job Crush stores it. "Job Crush" and "You" map to the
// two words Job Crush already uses; anything else is kept as written, so a
// job ChatGPT made says ChatGPT.
QString scoutSourceFor(const QString &questCreatedBy)
{
    const QString cleanName = questCreatedBy.simplified();
    const QString lowerName = cleanName.toLower();
    if (cleanName.isEmpty()) {
        return QStringLiteral("Imported");
    }
    if (lowerName == QStringLiteral("job crush") || lowerName == QStringLiteral("jobcrush")) {
        return ScoutSourceText::Scout;
    }
    if (lowerName == QStringLiteral("you") || lowerName == QStringLiteral("me")
            || lowerName == QStringLiteral("myself")) {
        return ScoutSourceText::You;
    }
    return cleanName;
}

// The day only. The board stores an applied date at noon, and comparing whole
// timestamps would call noon and midnight on the same day a change.
QDate appliedDayOf(const QDateTime &appliedTimestamp)
{
    return appliedTimestamp.isValid() ? appliedTimestamp.date() : QDate();
}

// How long one slice of work on the main thread may run before the window
// gets a turn to redraw and answer clicks. Each slice ends with one redraw of
// the board, so a slice must not be too short either, or the redraws take
// longer than the work.
constexpr qint64 millisecondsOfWorkPerSlice = 150;

// How a card is named in a message: "Company - Title".
QString cardNameFor(const TargetedJob &targetedJob)
{
    return targetedJob.posting.companyName + QStringLiteral(" - ")
           + targetedJob.posting.positionTitle;
}

} // namespace

ActiveJobsFolder::ActiveJobsFolder(JobPipelines &pipelines,
                                   JobPostingRepository &postingRepositoryToUse,
                                   ActiveJobFolderRepository &activeJobFolderRepository,
                                   CampaignRemover &campaignRemover,
                                   QObject *parent)
    : QObject(parent)
    , board(pipelines)
    , postingRepository(postingRepositoryToUse)
    , linkRepository(activeJobFolderRepository)
    , cardRemover(campaignRemover)
{
    waitForWritingToStop.setSingleShot(true);
    waitForWritingToStop.setInterval(quietMillisecondsBeforeReading);
    connect(&waitForWritingToStop, &QTimer::timeout,
            this, &ActiveJobsFolder::lookAtEveryJobFolder);

    connect(&diskWatcher, &QFileSystemWatcher::directoryChanged,
            this, &ActiveJobsFolder::somethingChangedOnDisk);
    connect(&diskWatcher, &QFileSystemWatcher::fileChanged,
            this, &ActiveJobsFolder::somethingChangedOnDisk);

    connect(&board, &JobPipelines::boardChanged,
            this, &ActiveJobsFolder::whenTheBoardChanges);

    // The reader lives on its own thread. Its signals reach this object
    // through the event loop, so these two functions always run on the main
    // thread. The result type must be registered for that.
    qRegisterMetaType<JobFolderLookResult>();
    folderReader = new JobFolderReader;
    folderReader->moveToThread(&folderReaderThread);
    connect(&folderReaderThread, &QThread::finished, folderReader, &QObject::deleteLater);
    connect(folderReader, &JobFolderReader::progressMade,
            this, &ActiveJobsFolder::whenTheReaderMakesProgress);
    connect(folderReader, &JobFolderReader::everyJobFolderRead,
            this, &ActiveJobsFolder::whenEveryJobFolderIsRead);
    folderReaderThread.start();
}

ActiveJobsFolder::~ActiveJobsFolder()
{
    folderReaderThread.quit();
    folderReaderThread.wait();
}

void ActiveJobsFolder::loadFromSettings()
{
    QSettings settings;
    chosenFolderPath = settings.value(folderPathSettingKey).toString();
}

QString ActiveJobsFolder::defaultFolderPath()
{
    QString documentsFolderPath =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsFolderPath.isEmpty()) {
        documentsFolderPath = QDir::homePath();
    }
    return QDir(documentsFolderPath).filePath(QStringLiteral("Job Crush/Active Jobs"));
}

QString ActiveJobsFolder::folderPath() const
{
    return chosenFolderPath.trimmed().isEmpty() ? defaultFolderPath() : chosenFolderPath;
}

void ActiveJobsFolder::startKeepingTheBoardAndFolderTheSame()
{
    hasStarted = true;

    // If cards already have job folders, then a missing Active Jobs folder is
    // not made here. JobFolderReader sees that it is missing and says so.
    links = linkRepository.loadAllActiveJobFolders();
    if (!anyCardHasAFolderLink() && !QDir().mkpath(folderPath())) {
        lastLookSentence = QStringLiteral(
            "Job Crush could not make the Active Jobs folder at %1. Pick a different "
            "folder in Settings.").arg(QDir::toNativeSeparators(folderPath()));
        emit folderStatusChanged();
        return;
    }
    lookAtEveryJobFolder();
}

bool ActiveJobsFolder::setFolderPath(const QString &newFolderPath, QString &reasonText)
{
    // The work in progress belongs to the old folder. Changing the folder now
    // would tie the old folder's jobs to the new one.
    if (isBusyWithFolders()) {
        reasonText = QStringLiteral("Job Crush is still working through your job "
                                    "folders. Wait for the bar to finish, then pick the "
                                    "folder again.");
        return false;
    }
    const QString cleanPath = QDir::cleanPath(newFolderPath.trimmed());
    if (cleanPath.isEmpty()) {
        reasonText = QStringLiteral("No folder was picked, so nothing changed.");
        return false;
    }
    if (!QDir().mkpath(cleanPath)) {
        reasonText = QStringLiteral("Job Crush could not use %1. Pick a folder you can "
                                    "save files in, such as one in Documents.")
                         .arg(QDir::toNativeSeparators(cleanPath));
        return false;
    }
    if (QDir(cleanPath) == QDir(folderPath())) {
        reasonText = QStringLiteral("That is already your Active Jobs folder.");
        return true;
    }

    // The old folder names mean nothing inside the new folder. The cards get
    // new job folders there, and jobs already in it are matched to the cards
    // they belong to.
    linkRepository.removeAllActiveJobFolders();
    links.clear();
    setCardsWaitingForAnAnswer({});

    chosenFolderPath = cleanPath;
    QSettings settings;
    settings.setValue(folderPathSettingKey, chosenFolderPath);
    emit folderPathChanged();

    lookAtEveryJobFolder();
    reasonText = QStringLiteral("Your Active Jobs folder is now %1. The old folder was "
                                "left as it was. Job Crush is reading the new one now.")
                     .arg(QDir::toNativeSeparators(chosenFolderPath));
    return true;
}

int ActiveJobsFolder::jobFolderCount() const
{
    return jobFoldersSeen;
}

QString ActiveJobsFolder::lastLookText() const
{
    return lastLookSentence;
}

QStringList ActiveJobsFolder::folderProblemSentences() const
{
    return problemSentences;
}

QString ActiveJobsFolder::jobFolderPathForCard(qint64 jobApplicationId) const
{
    const ActiveJobFolder *link = linkForCard(jobApplicationId);
    if (!link) {
        return QString();
    }
    const QString jobFolderPath = QDir(folderPath()).filePath(link->folderName);
    return QDir(jobFolderPath).exists() ? jobFolderPath : QString();
}

QString ActiveJobsFolder::instructionsForAnOutsideAi() const
{
    return AiBuddyInstructions::instructionsFor(folderPath());
}

// --- Reading the folder -----------------------------------------------------

void ActiveJobsFolder::somethingChangedOnDisk()
{
    // Each new change starts the wait again, so the read happens one second
    // after the LAST change, not the first.
    waitForWritingToStop.start();
}

void ActiveJobsFolder::lookAtEveryJobFolder()
{
    if (!hasStarted) {
        return;
    }
    if (isBusyWithFolders()) {
        lookAgainWhenDone = true;
        return;
    }
    startFolderWork(QString());
}

bool ActiveJobsFolder::isBusyWithFolders() const
{
    return folderWorkStep != FolderWorkStep::Idle;
}

QString ActiveJobsFolder::folderWorkStepText() const
{
    return folderWorkStepWords;
}

int ActiveJobsFolder::folderWorkDone() const
{
    return folderWorkFoldersDone;
}

int ActiveJobsFolder::folderWorkTotal() const
{
    return folderWorkFolderCount;
}

void ActiveJobsFolder::setFolderWorkProgress(FolderWorkStep step, const QString &stepText,
                                             int foldersDone, int folderCount)
{
    folderWorkStep = step;
    folderWorkStepWords = stepText;
    folderWorkFoldersDone = foldersDone;
    folderWorkFolderCount = folderCount;
    emit folderWorkProgressChanged();
}

// --- Step 1: the reader reads, on its own thread ------------------------------

void ActiveJobsFolder::startFolderWork(const QString &importFromFolderPath)
{
    lookAgainWhenDone = false;

    // The links are read fresh from the database at the start of every look.
    // The reader is told the last-changed time Job Crush saved for each file,
    // so it only reads the files that changed.
    links = linkRepository.loadAllActiveJobFolders();
    JobFolderLookRequest lookRequest;
    lookRequest.activeJobsFolderPath = folderPath();
    lookRequest.importFromFolderPath = importFromFolderPath;
    lookRequest.cardsAlreadyHaveFolders = anyCardHasAFolderLink();
    for (const ActiveJobFolder &link : std::as_const(links)) {
        if (link.fileChangedTimestamp.isValid()) {
            lookRequest.knownFileTimestamps.insert(link.folderName.toLower(),
                                                   link.fileChangedTimestamp);
        }
    }

    setFolderWorkProgress(FolderWorkStep::WaitingForTheReader,
                          importFromFolderPath.isEmpty() ? JobFolderReader::readingStepText()
                                                         : JobFolderReader::copyingStepText(),
                          0, 0);

    // The call is queued, so it runs on the reader's thread when that thread
    // gets to it.
    const int requestNumber = ++lastLookRequestNumber;
    QMetaObject::invokeMethod(folderReader,
                              [reader = folderReader, requestNumber, lookRequest]() {
        reader->readEveryJobFolder(requestNumber, lookRequest);
    });
}

void ActiveJobsFolder::whenTheReaderMakesProgress(int requestNumber, const QString &stepText,
                                                  int foldersDone, int folderCount)
{
    if (requestNumber != lastLookRequestNumber
            || folderWorkStep != FolderWorkStep::WaitingForTheReader) {
        return;
    }
    setFolderWorkProgress(FolderWorkStep::WaitingForTheReader, stepText, foldersDone,
                          folderCount);
}

void ActiveJobsFolder::whenEveryJobFolderIsRead(int requestNumber,
                                                const JobFolderLookResult &lookResult)
{
    if (requestNumber != lastLookRequestNumber) {
        return; // an old request; a newer one is on its way
    }

    pendingLook = lookResult;
    nextReadingIndex = 0;
    postingsKnownThisLook.clear();
    postingsLoadedThisLook = false;
    foldersSeenThisLook = 0;
    jobsAddedThisLook = 0;
    jobsChangedThisLook = 0;
    questFilesWrittenAgainThisLook = 0;
    cardsTakenOffThisLook = 0;
    unknownFolderCouldNotBeRead = false;
    problemsThisLook.clear();

    using FolderState = JobFolderLookResult::ActiveJobsFolderState;
    if (lookResult.folderState != FolderState::WasRead) {
        pendingLook.readings.clear();
        const QString shownPath = QDir::toNativeSeparators(lookResult.activeJobsFolderPath);
        switch (lookResult.folderState) {
        case FolderState::IsMissing:
            lastLookSentence = QStringLiteral(
                "Your Active Jobs folder is missing from %1. No cards were taken off your "
                "board. Put the folder back, or pick a different one.").arg(shownPath);
            break;
        case FolderState::CouldNotBeRead:
            lastLookSentence = QStringLiteral(
                "Job Crush could not read your Active Jobs folder at %1. No cards were taken "
                "off your board. Check that you can open the folder, then restart Job "
                "Crush.").arg(shownPath);
            break;
        case FolderState::CouldNotBeMade:
        case FolderState::WasRead:
            lastLookSentence = QStringLiteral(
                "Job Crush could not make the Active Jobs folder at %1. Pick a different "
                "folder in Settings.").arg(shownPath);
            break;
        }
        finishFolderWork();
        return;
    }

    // The links again. Nothing changed them while the reader worked, because
    // whenTheBoardChanges writes nothing while the folder work runs, but a
    // fresh read costs little and is sure.
    links = linkRepository.loadAllActiveJobFolders();

    setFolderWorkProgress(FolderWorkStep::PuttingJobsOnTheBoard,
                          QStringLiteral("Putting jobs on your board"), 0,
                          pendingLook.readings.count());
    followSomeReadings();
}

// --- Step 2: the readings go on the board, a slice at a time ------------------

void ActiveJobsFolder::followSomeReadings()
{
    QElapsedTimer sliceTimer;
    sliceTimer.start();

    // One boardChanged at the end of the slice, not one per job. Each one
    // makes five other objects redraw or recount.
    board.holdBoardChanged();
    while (nextReadingIndex < pendingLook.readings.count()
           && sliceTimer.elapsed() < millisecondsOfWorkPerSlice) {
        followOneReading(pendingLook.readings.at(nextReadingIndex));
        ++nextReadingIndex;
    }
    board.releaseBoardChanged();

    setFolderWorkProgress(FolderWorkStep::PuttingJobsOnTheBoard, folderWorkStepWords,
                          nextReadingIndex, pendingLook.readings.count());

    if (nextReadingIndex < pendingLook.readings.count()) {
        // The event loop redraws the window and answers clicks, then calls
        // this again.
        QTimer::singleShot(0, this, &ActiveJobsFolder::followSomeReadings);
        return;
    }

    // The postings are not needed any more, and there may be thousands.
    postingsKnownThisLook.clear();
    postingsLoadedThisLook = false;

    handleCardsWhoseFolderIsGone();

    jobFoldersSeen = foldersSeenThisLook;
    cardsWithNoFolderAtStart = cardsWithNoJobFolder();
    setFolderWorkProgress(FolderWorkStep::MakingJobFolders,
                          QStringLiteral("Making job folders for your cards"), 0,
                          cardsWithNoFolderAtStart);
    makeSomeJobFolders();
}

void ActiveJobsFolder::followOneReading(const JobFolderReading &reading)
{
    using WhatWasFound = JobFolderReading::WhatWasFound;
    const QString &folderName = reading.folderName;

    switch (reading.whatWasFound) {
    case WhatWasFound::OlderLayoutOnly:
        reportProblem(folderName,
                      QStringLiteral("This folder has a HOW TO APPLY.txt but no "
                                     "JobQuest.txt. Use Import a folder in Settings to "
                                     "bring it in."));
        return;
    case WhatWasFound::QuestFileMissing:
        // A folder tied to a card still belongs to that card. Job Crush knows
        // what job it is, so it writes the file again.
        if (writeMissingQuestFileFromCard(folderName)) {
            ++foldersSeenThisLook;
            ++questFilesWrittenAgainThisLook;
            return;
        }
        reportProblem(folderName,
                      QStringLiteral("There is no JobQuest.txt in this folder, so Job "
                                     "Crush does not know what job it is."));
        return;
    case WhatWasFound::CouldNotOpen:
        ++foldersSeenThisLook;
        if (!linkForFolder(folderName)) {
            unknownFolderCouldNotBeRead = true;
        }
        reportProblem(folderName,
                      QStringLiteral("Job Crush could not open JobQuest.txt. If another "
                                     "program has it open, close it."));
        return;
    case WhatWasFound::ChangedWhileBeingRead:
        // Another program was writing the file. Windows reports the change,
        // but this makes sure the file is read again even if that report was
        // missed.
        ++foldersSeenThisLook;
        lookAgainWhenDone = true;
        return;
    case WhatWasFound::QuestFileUnchanged:
        ++foldersSeenThisLook;
        return;
    case WhatWasFound::QuestFileRead:
        break;
    }
    ++foldersSeenThisLook;

    // The reader read this file a moment ago, on its own thread. If the file
    // has changed since then, what was read is old. Either another program
    // saved it again, or Job Crush wrote a card's change into it. The old
    // reading is dropped, and the next look reads the file as it is now.
    const QString questFilePath =
        QDir(QDir(folderPath()).filePath(folderName)).filePath(JobQuestFile::FileName);
    if (lastChangedTimeOf(questFilePath) != reading.fileChangedTimestamp) {
        lookAgainWhenDone = true;
        return;
    }

    ActiveJobFolder *link = linkForFolder(folderName);
    if (link && link->fileChangedTimestamp.isValid()
            && link->fileChangedTimestamp == reading.fileChangedTimestamp) {
        return; // Job Crush already has this version of the file
    }

    for (const QString &problemSentence : reading.readResult.problemSentences) {
        reportProblem(folderName, problemSentence);
    }
    if (!reading.readResult.hasWhatTheBoardNeeds) {
        return; // read again once it is fixed, because its time will change
    }

    if (link) {
        followChangedFile(*link, reading.readResult.quest, reading.fileChangedTimestamp,
                          folderName);
        ++jobsChangedThisLook;
    } else if (putNewFolderOnTheBoard(folderName, reading.readResult.quest,
                                      reading.fileChangedTimestamp)) {
        ++jobsAddedThisLook;
    }
}

// --- Cards whose job folder was deleted ---------------------------------------

bool ActiveJobsFolder::jobFolderIsThere(const ActiveJobFolder &link) const
{
    return QDir(QDir(folderPath()).filePath(link.folderName)).exists();
}

bool ActiveJobsFolder::anyCardHasAFolderLink() const
{
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (linkForCard(targetedJob.campaign.jobApplicationId)) {
            return true;
        }
    }
    return false;
}

void ActiveJobsFolder::handleCardsWhoseFolderIsGone()
{
    // A folder was still being written, or could not be opened. It may be a
    // job folder under a new name. Taking its old card off now would be wrong,
    // so this waits for a look that reads everything.
    if (lookAgainWhenDone || unknownFolderCouldNotBeRead) {
        return;
    }

    // Find every card whose job folder is gone.
    QList<qint64> goneCardIds;
    bool someAreAlreadyWaiting = false;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        const qint64 jobApplicationId = targetedJob.campaign.jobApplicationId;
        ActiveJobFolder *link = linkForCard(jobApplicationId);
        if (!link) {
            continue; // step 3 gives this card its first folder
        }
        if (jobFolderIsThere(*link)) {
            // The folder came back after the user chose to keep the card. If
            // it is deleted again, that is a new choice.
            if (link->userKeepsCardWithoutFolder) {
                link->userKeepsCardWithoutFolder = false;
                if (!linkRepository.updateActiveJobFolder(*link)) {
                    qWarning().noquote() << QStringLiteral(
                        "ActiveJobsFolder::handleCardsWhoseFolderIsGone: could not save the "
                        "folder link for \"%1\" — %2")
                            .arg(link->folderName, linkRepository.lastErrorText());
                }
            }
            continue;
        }
        if (link->userKeepsCardWithoutFolder) {
            continue;
        }
        goneCardIds.append(jobApplicationId);
        someAreAlreadyWaiting = someAreAlreadyWaiting
                                || waitingCardIds.contains(jobApplicationId);
    }

    // The whole Active Jobs folder may have gone away since the reader listed
    // it. Then every job folder looks deleted. So it is checked again, after
    // the job folders were checked.
    if (!goneCardIds.isEmpty() && !JobFolderReader::canListFolder(folderPath())) {
        lookAgainWhenDone = true;
        return;
    }

    // Once the user has been asked about a card, only their answer takes it
    // off, even if so many folders come back that few are left.
    if (goneCardIds.count() > mostCardsRemovedWithoutAsking || someAreAlreadyWaiting) {
        setCardsWaitingForAnAnswer(goneCardIds);
        return;
    }
    setCardsWaitingForAnAnswer({});
    if (goneCardIds.isEmpty()) {
        return;
    }
    const QStringList cardNames = takeOffTheBoard(goneCardIds);
    cardsTakenOffThisLook = int(cardNames.count());
    if (!cardNames.isEmpty()) {
        emit cardsTakenOffTheBoard(cardNames);
    }
}

QStringList ActiveJobsFolder::takeOffTheBoard(const QList<qint64> &jobApplicationIds)
{
    // Kept from before the cards come off, because afterward the board does
    // not know them any more.
    QList<TargetedJob> cardsToRemove;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (jobApplicationIds.contains(targetedJob.campaign.jobApplicationId)) {
            cardsToRemove.append(targetedJob);
        }
    }

    // boardChanged is held until the end, so every screen reads the finished
    // result once.
    board.holdBoardChanged();
    const QList<qint64> removedIds = cardRemover.removeCampaigns(jobApplicationIds);
    QStringList cardNames;
    for (const TargetedJob &targetedJob : std::as_const(cardsToRemove)) {
        const qint64 jobApplicationId = targetedJob.campaign.jobApplicationId;
        if (!removedIds.contains(jobApplicationId)) {
            continue;
        }
        cardNames.append(cardNameFor(targetedJob));

        // Hidden in Discoveries, the same as pressing Remove there. The
        // repository logs a failure.
        postingRepository.markRemovedByUser(targetedJob.posting.jobPostingId);

        // The link is forgotten too. If the user puts the folder back, Job
        // Crush reads it as a new folder and the job returns to the board.
        for (qsizetype linkIndex = links.count() - 1; linkIndex >= 0; --linkIndex) {
            if (links.at(linkIndex).jobApplicationId != jobApplicationId) {
                continue;
            }
            if (!linkRepository.removeActiveJobFolder(links.at(linkIndex).activeJobFolderId)) {
                qWarning().noquote() << QStringLiteral(
                    "ActiveJobsFolder::takeOffTheBoard: could not forget the folder link for "
                    "\"%1\" — %2").arg(links.at(linkIndex).folderName,
                                        linkRepository.lastErrorText());
            }
            links.removeAt(linkIndex);
        }
    }
    board.releaseBoardChanged();
    return cardNames;
}

QStringList ActiveJobsFolder::cardsWaitingForAnAnswer() const
{
    QStringList cardNames;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (waitingCardIds.contains(targetedJob.campaign.jobApplicationId)) {
            cardNames.append(cardNameFor(targetedJob));
        }
    }
    return cardNames;
}

void ActiveJobsFolder::setCardsWaitingForAnAnswer(const QList<qint64> &jobApplicationIds)
{
    if (waitingCardIds == jobApplicationIds) {
        return;
    }
    waitingCardIds = jobApplicationIds;
    emit cardsWaitingForAnAnswerChanged();
}

void ActiveJobsFolder::forgetWaitingCardsThatLeftTheBoard()
{
    if (waitingCardIds.isEmpty()) {
        return;
    }
    QList<qint64> stillOnTheBoard;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (waitingCardIds.contains(targetedJob.campaign.jobApplicationId)) {
            stillOnTheBoard.append(targetedJob.campaign.jobApplicationId);
        }
    }
    if (stillOnTheBoard.count() != waitingCardIds.count()) {
        setCardsWaitingForAnAnswer(stillOnTheBoard);
    }
}

bool ActiveJobsFolder::takeCardsWithNoFolderOffTheBoard(QString &reasonText)
{
    if (isBusyWithFolders()) {
        reasonText = QStringLiteral("Job Crush is still working through your job folders. "
                                    "Press the button again in a moment.");
        return false;
    }

    // Time has passed since the question was asked. A folder that came back
    // keeps its card.
    QList<qint64> cardIdsToRemove;
    for (const qint64 jobApplicationId : std::as_const(waitingCardIds)) {
        const ActiveJobFolder *link = linkForCard(jobApplicationId);
        if (link && !jobFolderIsThere(*link)) {
            cardIdsToRemove.append(jobApplicationId);
        }
    }
    if (!JobFolderReader::canListFolder(folderPath())) {
        reasonText = QStringLiteral("Job Crush can't read your Active Jobs folder right now, so "
                                    "no cards were taken off. Check that the folder is there, "
                                    "then press the button again.");
        return false;
    }

    // The question is closed first. takeOffTheBoard changes the board, and
    // that must not ask it again.
    setCardsWaitingForAnAnswer({});
    const QStringList cardNames = takeOffTheBoard(cardIdsToRemove);
    if (cardNames.count() < cardIdsToRemove.count()) {
        reasonText = QStringLiteral("%1 of %2 cards came off the board. The rest did not. "
                                    "Restart Job Crush and it will ask again.")
                         .arg(cardNames.count()).arg(cardIdsToRemove.count());
    } else if (cardNames.isEmpty()) {
        reasonText = QStringLiteral("Those job folders are back, so their cards stayed on the "
                                    "board.");
    } else {
        reasonText = cardNames.count() == 1
            ? QStringLiteral("1 card is off the board.")
            : QStringLiteral("%1 cards are off the board.").arg(cardNames.count());
    }
    return true;
}

bool ActiveJobsFolder::keepCardsWithNoFolder(QString &reasonText)
{
    if (isBusyWithFolders()) {
        reasonText = QStringLiteral("Job Crush is still working through your job folders. "
                                    "Press the button again in a moment.");
        return false;
    }
    for (const qint64 jobApplicationId : std::as_const(waitingCardIds)) {
        ActiveJobFolder *link = linkForCard(jobApplicationId);
        if (!link) {
            continue;
        }
        link->userKeepsCardWithoutFolder = true;
        if (!linkRepository.updateActiveJobFolder(*link)) {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolder::keepCardsWithNoFolder: could not save the folder link for "
                "\"%1\" — %2").arg(link->folderName, linkRepository.lastErrorText());
        }
    }
    reasonText = QStringLiteral("The cards stay on the board without job folders.");
    setCardsWaitingForAnAnswer({});
    return true;
}

// --- Step 3: every card gets a job folder, a slice at a time ------------------

void ActiveJobsFolder::makeSomeJobFolders()
{
    const bool everyCardHandled = writeBoardChangesToFolders(millisecondsOfWorkPerSlice);
    setFolderWorkProgress(FolderWorkStep::MakingJobFolders, folderWorkStepWords,
                          qMax(0, cardsWithNoFolderAtStart - cardsWithNoJobFolder()),
                          cardsWithNoFolderAtStart);
    if (!everyCardHandled) {
        QTimer::singleShot(0, this, &ActiveJobsFolder::makeSomeJobFolders);
        return;
    }
    finishFolderWork();
}

int ActiveJobsFolder::cardsWithNoJobFolder() const
{
    int cardCount = 0;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (!linkForCard(targetedJob.campaign.jobApplicationId)) {
            ++cardCount;
        }
    }
    return cardCount;
}

void ActiveJobsFolder::finishFolderWork()
{
    watchThesePaths(pendingLook.pathsToWatch);

    problemSentences = problemsThisLook;

    // The folders with a problem, counted once each however many problems
    // they have. Each sentence starts with "folder name: ", so the name is the
    // text before the first ": ". Windows does not allow a colon in a folder
    // name, so the name itself never holds one.
    QStringList foldersWithAProblem;
    for (const QString &problemSentence : std::as_const(problemSentences)) {
        const QString folderName = problemSentence.section(QStringLiteral(": "), 0, 0);
        if (!foldersWithAProblem.contains(folderName)) {
            foldersWithAProblem.append(folderName);
        }
    }

    if (pendingLook.folderState == JobFolderLookResult::ActiveJobsFolderState::WasRead) {
        QStringList sentenceParts;
        sentenceParts.append(jobFoldersSeen == 1
                                 ? QStringLiteral("1 job folder.")
                                 : QStringLiteral("%1 job folders.").arg(jobFoldersSeen));
        if (jobsAddedThisLook > 0) {
            sentenceParts.append(QStringLiteral("%1 new on your board.").arg(jobsAddedThisLook));
        }
        if (jobsChangedThisLook > 0) {
            sentenceParts.append(QStringLiteral("%1 updated from their files.")
                                     .arg(jobsChangedThisLook));
        }
        if (cardsTakenOffThisLook > 0) {
            sentenceParts.append(cardsTakenOffThisLook == 1
                ? QStringLiteral("1 card came off your board because its folder was deleted.")
                : QStringLiteral("%1 cards came off your board because their folders were "
                                 "deleted.").arg(cardsTakenOffThisLook));
        }
        if (!waitingCardIds.isEmpty()) {
            sentenceParts.append(QStringLiteral("%1 folders are gone. Job Pipelines asks what "
                                                "to do with their cards.")
                                     .arg(waitingCardIds.count()));
        }
        if (questFilesWrittenAgainThisLook > 0) {
            sentenceParts.append(questFilesWrittenAgainThisLook == 1
                ? QStringLiteral("1 JobQuest.txt was missing, so Job Crush wrote it again "
                                 "from its card.")
                : QStringLiteral("%1 JobQuest.txt files were missing, so Job Crush wrote "
                                 "them again from their cards.")
                      .arg(questFilesWrittenAgainThisLook));
        }
        if (!foldersWithAProblem.isEmpty()) {
            sentenceParts.append(foldersWithAProblem.count() == 1
                                     ? QStringLiteral("1 needs a fix, shown below.")
                                     : QStringLiteral("%1 need a fix, shown below.")
                                           .arg(foldersWithAProblem.count()));
        }
        lastLookSentence = sentenceParts.join(QLatin1Char(' '));
    }

    const JobFolderImportOutcome importOutcome = pendingLook.importOutcome;
    pendingLook = JobFolderLookResult();

    setFolderWorkProgress(FolderWorkStep::Idle, QString(), 0, 0);
    emit folderStatusChanged();
    if (importOutcome.importWasAsked) {
        emit importFinished(importSentenceFor(importOutcome), importOutcome.jobsCopied);
    }
    emit folderWorkFinished();

    // A look was asked for while this one ran, or a file changed while it was
    // read. The one-second wait gives the other program time to finish.
    if (lookAgainWhenDone) {
        lookAgainWhenDone = false;
        waitForWritingToStop.start();
    }
}

void ActiveJobsFolder::watchThesePaths(const QStringList &pathsToWatch)
{
    // Only the difference is changed. A path that is watched now and still
    // wanted is left alone. Taking it off and putting it back would throw
    // away a change Windows reported a moment ago and Job Crush has not
    // handled yet.
    //
    // When a file is replaced, the watcher stops watching it on its own and
    // reports a change. That change starts a look, and the look puts the
    // file back on this list.
    const QStringList watchedNow = diskWatcher.directories() + diskWatcher.files();
    const QSet<QString> wantedPaths(pathsToWatch.cbegin(), pathsToWatch.cend());
    const QSet<QString> watchedPaths(watchedNow.cbegin(), watchedNow.cend());

    const QSet<QString> pathsToStopWatching = watchedPaths - wantedPaths;
    const QSet<QString> pathsToStartWatching = wantedPaths - watchedPaths;
    if (!pathsToStopWatching.isEmpty()) {
        diskWatcher.removePaths(QStringList(pathsToStopWatching.cbegin(),
                                            pathsToStopWatching.cend()));
    }
    if (!pathsToStartWatching.isEmpty()) {
        diskWatcher.addPaths(QStringList(pathsToStartWatching.cbegin(),
                                         pathsToStartWatching.cend()));
    }
}

void ActiveJobsFolder::followChangedFile(ActiveJobFolder &link, const JobQuest &quest,
                                         const QDateTime &fileChangedTimestamp,
                                         const QString &folderName)
{
    const qint64 jobApplicationId = link.jobApplicationId;

    TargetedJob card;
    bool cardFound = false;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId == jobApplicationId) {
            card = targetedJob;
            cardFound = true;
            break;
        }
    }

    // The user took this card off the board. The folder stays, and it is not
    // put back on the board: taking it off was a choice.
    if (!cardFound) {
        link.fileChangedTimestamp = fileChangedTimestamp;
        if (!linkRepository.updateActiveJobFolder(link)) {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolder::followChangedFile: could not save the folder link for "
                "\"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
        }
        return;
    }

    // The column. Only a word Job Crush knows moves the card; the problem
    // list already says what is wrong with any other.
    PipelineStage fileStage = PipelineStage::Saved;
    if (JobQuestFile::readStatus(quest.statusText, fileStage)
            && pipelineStageToStorageText(fileStage) != link.syncedStageText) {
        board.moveToStage(jobApplicationId, fileStage);
        link.syncedStageText = pipelineStageToStorageText(fileStage);
    }

    // The applied date. A file with no Applied on line has not said anything
    // about the date, so the card keeps the one it has.
    //
    // The move above may have just stamped the card with the date and time
    // right now. If the file names that same day, then the card keeps its
    // stamp. Writing the file's date over it would replace the real time with
    // noon. So the file's date is checked against the card as it is now.
    QDate cardAppliedDayNow;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId == jobApplicationId) {
            cardAppliedDayNow = appliedDayOf(targetedJob.campaign.appliedTimestamp);
            break;
        }
    }
    QDate fileAppliedDate;
    if (JobQuestFile::readAppliedOn(quest.appliedOnText, QDate::currentDate(),
                                    fileAppliedDate)
            && fileAppliedDate != appliedDayOf(link.syncedAppliedTimestamp)
            && fileAppliedDate != cardAppliedDayNow) {
        QString reasonText;
        if (board.setAppliedDate(jobApplicationId, fileAppliedDate, reasonText)) {
            link.syncedAppliedTimestamp = QDateTime(fileAppliedDate, QTime(appliedHourOfDay, 0));
        } else {
            reportProblem(folderName, QStringLiteral("Applied on: %1").arg(reasonText));
        }
    }

    // The days the job reached an interview and an offer.
    followStageDate(jobApplicationId, PipelineStage::Interview, quest.interviewedOnText,
                    link.syncedInterviewedTimestamp);
    followStageDate(jobApplicationId, PipelineStage::Offer, quest.offeredOnText,
                    link.syncedOfferedTimestamp);

    // The notes. Same rule: no Notes line means the file did not say, and
    // the user's notes on the card are kept. An outside AI that rewrites a
    // file and forgets the line must not wipe them out.
    if (!quest.notesText.isEmpty() && quest.notesText != link.syncedNotesText) {
        board.setNotesText(jobApplicationId, quest.notesText);
        link.syncedNotesText = quest.notesText;
    }

    // The facts about the job itself, when the file corrects them.
    JobPosting correctedPosting = card.posting;
    if (!quest.companyName.isEmpty()) {
        correctedPosting.companyName = quest.companyName;
    }
    if (!quest.positionTitle.isEmpty()) {
        correctedPosting.positionTitle = quest.positionTitle;
    }
    if (!quest.postingLink.isEmpty()) {
        correctedPosting.sourceUrl = quest.postingLink;
    }
    if (!quest.payText.isEmpty()) {
        correctedPosting.salaryText = quest.payText;
    }
    if (!quest.whereText.isEmpty()) {
        correctedPosting.locationText = quest.whereText;
        correctedPosting.isRemoteRole =
            quest.whereText.contains(QStringLiteral("remote"), Qt::CaseInsensitive);
    }
    if (correctedPosting.companyName != card.posting.companyName
            || correctedPosting.positionTitle != card.posting.positionTitle
            || correctedPosting.sourceUrl != card.posting.sourceUrl
            || correctedPosting.salaryText != card.posting.salaryText
            || correctedPosting.locationText != card.posting.locationText) {
        if (postingRepository.updateJobPostingDetails(correctedPosting)) {
            board.loadFromDatabase();
        } else {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolder::followChangedFile: could not save the corrected job "
                "from \"%1\" — %2").arg(folderName, postingRepository.lastErrorText());
        }
    }

    link.fileChangedTimestamp = fileChangedTimestamp;
    if (!linkRepository.updateActiveJobFolder(link)) {
        qWarning().noquote() << QStringLiteral(
            "ActiveJobsFolder::followChangedFile: could not save the folder link for "
            "\"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
    }
}

void ActiveJobsFolder::followStageDate(qint64 jobApplicationId, PipelineStage stageReached,
                                       const QString &dateText, QDateTime &syncedTimestamp)
{
    QDate fileDate;
    if (!JobQuestFile::readAppliedOn(dateText, QDate::currentDate(), fileDate)
            || fileDate == appliedDayOf(syncedTimestamp)) {
        return;
    }

    // The card may have been stamped with this same day a moment ago, when it
    // moved. Then it keeps its stamp, because the stamp holds the real time.
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        const QDateTime cardTimestamp = stageReached == PipelineStage::Offer
            ? targetedJob.campaign.offeredTimestamp
            : targetedJob.campaign.interviewedTimestamp;
        if (appliedDayOf(cardTimestamp) == fileDate) {
            return;
        }
        break;
    }
    if (board.setStageReachedDate(jobApplicationId, stageReached, fileDate)) {
        syncedTimestamp = QDateTime(fileDate, QTime(appliedHourOfDay, 0));
    }
}

bool ActiveJobsFolder::putNewFolderOnTheBoard(const QString &folderName,
                                              const JobQuest &quest,
                                              const QDateTime &fileChangedTimestamp)
{
    JobPosting postingFromFile;
    postingFromFile.companyName = quest.companyName;
    postingFromFile.positionTitle = quest.positionTitle;
    postingFromFile.sourceUrl = quest.postingLink;
    postingFromFile.salaryText = quest.payText;
    postingFromFile.locationText = quest.whereText;
    postingFromFile.isRemoteRole =
        quest.whereText.contains(QStringLiteral("remote"), Qt::CaseInsensitive);
    postingFromFile.postingSource = quest.foundOn;
    postingFromFile.scoutSource = scoutSourceFor(quest.questCreatedBy);
    postingFromFile.discoveredTimestamp = QDateTime::currentDateTime();

    // Job Crush may already know this job: a sweep found it, or the user
    // added it by hand. Then the folder joins the job Job Crush already has,
    // rather than putting the same job up twice.
    const DuplicateJobDetector duplicateDetector;
    qint64 jobPostingId = 0;
    for (const JobPosting &knownPosting : std::as_const(postingsForThisLook())) {
        if (duplicateDetector.sameJob(knownPosting, postingFromFile)) {
            jobPostingId = knownPosting.jobPostingId;
            break;
        }
    }

    const qint64 cardAlreadyOnBoard =
        jobPostingId != 0 ? board.jobApplicationIdForPosting(jobPostingId) : 0;
    if (cardAlreadyOnBoard != 0) {
        ActiveJobFolder *otherLink = linkForCard(cardAlreadyOnBoard);

        // The card's folder is not there any more, and this new folder holds
        // the same job. The user renamed the folder, or moved it out and back
        // in under a new name. The card follows the folder to its new name,
        // and the file is followed like any changed file.
        if (otherLink
                && !QDir(QDir(folderPath()).filePath(otherLink->folderName)).exists()) {
            otherLink->folderName = folderName;
            followChangedFile(*otherLink, quest, fileChangedTimestamp, folderName);
            return true;
        }

        if (otherLink) {
            reportProblem(folderName,
                          QStringLiteral("This is the same job as the folder \"%1\". Job "
                                         "Crush follows that one. Move anything you need "
                                         "into it, then delete this folder.")
                              .arg(otherLink->folderName));
            return false;
        }

        // Tie the folder to the card.
        //
        // A file with a Status line says what happened to this job, and it
        // wins. This is the case after the user points Job Crush at a moved
        // folder: the files were kept up to date while Job Crush could not
        // see them, and the cards are the stale side. Letting the card win
        // here once wrote old columns and short notes over 297 good files.
        //
        // A file with no Status line has not said where the job stands. A
        // folder imported from the older layout is like this: the import
        // does not guess a status. So then the card wins, and its lines are
        // written into the file. A card the user moved to Closed stays
        // Closed.
        //
        // Either way the file's other lines, such as the pay, are kept.
        PipelineStage stageInFile = PipelineStage::Saved;
        const bool fileNamesAColumn = JobQuestFile::readStatus(quest.statusText, stageInFile);

        ActiveJobFolder newLink;
        newLink.folderName = folderName;
        newLink.jobApplicationId = cardAlreadyOnBoard;
        // Start from the card as it is now. When the file names a column,
        // following the file below moves the card only where the file
        // differs from these.
        for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
            if (targetedJob.campaign.jobApplicationId == cardAlreadyOnBoard) {
                newLink.syncedStageText =
                    pipelineStageToStorageText(targetedJob.campaign.pipelineStage);
                newLink.syncedAppliedTimestamp = targetedJob.campaign.appliedTimestamp;
                newLink.syncedInterviewedTimestamp = targetedJob.campaign.interviewedTimestamp;
                newLink.syncedOfferedTimestamp = targetedJob.campaign.offeredTimestamp;
                newLink.syncedNotesText = targetedJob.campaign.notesText;
            }
        }
        if (!fileNamesAColumn) {
            // Left empty so the next write puts the card's lines into the file.
            newLink.syncedStageText.clear();
            newLink.fileChangedTimestamp = fileChangedTimestamp;
        }
        if (!linkRepository.insertActiveJobFolder(newLink)) {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolder::putNewFolderOnTheBoard: could not save the folder link "
                "for \"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
            return false;
        }
        links.append(newLink);
        if (fileNamesAColumn) {
            followChangedFile(links.last(), quest, fileChangedTimestamp, folderName);
        }
        return true;
    }

    if (jobPostingId == 0) {
        if (!postingRepository.insertJobPosting(postingFromFile)) {
            reportProblem(folderName,
                          QStringLiteral("Job Crush could not save this job: %1.")
                              .arg(postingRepository.lastErrorText()));
            return false;
        }
        jobPostingId = postingFromFile.jobPostingId;
        // Added to the list this look uses. Then a second folder for the same
        // job, later in the same look, finds this posting and is reported as
        // a copy instead of making a second card.
        postingsForThisLook().append(postingFromFile);
    }

    // The column the file names. With no Status line, a job with an applied
    // date was sent, and a job without one was not.
    PipelineStage stage = PipelineStage::Saved;
    QDate appliedDate;
    const bool fileHasAppliedDate = JobQuestFile::readAppliedOn(
        quest.appliedOnText, QDate::currentDate(), appliedDate);
    if (!JobQuestFile::readStatus(quest.statusText, stage)) {
        stage = fileHasAppliedDate ? PipelineStage::Applied : PipelineStage::Saved;
    }
    if (fileHasAppliedDate && appliedDate > QDate::currentDate()) {
        appliedDate = QDate(); // a future date is a typo; the problem list says so
    }
    // A job past Scouted was sent, so it has an applied date. When the file
    // gives none, the day the file was last changed is close enough, and the
    // user can fix it on the card. An Escaped job went away before it was
    // applied to, so it gets no date.
    if (stage != PipelineStage::Saved && stage != PipelineStage::Escaped
            && !appliedDate.isValid()) {
        appliedDate = fileChangedTimestamp.date();
    }
    const QDateTime appliedTimestamp = appliedDate.isValid()
        ? QDateTime(appliedDate, QTime(appliedHourOfDay, 0))
        : QDateTime();

    QString reasonText;
    const qint64 jobApplicationId = board.putOnBoardFromJobFolder(
        jobPostingId, stage, appliedTimestamp, quest.notesText, reasonText);
    if (jobApplicationId == 0) {
        reportProblem(folderName, reasonText);
        return false;
    }

    ActiveJobFolder newLink;
    newLink.folderName = folderName;
    newLink.jobApplicationId = jobApplicationId;
    newLink.fileChangedTimestamp = fileChangedTimestamp;
    newLink.syncedStageText = pipelineStageToStorageText(stage);
    newLink.syncedAppliedTimestamp = appliedTimestamp;
    newLink.syncedNotesText = quest.notesText;

    // The days the file gives for an interview and an offer replace the time
    // putOnBoardFromJobFolder stamped. If the file gives no day, then the
    // synced value stays empty, and the next write puts the card's stamp into
    // the file.
    followStageDate(jobApplicationId, PipelineStage::Interview, quest.interviewedOnText,
                    newLink.syncedInterviewedTimestamp);
    followStageDate(jobApplicationId, PipelineStage::Offer, quest.offeredOnText,
                    newLink.syncedOfferedTimestamp);

    // The file did not give the column or the applied date the card now
    // has. Leaving them out of the synced values makes the next write put
    // them into the file, so the two agree.
    if (appliedTimestamp.isValid() && !fileHasAppliedDate) {
        newLink.syncedAppliedTimestamp = QDateTime();
    }
    PipelineStage stageInFile = PipelineStage::Saved;
    if (!JobQuestFile::readStatus(quest.statusText, stageInFile)) {
        newLink.syncedStageText.clear();
    }

    if (!linkRepository.insertActiveJobFolder(newLink)) {
        qWarning().noquote() << QStringLiteral(
            "ActiveJobsFolder::putNewFolderOnTheBoard: could not save the folder link for "
            "\"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
        return false;
    }
    links.append(newLink);
    return true;
}

// --- Writing the folder -----------------------------------------------------

void ActiveJobsFolder::whenTheBoardChanges()
{
    forgetWaitingCardsThatLeftTheBoard();
    if (!hasStarted || isBusyWithFolders()) {
        return;
    }
    writeBoardChangesToFolders(-1);
}

bool ActiveJobsFolder::writeBoardChangesToFolders(qint64 timeLimitMilliseconds)
{
    if (!hasStarted) {
        return true;
    }
    if (!QDir(folderPath()).exists()) {
        return true;
    }

    QElapsedTimer writeTimer;
    writeTimer.start();

    bool madeAnyFolder = false;
    bool everyCardHandled = true;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        // The time is checked only after a card that needed work. Cards that
        // need nothing cost almost nothing, so each call gets further than
        // the one before, and the work always ends.
        ActiveJobFolder *link = linkForCard(targetedJob.campaign.jobApplicationId);
        if (!link) {
            makeJobFolderForCard(targetedJob);
            madeAnyFolder = true;
        } else {
            // A folder the user deleted is not made again. The card is not
            // taken off here. handleCardsWhoseFolderIsGone does that, after
            // a full look at the Active Jobs folder.
            const QDir jobFolder(QDir(folderPath()).filePath(link->folderName));
            if (!jobFolder.exists()) {
                continue;
            }

            const QString boardStageText =
                pipelineStageToStorageText(targetedJob.campaign.pipelineStage);
            const bool stageChanged = boardStageText != link->syncedStageText;
            const bool appliedChanged = appliedDayOf(targetedJob.campaign.appliedTimestamp)
                                        != appliedDayOf(link->syncedAppliedTimestamp);
            const bool interviewedChanged =
                appliedDayOf(targetedJob.campaign.interviewedTimestamp)
                != appliedDayOf(link->syncedInterviewedTimestamp);
            const bool offeredChanged = appliedDayOf(targetedJob.campaign.offeredTimestamp)
                                        != appliedDayOf(link->syncedOfferedTimestamp);
            const bool notesChanged = targetedJob.campaign.notesText != link->syncedNotesText;
            if (!stageChanged && !appliedChanged && !interviewedChanged && !offeredChanged
                    && !notesChanged) {
                continue;
            }

            const QString questFilePath = jobFolder.filePath(JobQuestFile::FileName);
            const bool questFileExists = QFileInfo::exists(questFilePath);
            bool fileWasRead = false;
            const QString existingText = questFileExists
                ? readWholeFile(questFilePath, fileWasRead)
                : QString();

            // The file is there but cannot be opened. Writing now would
            // replace every line in it with the few lines the board knows,
            // and lose the rest of what the user or an outside AI wrote. So
            // nothing is written. The synced values stay as they were, so the
            // next board change tries again.
            if (questFileExists && !fileWasRead) {
                qWarning().noquote() << QStringLiteral(
                    "ActiveJobsFolder::writeBoardChangesToFolders: could not read \"%1\", so "
                    "the card's change was not written into it").arg(questFilePath);
                continue;
            }

            // Did the file change since Job Crush last looked? Then an outside
            // AI has written something Job Crush has not read yet. The board's
            // change is newer, so the board's lines are written, and every
            // other line the AI wrote is kept and read on the next look.
            const bool fileChangedSinceLastLook =
                fileWasRead && link->fileChangedTimestamp != lastChangedTimeOf(questFilePath);

            // If the file is missing, then the whole file is written from the
            // card. Writing only the board's lines would leave a file with
            // no company and no title.
            const QString newText = questFileExists
                ? JobQuestFile::questTextWithBoardChanges(
                      existingText,
                      JobQuestFile::statusWordFor(targetedJob.campaign.pipelineStage),
                      JobQuestFile::appliedOnTextFor(targetedJob.campaign.appliedTimestamp),
                      JobQuestFile::appliedOnTextFor(targetedJob.campaign.interviewedTimestamp),
                      JobQuestFile::appliedOnTextFor(targetedJob.campaign.offeredTimestamp),
                      targetedJob.campaign.notesText)
                : JobQuestFile::questTextFor(questForCard(targetedJob));

            QDateTime fileChangedTimestamp;
            if (!writeQuestFile(link->folderName, newText, fileChangedTimestamp)) {
                continue;
            }
            link->syncedStageText = boardStageText;
            link->syncedAppliedTimestamp = targetedJob.campaign.appliedTimestamp;
            link->syncedInterviewedTimestamp = targetedJob.campaign.interviewedTimestamp;
            link->syncedOfferedTimestamp = targetedJob.campaign.offeredTimestamp;
            link->syncedNotesText = targetedJob.campaign.notesText;
            // An empty time never matches the file's time, so the next look
            // reads the file again and picks up the lines the outside AI wrote.
            link->fileChangedTimestamp =
                fileChangedSinceLastLook ? QDateTime() : fileChangedTimestamp;
            if (!linkRepository.updateActiveJobFolder(*link)) {
                qWarning().noquote() << QStringLiteral(
                    "ActiveJobsFolder::writeBoardChangesToFolders: could not save the folder "
                    "link for \"%1\" — %2").arg(link->folderName, linkRepository.lastErrorText());
            }
        }

        if (timeLimitMilliseconds >= 0 && writeTimer.elapsed() >= timeLimitMilliseconds) {
            everyCardHandled = false;
            break;
        }
    }

    // During the folder work, finishFolderWork tells the Settings page once
    // at the end.
    if (madeAnyFolder && !isBusyWithFolders()) {
        emit folderStatusChanged();
    }
    return everyCardHandled;
}

JobQuest ActiveJobsFolder::questForCard(const TargetedJob &targetedJob)
{
    JobQuest quest;
    quest.questCreatedBy = ScoutSourceText::displayNameFor(targetedJob.posting.scoutSource);
    quest.companyName = targetedJob.posting.companyName;
    quest.positionTitle = targetedJob.posting.positionTitle;
    quest.postingLink = targetedJob.posting.sourceUrl;
    quest.foundOn = targetedJob.posting.postingSource;
    quest.statusText = JobQuestFile::statusWordFor(targetedJob.campaign.pipelineStage);
    quest.appliedOnText = JobQuestFile::appliedOnTextFor(targetedJob.campaign.appliedTimestamp);
    quest.interviewedOnText =
        JobQuestFile::appliedOnTextFor(targetedJob.campaign.interviewedTimestamp);
    quest.offeredOnText = JobQuestFile::appliedOnTextFor(targetedJob.campaign.offeredTimestamp);
    quest.payText = targetedJob.posting.salaryText;
    quest.whereText = targetedJob.posting.locationText;
    quest.notesText = targetedJob.campaign.notesText;
    return quest;
}

bool ActiveJobsFolder::writeMissingQuestFileFromCard(const QString &folderName)
{
    ActiveJobFolder *link = linkForFolder(folderName);
    if (!link) {
        return false;
    }
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId != link->jobApplicationId) {
            continue;
        }
        QDateTime fileChangedTimestamp;
        if (!writeQuestFile(link->folderName, JobQuestFile::questTextFor(questForCard(targetedJob)),
                            fileChangedTimestamp)) {
            return false;
        }
        link->fileChangedTimestamp = fileChangedTimestamp;
        link->syncedStageText = pipelineStageToStorageText(targetedJob.campaign.pipelineStage);
        link->syncedAppliedTimestamp = targetedJob.campaign.appliedTimestamp;
        link->syncedInterviewedTimestamp = targetedJob.campaign.interviewedTimestamp;
        link->syncedOfferedTimestamp = targetedJob.campaign.offeredTimestamp;
        link->syncedNotesText = targetedJob.campaign.notesText;
        if (!linkRepository.updateActiveJobFolder(*link)) {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolder::writeMissingQuestFileFromCard: could not save the folder "
                "link for \"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
        }
        return true;
    }
    return false; // the card was taken off the board
}

void ActiveJobsFolder::makeJobFolderForCard(const TargetedJob &targetedJob)
{
    const QString folderName = uniqueFolderNameFor(
        targetedJob.posting.companyName + QStringLiteral(" - ")
        + targetedJob.posting.positionTitle);
    if (!QDir(folderPath()).mkpath(folderName)) {
        qWarning().noquote() << QStringLiteral(
            "ActiveJobsFolder::makeJobFolderForCard: could not make the job folder \"%1\" "
            "— mkpath failed in \"%2\"").arg(folderName, folderPath());
        return;
    }

    QDateTime fileChangedTimestamp;
    if (!writeQuestFile(folderName, JobQuestFile::questTextFor(questForCard(targetedJob)),
                        fileChangedTimestamp)) {
        return;
    }

    ActiveJobFolder newLink;
    newLink.folderName = folderName;
    newLink.jobApplicationId = targetedJob.campaign.jobApplicationId;
    newLink.fileChangedTimestamp = fileChangedTimestamp;
    newLink.syncedStageText = pipelineStageToStorageText(targetedJob.campaign.pipelineStage);
    newLink.syncedAppliedTimestamp = targetedJob.campaign.appliedTimestamp;
    newLink.syncedInterviewedTimestamp = targetedJob.campaign.interviewedTimestamp;
    newLink.syncedOfferedTimestamp = targetedJob.campaign.offeredTimestamp;
    newLink.syncedNotesText = targetedJob.campaign.notesText;
    if (!linkRepository.insertActiveJobFolder(newLink)) {
        qWarning().noquote() << QStringLiteral(
            "ActiveJobsFolder::makeJobFolderForCard: could not save the folder link for "
            "\"%1\" — %2").arg(folderName, linkRepository.lastErrorText());
        return;
    }
    links.append(newLink);
    ++jobFoldersSeen;
}

bool ActiveJobsFolder::writeQuestFile(const QString &folderName, const QString &fileText,
                                      QDateTime &fileChangedTimestamp)
{
    return JobFolderReader::writeQuestFile(QDir(folderPath()).filePath(folderName), fileText,
                                           fileChangedTimestamp);
}

// --- Importing --------------------------------------------------------------

bool ActiveJobsFolder::importJobFolders(const QString &chosenFolderPath, QString &reasonText)
{
    if (!hasStarted) {
        reasonText = QStringLiteral("Job Crush is still starting up. Try again in a moment.");
        return false;
    }
    if (isBusyWithFolders()) {
        reasonText = QStringLiteral("Job Crush is still working through your job "
                                    "folders. Wait for the bar to finish, then import "
                                    "again.");
        return false;
    }
    const QDir chosenFolder(QDir::cleanPath(chosenFolderPath));
    if (!chosenFolder.exists()) {
        reasonText = QStringLiteral("That folder is not there any more. Pick it again.");
        return false;
    }
    const QString activeJobsPath = QDir(folderPath()).absolutePath();
    if (chosenFolder.absolutePath().startsWith(activeJobsPath, Qt::CaseInsensitive)) {
        reasonText = QStringLiteral("That folder is already inside your Active Jobs "
                                    "folder, so Job Crush is reading it already.");
        return false;
    }

    startFolderWork(chosenFolder.absolutePath());
    reasonText = QStringLiteral("Job Crush is copying the job folders in now. The bar "
                                "above shows how far along it is.");
    return true;
}

QString ActiveJobsFolder::importSentenceFor(const JobFolderImportOutcome &importOutcome)
{
    if (!importOutcome.refusalSentence.isEmpty()) {
        return importOutcome.refusalSentence;
    }
    QStringList sentenceParts;
    sentenceParts.append(importOutcome.jobsCopied == 1
                             ? QStringLiteral("Brought in 1 job.")
                             : QStringLiteral("Brought in %1 jobs.").arg(importOutcome.jobsCopied));
    if (importOutcome.jobsAlreadyThere > 0) {
        sentenceParts.append(QStringLiteral("%1 were already in your Active Jobs folder, "
                                            "so they were left alone.")
                                 .arg(importOutcome.jobsAlreadyThere));
    }
    if (!importOutcome.jobsThatFailed.isEmpty()) {
        sentenceParts.append(QStringLiteral("%1 could not be brought in: %2")
                                 .arg(importOutcome.jobsThatFailed.count())
                                 .arg(importOutcome.jobsThatFailed.join(QStringLiteral(" "))));
    }
    sentenceParts.append(QStringLiteral("The original folders were not changed."));
    return sentenceParts.join(QLatin1Char(' '));
}

QList<JobPosting> &ActiveJobsFolder::postingsForThisLook()
{
    if (!postingsLoadedThisLook) {
        postingsKnownThisLook = postingRepository.loadAllJobPostings();
        postingsLoadedThisLook = true;
    }
    return postingsKnownThisLook;
}

// --- Small helpers ----------------------------------------------------------

QString ActiveJobsFolder::uniqueFolderNameFor(const QString &wantedName) const
{
    const QString cleanName = JobFolderReader::folderNameWindowsAccepts(wantedName);
    const QDir activeJobsFolder(folderPath());
    if (!activeJobsFolder.exists(cleanName)) {
        return cleanName;
    }
    // The name is taken. Try "Name (2)", "Name (3)" and so on until one is
    // free. The folder holds a finite number of names, so this always ends.
    for (int copyNumber = 2;; ++copyNumber) {
        const QString numberedName = QStringLiteral("%1 (%2)").arg(cleanName).arg(copyNumber);
        if (!activeJobsFolder.exists(numberedName)) {
            return numberedName;
        }
    }
}

ActiveJobFolder *ActiveJobsFolder::linkForFolder(const QString &folderName)
{
    for (ActiveJobFolder &link : links) {
        if (link.folderName.compare(folderName, Qt::CaseInsensitive) == 0) {
            return &link;
        }
    }
    return nullptr;
}

ActiveJobFolder *ActiveJobsFolder::linkForCard(qint64 jobApplicationId)
{
    for (ActiveJobFolder &link : links) {
        if (link.jobApplicationId == jobApplicationId) {
            return &link;
        }
    }
    return nullptr;
}

const ActiveJobFolder *ActiveJobsFolder::linkForCard(qint64 jobApplicationId) const
{
    for (const ActiveJobFolder &link : links) {
        if (link.jobApplicationId == jobApplicationId) {
            return &link;
        }
    }
    return nullptr;
}

void ActiveJobsFolder::reportProblem(const QString &folderName, const QString &problemSentence)
{
    problemsThisLook.append(QStringLiteral("%1: %2").arg(folderName, problemSentence));
}
