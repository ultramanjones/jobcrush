#include <QtTest>

#include <QDir>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QTimer>
#include <QFile>
#include <QTemporaryDir>

#include "IsolatedTestSettings.h"
#include "model/ActiveJobFolderRepository.h"
#include "model/JobApplicationRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/JobPostingRepository.h"
#include "model/PostingSourceRepository.h"
#include "logic/activejobs/ActiveJobsFolder.h"
#include "logic/activejobs/JobQuestFile.h"
#include "logic/aiapps/AiAppRequests.h"
#include "logic/aiapps/AiAppTools.h"
#include "logic/pipelines/CampaignRemover.h"
#include "logic/pipelines/JobPipelines.h"

namespace {

// Writes UTF-8 text to a file, making its folders first. Fails the test if
// the file cannot be opened.
void writeTextFile(const QString &filePath, const QString &fileText)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(fileText.toUtf8());
}

// Reads a file as UTF-8 text. A missing file reads as empty text, so a test
// can check that a file was not written.
QString readTextFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

// Moves a file's last-changed time on, so a test never depends on two writes
// landing in different milliseconds.
void markChangedLater(const QString &filePath, int secondsLater)
{
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(secondsLater),
                             QFileDevice::FileModificationTime));
}

} // namespace

// Tests for ActiveJobsFolder: keeping the board and the Active Jobs folder
// the same, in both directions. Runs on a temporary folder with its own
// database file in it, so nothing on the real computer is touched.
class ActiveJobsFolderTest : public QObject {
    Q_OBJECT

private:
    QTemporaryDir settingsFolder;
    QTemporaryDir workFolder;
    QString activeJobsPath;

    std::unique_ptr<JobCrushDatabase> database;
    std::unique_ptr<JobPostingRepository> postingRepository;
    std::unique_ptr<PostingSourceRepository> postingSourceRepository;
    std::unique_ptr<JobApplicationRepository> applicationRepository;
    std::unique_ptr<ActiveJobFolderRepository> linkRepository;
    std::unique_ptr<JobPipelines> board;
    std::unique_ptr<CampaignRemover> campaignRemover;
    std::unique_ptr<ActiveJobsFolder> activeJobs;

    // The path of the JobQuest.txt file inside one job folder.
    QString questPath(const QString &folderName) const
    {
        return QDir(QDir(activeJobsPath).filePath(folderName)).filePath(QStringLiteral("JobQuest.txt"));
    }

    // The folder work runs on a background thread and in slices on the event
    // loop. These wait until it is done, so each test checks a finished look.
    void waitForFolderWork()
    {
        QTRY_VERIFY_WITH_TIMEOUT(!activeJobs->isBusyWithFolders(), 30000);
    }

    // Builds ActiveJobsFolder. Calling it a second time is like closing Job
    // Crush and opening it again: the same database, the same folder.
    void makeActiveJobs()
    {
        activeJobs = std::make_unique<ActiveJobsFolder>(*board, *postingRepository,
                                                        *linkRepository, *campaignRemover);
        activeJobs->loadFromSettings();
    }

    // Writes this many job folders: "Company 0 - Qt Dev" and so on.
    void writeJobFolders(int folderCount)
    {
        for (int jobNumber = 0; jobNumber < folderCount; ++jobNumber) {
            writeTextFile(questPath(QStringLiteral("Company %1 - Qt Dev").arg(jobNumber)),
                          QStringLiteral("Company: Company %1\nTitle: Qt Dev\nStatus: Scouted\n")
                              .arg(jobNumber));
        }
    }

    // Deletes the first folderCount folders writeJobFolders made.
    void deleteJobFolders(int folderCount)
    {
        for (int jobNumber = 0; jobNumber < folderCount; ++jobNumber) {
            QVERIFY(QDir(QDir(activeJobsPath).filePath(
                             QStringLiteral("Company %1 - Qt Dev").arg(jobNumber)))
                        .removeRecursively());
        }
    }

    int jobFoldersOnDisk() const
    {
        return int(QDir(activeJobsPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).count());
    }

    void startAndWait()
    {
        activeJobs->startKeepingTheBoardAndFolderTheSame();
        waitForFolderWork();
    }

    void lookAndWait()
    {
        activeJobs->lookAtEveryJobFolder();
        waitForFolderWork();
    }

    // Starts an import and waits for importFinished. Returns true when at
    // least one job folder was brought in. reasonText gets the sentence the
    // user would read.
    bool importAndWait(const QString &importPath, QString &reasonText)
    {
        QSignalSpy importSpy(activeJobs.get(), &ActiveJobsFolder::importFinished);
        if (!activeJobs->importJobFolders(importPath, reasonText)) {
            return false;
        }
        if (!importSpy.wait(30000)) {
            reasonText = QStringLiteral("importFinished never came");
            return false;
        }
        waitForFolderWork();
        reasonText = importSpy.first().at(0).toString();
        return importSpy.first().at(1).toInt() > 0;
    }

    // The one card on the board. Most tests put exactly one job on it. Any
    // other count is logged and returns an empty card, so the checks that
    // follow fail with a clear reason.
    TargetedJob onlyCard() const
    {
        const QList<TargetedJob> cards = board->everyTargetedJob();
        if (cards.count() != 1) {
            qWarning().noquote() << QStringLiteral(
                "ActiveJobsFolderTest::onlyCard: expected one card on the board — found %1")
                    .arg(cards.count());
            return TargetedJob{};
        }
        return cards.first();
    }

private slots:
    void initTestCase()
    {
        useIsolatedTestSettings(settingsFolder);
    }

    void init()
    {
        // A fresh folder and a fresh database for every test.
        activeJobsPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Active Jobs %1").arg(QDateTime::currentMSecsSinceEpoch()));
        QSettings().setValue(QStringLiteral("activeJobs/folderPath"), activeJobsPath);

        // Tear down in reverse order of building, then let go of the
        // connection name so the next database can use it.
        activeJobs.reset();
        campaignRemover.reset();
        board.reset();
        linkRepository.reset();
        applicationRepository.reset();
        postingSourceRepository.reset();
        postingRepository.reset();
        database.reset();
        QSqlDatabase::removeDatabase(QStringLiteral("jobCrushPrimaryConnection"));

        database = std::make_unique<JobCrushDatabase>();
        // A database file in the temporary folder. ":memory:" cannot be
        // used: Qt reads a leading colon as one of its own resource paths.
        QVERIFY2(database->openAtFilePath(QDir(workFolder.path()).filePath(
                     QStringLiteral("jobcrush-%1.sqlite").arg(QDateTime::currentMSecsSinceEpoch()))),
                 qPrintable(database->lastErrorText()));
        postingRepository = std::make_unique<JobPostingRepository>(*database);
        postingSourceRepository = std::make_unique<PostingSourceRepository>(*database);
        applicationRepository = std::make_unique<JobApplicationRepository>(*database);
        linkRepository = std::make_unique<ActiveJobFolderRepository>(*database);
        board = std::make_unique<JobPipelines>(*applicationRepository, *postingRepository,
                                               *postingSourceRepository);
        board->loadFromDatabase();
        campaignRemover = std::make_unique<CampaignRemover>(*applicationRepository, *board);
        makeActiveJobs();
    }

    void aNewFolderPutsAJobOnTheBoard()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")), QStringLiteral(
            "Quest created by: ChatGPT\nCompany: Acme\nTitle: Qt Dev\n"
            "Found on: FlexJobs\nStatus: Applied\nApplied on: 10/1/2026\n"
            "Where: Remote\nNotes: Jane is the recruiter\n"));
        startAndWait();

        const TargetedJob card = onlyCard();
        QCOMPARE(card.posting.companyName, QStringLiteral("Acme"));
        QCOMPARE(card.posting.scoutSource, QStringLiteral("ChatGPT"));
        QCOMPARE(card.posting.postingSource, QStringLiteral("FlexJobs"));
        QVERIFY(card.posting.isRemoteRole);
        QCOMPARE(card.campaign.pipelineStage, PipelineStage::Applied);
        QCOMPARE(card.campaign.appliedTimestamp.date(), QDate(2026, 10, 1));
        QCOMPARE(card.campaign.notesText, QStringLiteral("Jane is the recruiter"));
        QVERIFY(activeJobs->folderProblemSentences().isEmpty());
        QCOMPARE(activeJobs->jobFolderCount(), 1);
        QVERIFY(!activeJobs->jobFolderPathForCard(card.campaign.jobApplicationId).isEmpty());
    }

    void aChangedFileMovesTheCard()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Applied\nApplied on: 10/1/2026\n"));
        startAndWait();
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Applied);

        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Developer\nStatus: Interview\n"
            "Applied on: 10/1/2026\nNotes: Call on Monday\n"));
        markChangedLater(filePath, 5);
        lookAndWait();

        const TargetedJob card = onlyCard();
        QCOMPARE(card.campaign.pipelineStage, PipelineStage::Interview);
        QCOMPARE(card.campaign.notesText, QStringLiteral("Call on Monday"));
        QCOMPARE(card.posting.positionTitle, QStringLiteral("Qt Developer"));
    }

    void movingACardChangesItsFile()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nRecruiter: Jane\nStatus: Applied\n"
            "Applied on: 10/1/2026\n"));
        startAndWait();

        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(board->moveToStage(cardId, PipelineStage::Closed));
        QVERIFY(board->setNotesText(cardId, QStringLiteral("They said no")));

        const QString fileText = readTextFile(filePath);
        QVERIFY2(fileText.contains(QStringLiteral("Status: Closed")), qPrintable(fileText));
        QVERIFY(fileText.contains(QStringLiteral("Notes: They said no")));
        QVERIFY(fileText.contains(QStringLiteral("Recruiter: Jane")));
        QVERIFY(fileText.contains(QStringLiteral("Applied on: 10/01/2026")));

        // Job Crush reading its own write must not change anything.
        lookAndWait();
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);
    }

    void anAiChangingTheStatusToAppliedStampsTheDateAndTime()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Crushed\n"));
        startAndWait();
        QVERIFY(!onlyCard().campaign.appliedTimestamp.isValid());

        // The outside AI moves the job to Applied and gives no date.
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Applied\n"));
        markChangedLater(filePath, 5);
        const QDateTime beforeTheLook = QDateTime::currentDateTime().addSecs(-1);
        lookAndWait();

        const QDateTime stamped = onlyCard().campaign.appliedTimestamp;
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Applied);
        QVERIFY(stamped.isValid());
        QVERIFY(stamped >= beforeTheLook);

        // The file gets the date and the time written back into it.
        const QString fileText = readTextFile(filePath);
        QVERIFY2(fileText.contains(QStringLiteral("Applied on: %1")
                                       .arg(JobQuestFile::appliedOnTextFor(stamped))),
                 qPrintable(fileText));
    }

    void anAiWritingTodaysDateKeepsTheStampedTime()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Crushed\n"));
        startAndWait();

        // The AI writes Applied and today's date, with no time.
        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Applied\nApplied on: %1\n")
                .arg(JobQuestFile::appliedOnTextFor(QDate::currentDate())));
        markChangedLater(filePath, 5);
        lookAndWait();

        // The move stamped the time. The file's date is the same day, so it
        // must not replace that time with noon.
        const QDateTime stamped = onlyCard().campaign.appliedTimestamp;
        QCOMPARE(stamped.date(), QDate::currentDate());
        QVERIFY(qAbs(stamped.secsTo(QDateTime::currentDateTime())) < 60);
    }

    void statusEscapedMovesTheCardWithNoAppliedDate()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Crushed\n"));
        startAndWait();

        // The outside AI changes one line: Status: Escaped.
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Escaped\n"));
        markChangedLater(filePath, 5);
        lookAndWait();

        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Escaped);
        QVERIFY(!onlyCard().campaign.appliedTimestamp.isValid());
        // Escaped jobs are not open, so Staging and the still-listed check skip them.
        QVERIFY(board->everyOpenTargetedJob().isEmpty());
    }

    void closeFromDiscoveriesKeepsARecordOnTheBoard()
    {
        JobPosting posting;
        posting.companyName = QStringLiteral("Golf");
        posting.positionTitle = QStringLiteral("Qt Dev");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        QVERIFY(postingRepository->insertJobPosting(posting));

        // Not on the board yet: a card is made straight in Closed, with no date.
        QString reasonText;
        QVERIFY2(board->closeJobPosting(posting.jobPostingId, reasonText),
                 qPrintable(reasonText));
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);
        QVERIFY(!onlyCard().campaign.appliedTimestamp.isValid());

        // Closing it again changes nothing and says so.
        QVERIFY(!board->closeJobPosting(posting.jobPostingId, reasonText));
        QCOMPARE(board->everyTargetedJob().count(), 1);

        // A card already on the board moves to Closed and keeps its date.
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));
        const QDateTime appliedTimestamp = onlyCard().campaign.appliedTimestamp;
        QVERIFY(board->closeJobPosting(posting.jobPostingId, reasonText));
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);
        QCOMPARE(onlyCard().campaign.appliedTimestamp, appliedTimestamp);
    }

    void aCardScoutedInJobCrushGetsAFolder()
    {
        startAndWait();

        JobPosting posting;
        posting.companyName = QStringLiteral("Beta Corp");
        posting.positionTitle = QStringLiteral("QML Engineer");
        posting.postingSource = QStringLiteral("greenhouse");
        posting.scoutSource = QStringLiteral("scout");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        QVERIFY(postingRepository->insertJobPosting(posting));
        QString reasonText;
        QVERIFY(board->crushJobPosting(posting.jobPostingId, reasonText));

        const QString fileText = readTextFile(questPath(QStringLiteral("Beta Corp - QML Engineer")));
        QVERIFY2(fileText.contains(QStringLiteral("Quest created by: Job Crush")),
                 qPrintable(fileText));
        QVERIFY(fileText.contains(QStringLiteral("Status: Scouted")));
    }

    void aBrokenFileIsReportedAndNotPutOnTheBoard()
    {
        writeTextFile(questPath(QStringLiteral("Mystery")), QStringLiteral("Company: Acme\n"));
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 0);
        QCOMPARE(activeJobs->folderProblemSentences().count(), 1);
        QVERIFY(activeJobs->folderProblemSentences().first().startsWith(QStringLiteral("Mystery: ")));
    }

    void aDeletedFolderIsNotMadeAgain()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\n"));
        startAndWait();
        const qint64 cardId = onlyCard().campaign.jobApplicationId;

        QVERIFY(QDir(QFileInfo(filePath).absolutePath()).removeRecursively());
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));
        QVERIFY(!QFile::exists(filePath));
        QCOMPARE(QDir(activeJobsPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).count(), 0);
    }

    // --- Interviewed on and Offered on -------------------------------------

    void interviewAndOfferDatesStayWhenTheCardCloses()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Scouted\n"));
        startAndWait();
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(!onlyCard().campaign.interviewedTimestamp.isValid());

        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));
        QVERIFY(!onlyCard().campaign.interviewedTimestamp.isValid());
        QVERIFY(board->moveToStage(cardId, PipelineStage::Interview));
        QVERIFY(onlyCard().campaign.interviewedTimestamp.isValid());
        QVERIFY(!onlyCard().campaign.offeredTimestamp.isValid());
        QVERIFY(board->moveToStage(cardId, PipelineStage::Offer));
        QVERIFY(board->moveToStage(cardId, PipelineStage::Closed));

        QVERIFY(onlyCard().campaign.appliedTimestamp.isValid());
        QVERIFY(onlyCard().campaign.interviewedTimestamp.isValid());
        QVERIFY(onlyCard().campaign.offeredTimestamp.isValid());
        const QString fileText = readTextFile(filePath);
        QVERIFY2(fileText.contains(QStringLiteral("Interviewed on: ")), qPrintable(fileText));
        QVERIFY2(fileText.contains(QStringLiteral("Offered on: ")), qPrintable(fileText));
    }

    void aCardDroppedInInterviewingByMistakeLosesTheDate()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Applied\nApplied on: 10/1/2026\n"));
        startAndWait();
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(board->moveToStage(cardId, PipelineStage::Interview));
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));
        QVERIFY(!onlyCard().campaign.interviewedTimestamp.isValid());
        QVERIFY(!readTextFile(filePath).contains(QStringLiteral("Interviewed on")));

        // An interview from another day is not a mistake. It stays.
        QVERIFY(board->setStageReachedDate(cardId, PipelineStage::Interview, QDate(2026, 10, 9)));
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));
        QCOMPARE(onlyCard().campaign.interviewedTimestamp.date(), QDate(2026, 10, 9));
    }

    void anAiAddingAnInterviewDateToAClosedJobReachesTheCard()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        const QString closedText = QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Closed\nApplied on: 10/1/2026\n");
        writeTextFile(filePath, closedText);
        startAndWait();
        QVERIFY(!onlyCard().campaign.interviewedTimestamp.isValid());

        writeTextFile(filePath, closedText + QStringLiteral("Interviewed on: 10/9/2026\n"));
        markChangedLater(filePath, 5);
        lookAndWait();
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);
        QCOMPARE(onlyCard().campaign.interviewedTimestamp.date(), QDate(2026, 10, 9));

        // Dropping the line later does not wipe the date.
        writeTextFile(filePath, closedText);
        markChangedLater(filePath, 10);
        lookAndWait();
        QCOMPARE(onlyCard().campaign.interviewedTimestamp.date(), QDate(2026, 10, 9));
    }

    void aNewFolderKeepsItsInterviewDate()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")), QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Interviewing\nApplied on: 10/1/2026\n"
            "Interviewed on: 10/9/2026\n"));
        startAndWait();
        QCOMPARE(onlyCard().campaign.interviewedTimestamp.date(), QDate(2026, 10, 9));
        QVERIFY(activeJobs->folderProblemSentences().isEmpty());
    }

    void anEscapedFolderGetsNoAppliedDate()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")),
                      QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Escaped\n"));
        startAndWait();
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Escaped);
        QVERIFY(!onlyCard().campaign.appliedTimestamp.isValid());
    }

    // --- A deleted folder takes its card off the board ---------------------

    void aDeletedFolderTakesItsCardOffTheBoard()
    {
        writeJobFolders(3);
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 3);

        QSignalSpy takenOffSpy(activeJobs.get(), &ActiveJobsFolder::cardsTakenOffTheBoard);
        deleteJobFolders(1);
        lookAndWait();

        // The card is gone, not in Closed. The other two stay.
        QCOMPARE(board->everyTargetedJob().count(), 2);
        for (const TargetedJob &card : board->everyTargetedJob()) {
            QVERIFY(card.posting.companyName != QStringLiteral("Company 0"));
            QCOMPARE(card.campaign.pipelineStage, PipelineStage::Saved);
        }
        QCOMPARE(takenOffSpy.count(), 1);
        QCOMPARE(takenOffSpy.first().at(0).toStringList(),
                 QStringList { QStringLiteral("Company 0 - Qt Dev") });
        QVERIFY(activeJobs->cardsWaitingForAnAnswer().isEmpty());

        // The job is hidden in Discoveries, and the folder is not made again.
        QCOMPARE(postingRepository->loadRemovedJobPostings().count(), 1);
        lookAndWait();
        QCOMPARE(jobFoldersOnDisk(), 2);
    }

    void aFolderDeletedWhileJobCrushIsOpenIsNoticed()
    {
        // No look is asked for here. The disk watcher has to see the change.
        writeJobFolders(2);
        startAndWait();
        deleteJobFolders(1);
        QTRY_COMPARE_WITH_TIMEOUT(board->everyTargetedJob().count(), 1, 10000);
    }

    void aFolderDeletedWhileJobCrushWasClosedTakesItsCardOff()
    {
        writeJobFolders(2);
        startAndWait();
        activeJobs.reset();
        deleteJobFolders(1);
        makeActiveJobs();
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(jobFoldersOnDisk(), 1);
    }

    void aFolderPutBackBringsItsJobBack()
    {
        writeJobFolders(1);
        startAndWait();
        const QString folderPath = QDir(activeJobsPath).filePath(QStringLiteral("Company 0 - Qt Dev"));
        const QString heldPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Held %1").arg(QDateTime::currentMSecsSinceEpoch()));
        QVERIFY(QDir().rename(folderPath, heldPath));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 0);

        // The same folder with the same file time, as the Recycle Bin gives back.
        QVERIFY(QDir().rename(heldPath, folderPath));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 1);
    }

    void aMissingActiveJobsFolderRemovesNothing()
    {
        writeJobFolders(3);
        startAndWait();

        const QString movedPath = activeJobsPath + QStringLiteral(" moved");
        QVERIFY(QDir().rename(activeJobsPath, movedPath));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 3);
        QVERIFY(activeJobs->cardsWaitingForAnAnswer().isEmpty());
        QVERIFY2(activeJobs->lastLookText().contains(QStringLiteral("is missing")),
                 qPrintable(activeJobs->lastLookText()));
        // An empty new folder would make every job look deleted.
        QVERIFY(!QDir(activeJobsPath).exists());

        // The same after Job Crush is closed and opened again.
        makeActiveJobs();
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 3);
        QVERIFY(!QDir(activeJobsPath).exists());

        // The folder comes back, and everything is as it was.
        QVERIFY(QDir().rename(movedPath, activeJobsPath));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 3);
        QCOMPARE(jobFoldersOnDisk(), 3);
    }

    void anActiveJobsFolderThatCannotBeReadRemovesNothing()
    {
        // A plain file where the folder should be. It is there, and it cannot
        // be listed. This works the same on Windows and Linux.
        const QString filePath = QDir(workFolder.path()).filePath(
            QStringLiteral("not a folder %1").arg(QDateTime::currentMSecsSinceEpoch()));
        writeTextFile(filePath, QStringLiteral("x"));
        QVERIFY(!JobFolderReader::canListFolder(filePath));
        QVERIFY(JobFolderReader::canListFolder(workFolder.path()));

        writeJobFolders(2);
        startAndWait();
        QVERIFY(QDir(activeJobsPath).removeRecursively());
        writeTextFile(activeJobsPath, QStringLiteral("x"));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 2);
        QVERIFY(activeJobs->cardsWaitingForAnAnswer().isEmpty());
    }

    void manyDeletedFoldersAskFirstAndYesTakesThemOff()
    {
        const int deletedCount = ActiveJobsFolder::mostCardsRemovedWithoutAsking + 1;
        writeJobFolders(deletedCount + 2);
        startAndWait();
        deleteJobFolders(deletedCount);
        lookAndWait();

        // Nothing comes off until the user answers.
        QCOMPARE(board->everyTargetedJob().count(), deletedCount + 2);
        QCOMPARE(activeJobs->cardsWaitingForAnAnswer().count(), deletedCount);

        // One folder comes back before the answer. Its card stays, and the
        // rest still wait, although few enough are left to remove unasked.
        writeTextFile(questPath(QStringLiteral("Company 0 - Qt Dev")),
                      QStringLiteral("Company: Company 0\nTitle: Qt Dev\nStatus: Scouted\n"));
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), deletedCount + 2);
        QCOMPARE(activeJobs->cardsWaitingForAnAnswer().count(), deletedCount - 1);

        QString reasonText;
        QVERIFY2(activeJobs->takeCardsWithNoFolderOffTheBoard(reasonText), qPrintable(reasonText));
        QCOMPARE(board->everyTargetedJob().count(), 3);
        QVERIFY(activeJobs->cardsWaitingForAnAnswer().isEmpty());
        lookAndWait();
        QCOMPARE(jobFoldersOnDisk(), 3);
    }

    void manyDeletedFoldersAskFirstAndNoKeepsTheCards()
    {
        const int deletedCount = ActiveJobsFolder::mostCardsRemovedWithoutAsking + 1;
        writeJobFolders(deletedCount);
        startAndWait();
        deleteJobFolders(deletedCount);
        lookAndWait();
        QCOMPARE(activeJobs->cardsWaitingForAnAnswer().count(), deletedCount);

        QString reasonText;
        QVERIFY(activeJobs->keepCardsWithNoFolder(reasonText));
        QCOMPARE(board->everyTargetedJob().count(), deletedCount);

        // It does not ask again, even after a restart, and makes no folders.
        makeActiveJobs();
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), deletedCount);
        QVERIFY(activeJobs->cardsWaitingForAnAnswer().isEmpty());
        QCOMPARE(jobFoldersOnDisk(), 0);
    }

    void theQuestionIsNotAnsweredWhileTheFolderIsMissing()
    {
        const int deletedCount = ActiveJobsFolder::mostCardsRemovedWithoutAsking + 1;
        writeJobFolders(deletedCount);
        startAndWait();
        deleteJobFolders(deletedCount);
        lookAndWait();
        QVERIFY(QDir().rmdir(activeJobsPath));

        QString reasonText;
        QVERIFY(!activeJobs->takeCardsWithNoFolderOffTheBoard(reasonText));
        QCOMPARE(board->everyTargetedJob().count(), deletedCount);
        QCOMPARE(activeJobs->cardsWaitingForAnAnswer().count(), deletedCount);
    }

    void importReadsTheOlderLayoutAndLeavesTheOriginalAlone()
    {
        startAndWait();

        const QString importPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Application Complete %1").arg(QDateTime::currentMSecsSinceEpoch()));
        const QString howToApplyPath = QDir(importPath).filePath(
            QStringLiteral("Shield AI - Staff Engineer GCS/HOW TO APPLY.txt"));
        writeTextFile(howToApplyPath, QStringLiteral(
            "HOW: Apply at https://jobs.lever.co/shieldai/abc-123.\n"
            "PAY: $180k - $220k\nWHERE: San Diego, CA\n"));
        writeTextFile(QDir(importPath).filePath(
                          QStringLiteral("Shield AI - Staff Engineer GCS/resume.docx")),
                      QStringLiteral("not really a docx"));
        // A folder of jobs not yet sent, kept inside. It must not be read.
        writeTextFile(QDir(importPath).filePath(
                          QStringLiteral("1 - Send These/Other - Job/HOW TO APPLY.txt")),
                      QStringLiteral("HOW: https://example.com\n"));

        QString reasonText;
        QVERIFY2(importAndWait(importPath, reasonText), qPrintable(reasonText));

        const TargetedJob card = onlyCard();
        QCOMPARE(card.posting.companyName, QStringLiteral("Shield AI"));
        QCOMPARE(card.posting.positionTitle, QStringLiteral("Staff Engineer GCS"));
        QCOMPARE(card.posting.sourceUrl, QStringLiteral("https://jobs.lever.co/shieldai/abc-123"));
        QCOMPARE(card.posting.salaryText, QStringLiteral("$180k - $220k"));
        QCOMPARE(card.posting.locationText, QStringLiteral("San Diego, CA"));
        QCOMPARE(card.campaign.pipelineStage, PipelineStage::Applied);
        QVERIFY(card.campaign.appliedTimestamp.isValid());

        const QString copiedFolder = QDir(activeJobsPath).filePath(
            QStringLiteral("Shield AI - Staff Engineer GCS"));
        QVERIFY(QFile::exists(QDir(copiedFolder).filePath(QStringLiteral("JobQuest.txt"))));
        QVERIFY(QFile::exists(QDir(copiedFolder).filePath(QStringLiteral("resume.docx"))));
        QVERIFY(!QFile::exists(QFileInfo(howToApplyPath).absoluteDir()
                                   .filePath(QStringLiteral("JobQuest.txt"))));

        // Importing again changes nothing.
        QVERIFY(!importAndWait(importPath, reasonText));
        QCOMPARE(board->everyTargetedJob().count(), 1);
    }

    void anImportedJobAlreadyOnTheBoardKeepsItsColumn()
    {
        startAndWait();

        JobPosting posting;
        posting.companyName = QStringLiteral("Shield AI");
        posting.positionTitle = QStringLiteral("Staff Engineer GCS");
        posting.sourceUrl = QStringLiteral("https://jobs.lever.co/shieldai/abc-123");
        posting.scoutSource = QStringLiteral("you");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        QVERIFY(postingRepository->insertJobPosting(posting));
        QString reasonText;
        QVERIFY(board->crushJobPosting(posting.jobPostingId, reasonText));
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(board->moveToStage(cardId, PipelineStage::Closed));

        // The card already has a folder. Take it away, the way a user who
        // never opened it might delete it, then import the older folder.
        QVERIFY(QDir(QDir(activeJobsPath).filePath(
                         QStringLiteral("Shield AI - Staff Engineer GCS"))).removeRecursively());
        linkRepository->removeAllActiveJobFolders();

        const QString importPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Older %1").arg(QDateTime::currentMSecsSinceEpoch()));
        writeTextFile(QDir(importPath).filePath(
                          QStringLiteral("Shield AI - Staff Engineer GCS/HOW TO APPLY.txt")),
                      QStringLiteral("HOW: https://jobs.lever.co/shieldai/abc-123\n"));
        QVERIFY2(importAndWait(importPath, reasonText), qPrintable(reasonText));

        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);
        const QString fileText = readTextFile(questPath(QStringLiteral("Shield AI - Staff Engineer GCS")));
        QVERIFY2(fileText.contains(QStringLiteral("Status: Closed")), qPrintable(fileText));
    }

    void anImportedStatusAPersonWroteStillMovesTheCard()
    {
        startAndWait();

        JobPosting posting;
        posting.companyName = QStringLiteral("Shield AI");
        posting.positionTitle = QStringLiteral("Staff Engineer GCS");
        posting.sourceUrl = QStringLiteral("https://jobs.lever.co/shieldai/abc-123");
        posting.scoutSource = QStringLiteral("you");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        QVERIFY(postingRepository->insertJobPosting(posting));
        QString reasonText;
        QVERIFY(board->crushJobPosting(posting.jobPostingId, reasonText));
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Saved);

        // Take the card's folder away, then import a folder whose JobQuest.txt
        // has a Status line a person wrote. The file is the source of truth,
        // so the card moves to what the file says.
        QVERIFY(QDir(QDir(activeJobsPath).filePath(
                         QStringLiteral("Shield AI - Staff Engineer GCS"))).removeRecursively());
        linkRepository->removeAllActiveJobFolders();

        const QString importPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Written %1").arg(QDateTime::currentMSecsSinceEpoch()));
        writeTextFile(QDir(importPath).filePath(
                          QStringLiteral("Shield AI - Staff Engineer GCS/JobQuest.txt")),
                      QStringLiteral("Company: Shield AI\nTitle: Staff Engineer GCS\n"
                                     "Link: https://jobs.lever.co/shieldai/abc-123\n"
                                     "Status: Interviewing\nApplied on: 10/1/2026\n"));
        QVERIFY2(importAndWait(importPath, reasonText), qPrintable(reasonText));

        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Interview);
        const QString fileText = readTextFile(questPath(QStringLiteral("Shield AI - Staff Engineer GCS")));
        QVERIFY2(fileText.contains(QStringLiteral("Status: Interviewing")), qPrintable(fileText));
    }


    // --- Edge cases: two jobs, missing files, outside changes --------------

    void twoFoldersForTheSameJobMakeOneCard()
    {
        // Both folders name the same posting link, so they are the same job.
        // Both are new, so both are read in the same look.
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")), QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nPosting link: https://jobs.lever.co/acme/abc-1\n"));
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev copy")), QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nPosting link: https://jobs.lever.co/acme/abc-1\n"));
        startAndWait();

        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(activeJobs->folderProblemSentences().count(), 1);
        QVERIFY2(activeJobs->folderProblemSentences().first().startsWith(
                     QStringLiteral("Acme - Qt Dev copy: This is the same job")),
                 qPrintable(activeJobs->folderProblemSentences().first()));
    }

    void twoJobsAtTheSameCompanyMakeTwoCards()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")),
                      QStringLiteral("Company: Acme\nTitle: Qt Dev\n"));
        writeTextFile(questPath(QStringLiteral("Acme - QML Lead")),
                      QStringLiteral("Company: Acme\nTitle: QML Lead\n"));
        startAndWait();

        QCOMPARE(board->everyTargetedJob().count(), 2);
        QVERIFY(activeJobs->folderProblemSentences().isEmpty());
        for (const TargetedJob &card : board->everyTargetedJob()) {
            QVERIFY(!activeJobs->jobFolderPathForCard(card.campaign.jobApplicationId).isEmpty());
        }
        // No extra folders were made for either card.
        QCOMPARE(QDir(activeJobsPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).count(), 2);
    }

    void twoCardsWithTheSameNameGetTwoFolders()
    {
        startAndWait();
        // Same company and title, different places: two different jobs.
        for (const QString &place : { QStringLiteral("Boston, MA"), QStringLiteral("Austin, TX") }) {
            JobPosting posting;
            posting.companyName = QStringLiteral("Acme");
            posting.positionTitle = QStringLiteral("Qt Dev");
            posting.locationText = place;
            posting.discoveredTimestamp = QDateTime::currentDateTime();
            QVERIFY(postingRepository->insertJobPosting(posting));
            QString reasonText;
            QVERIFY(board->crushJobPosting(posting.jobPostingId, reasonText));
        }
        QVERIFY(QFile::exists(questPath(QStringLiteral("Acme - Qt Dev"))));
        QVERIFY(QFile::exists(questPath(QStringLiteral("Acme - Qt Dev (2)"))));

        // Reading them back does not merge them or report a problem.
        lookAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 2);
        QVERIFY(activeJobs->folderProblemSentences().isEmpty());
    }

    void twoOpeningsWithTheSameTitleOnOneSiteMakeTwoCards()
    {
        // One company posts the same title twice, as two openings with two
        // job numbers. Same company, title and place, but two links on the
        // same site: two jobs, two applications.
        writeTextFile(questPath(QStringLiteral("Acme - Senior Dev 1001")), QStringLiteral(
            "Company: Acme\nTitle: Senior Dev\nWhere: Tulsa, OK\n"
            "Link: https://careers.acme.com/job/Tulsa-Senior-Dev/1001/\nStatus: Applied\n"));
        writeTextFile(questPath(QStringLiteral("Acme - Senior Dev 1002")), QStringLiteral(
            "Company: Acme\nTitle: Senior Dev\nWhere: Tulsa, OK\n"
            "Link: https://careers.acme.com/job/Tulsa-Senior-Dev/1002/\nStatus: Applied\n"));
        startAndWait();

        QCOMPARE(board->everyTargetedJob().count(), 2);
        QVERIFY2(activeJobs->folderProblemSentences().isEmpty(),
                 qPrintable(activeJobs->folderProblemSentences().join(QLatin1Char('\n'))));
    }

    void pointingAtAMovedFolderFollowsItsNewerFiles()
    {
        startAndWait();
        JobPosting posting;
        posting.companyName = QStringLiteral("Globex");
        posting.positionTitle = QStringLiteral("Qt Dev");
        posting.sourceUrl = QStringLiteral("https://jobs.lever.co/globex/g-1");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        QVERIFY(postingRepository->insertJobPosting(posting));
        QString reasonText;
        QVERIFY(board->crushJobPosting(posting.jobPostingId, reasonText));
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));

        // The user moved the folder, and an outside AI kept the file up to
        // date while Job Crush could not see it. The file is the newer side.
        const QString movedPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Moved %1").arg(QDateTime::currentMSecsSinceEpoch()));
        writeTextFile(QDir(movedPath).filePath(QStringLiteral("Globex - Qt Dev/JobQuest.txt")),
                      QStringLiteral("Company: Globex\nTitle: Qt Dev\n"
                                     "Link: https://jobs.lever.co/globex/g-1\n"
                                     "Status: Interviewing\n"
                                     "Notes: Phone screen went well.\n"));
        QVERIFY2(activeJobs->setFolderPath(movedPath, reasonText), qPrintable(reasonText));
        waitForFolderWork();

        // The card follows the file. The file is not written over.
        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Interview);
        QCOMPARE(onlyCard().campaign.notesText, QStringLiteral("Phone screen went well."));
        const QString fileText = readTextFile(
            QDir(movedPath).filePath(QStringLiteral("Globex - Qt Dev/JobQuest.txt")));
        QVERIFY2(fileText.contains(QStringLiteral("Status: Interviewing")), qPrintable(fileText));
        QVERIFY2(fileText.contains(QStringLiteral("Phone screen went well.")), qPrintable(fileText));
    }

    void aMissingQuestFileIsWrittenAgainFromItsCard()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral(
            "Company: Acme\nTitle: Qt Dev\nStatus: Applied\nApplied on: 10/1/2026\n"));
        startAndWait();

        QVERIFY(QFile::remove(filePath));
        lookAndWait();

        const QString fileText = readTextFile(filePath);
        QVERIFY2(fileText.contains(QStringLiteral("Company: Acme")), qPrintable(fileText));
        QVERIFY(fileText.contains(QStringLiteral("Title: Qt Dev")));
        QVERIFY(fileText.contains(QStringLiteral("Status: Applied")));
        QVERIFY(activeJobs->folderProblemSentences().isEmpty());
        QVERIFY2(activeJobs->lastLookText().contains(QStringLiteral("was missing")),
                 qPrintable(activeJobs->lastLookText()));
        QCOMPARE(board->everyTargetedJob().count(), 1);
    }

    void movingACardWithAMissingFileWritesTheWholeFile()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\n"));
        startAndWait();
        const qint64 cardId = onlyCard().campaign.jobApplicationId;

        // The file is gone but the folder is still there. Moving the card
        // used to write a file with only Status, Applied on and Notes in it.
        QVERIFY(QFile::remove(filePath));
        QVERIFY(board->moveToStage(cardId, PipelineStage::Applied));

        const QString fileText = readTextFile(filePath);
        QVERIFY2(fileText.contains(QStringLiteral("Company: Acme")), qPrintable(fileText));
        QVERIFY(fileText.contains(QStringLiteral("Title: Qt Dev")));
        QVERIFY(fileText.contains(QStringLiteral("Status: Applied")));
    }

    void aFolderWithNoQuestFileAndNoCardIsReported()
    {
        QVERIFY(QDir().mkpath(QDir(activeJobsPath).filePath(QStringLiteral("Just Notes"))));
        startAndWait();
        QCOMPARE(board->everyTargetedJob().count(), 0);
        QCOMPARE(activeJobs->folderProblemSentences().count(), 1);
        QVERIFY(activeJobs->folderProblemSentences().first().startsWith(
            QStringLiteral("Just Notes: There is no JobQuest.txt")));
    }

    void aRenamedFolderKeepsItsCard()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")),
                      QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Applied\n"));
        startAndWait();
        const qint64 cardId = onlyCard().campaign.jobApplicationId;

        QVERIFY(QDir(activeJobsPath).rename(QStringLiteral("Acme - Qt Dev"),
                                            QStringLiteral("Acme Qt Dev, sent")));
        lookAndWait();

        QCOMPARE(board->everyTargetedJob().count(), 1);
        QCOMPARE(onlyCard().campaign.jobApplicationId, cardId);
        QVERIFY2(activeJobs->folderProblemSentences().isEmpty(),
                 qPrintable(activeJobs->folderProblemSentences().join(QLatin1Char('\n'))));
        QVERIFY(activeJobs->jobFolderPathForCard(cardId).endsWith(QStringLiteral("Acme Qt Dev, sent")));
        // No new folder was made under the old name.
        QCOMPARE(QDir(activeJobsPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).count(), 1);
    }

    void aFileChangedDuringALookIsReadAgain()
    {
        const QString filePath = questPath(QStringLiteral("Acme - Qt Dev"));
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Applied\n"));
        startAndWait();

        // A look starts, and an outside AI saves the file while it runs. The
        // reader may see the old file or the new one. Either way, the board
        // must end up following the new one.
        activeJobs->lookAtEveryJobFolder();
        writeTextFile(filePath, QStringLiteral("Company: Acme\nTitle: Qt Dev\nStatus: Interview\n"));
        markChangedLater(filePath, 5);
        QTRY_COMPARE_WITH_TIMEOUT(onlyCard().campaign.pipelineStage, PipelineStage::Interview, 10000);
    }

    void aLookWhileBusyRunsAgainAfterward()
    {
        writeTextFile(questPath(QStringLiteral("Acme - Qt Dev")),
                      QStringLiteral("Company: Acme\nTitle: Qt Dev\n"));
        activeJobs->startKeepingTheBoardAndFolderTheSame();
        QVERIFY(activeJobs->isBusyWithFolders());

        // A second folder arrives while the first look runs.
        writeTextFile(questPath(QStringLiteral("Beta - QML Lead")),
                      QStringLiteral("Company: Beta\nTitle: QML Lead\n"));
        activeJobs->lookAtEveryJobFolder();

        QString reasonText;
        QVERIFY(!activeJobs->setFolderPath(QDir(workFolder.path()).filePath(QStringLiteral("other")),
                                           reasonText));
        QVERIFY(reasonText.contains(QStringLiteral("still working")));

        QTRY_COMPARE_WITH_TIMEOUT(board->everyTargetedJob().count(), 2, 10000);
    }

    // --- A big folder ------------------------------------------------------

    void twoHundredSeventyFoldersDoNotFreezeTheWindow()
    {
        // About the size of the user's real database, so the duplicate check
        // has thousands of postings to look through.
        QSqlDatabase connection = database->connection();
        QVERIFY(connection.transaction());
        for (int postingNumber = 0; postingNumber < 3000; ++postingNumber) {
            JobPosting posting;
            posting.companyName = QStringLiteral("Swept %1").arg(postingNumber);
            posting.positionTitle = QStringLiteral("Engineer");
            posting.sourceUrl = QStringLiteral("https://boards.greenhouse.io/swept%1/jobs/%2")
                                    .arg(postingNumber).arg(1000 + postingNumber);
            posting.fullDescriptionText = QString(3000, QLatin1Char('x'));
            posting.discoveredTimestamp = QDateTime::currentDateTime();
            QVERIFY(postingRepository->insertJobPosting(posting));
        }
        QVERIFY(connection.commit());

        // 270 job folders, each with a resume beside the JobQuest.txt.
        const QString importPath = QDir(workFolder.path()).filePath(
            QStringLiteral("Big %1").arg(QDateTime::currentMSecsSinceEpoch()));
        for (int jobNumber = 0; jobNumber < 270; ++jobNumber) {
            const QString folderName = QStringLiteral("Company %1 - Qt Dev").arg(jobNumber);
            writeTextFile(QDir(QDir(importPath).filePath(folderName)).filePath(QStringLiteral("JobQuest.txt")),
                          QStringLiteral("Company: Company %1\nTitle: Qt Dev\nStatus: Applied\n"
                                         "Applied on: 10/1/2026\nPosting link: https://example.com/%1\n")
                              .arg(jobNumber));
            writeTextFile(QDir(QDir(importPath).filePath(folderName)).filePath(QStringLiteral("resume.docx")),
                          QString(20000, QLatin1Char('r')));
        }
        startAndWait();

        // A timer that should fire every 10 ms. The longest gap between two
        // firings is how long the window would have stopped answering.
        QElapsedTimer sinceLastTick;
        qint64 longestGapMilliseconds = 0;
        QTimer tick;
        tick.setInterval(10);
        connect(&tick, &QTimer::timeout, this, [&]() {
            longestGapMilliseconds = qMax(longestGapMilliseconds, sinceLastTick.restart());
        });
        int boardChangedCount = 0;
        connect(board.get(), &JobPipelines::boardChanged, this, [&]() { ++boardChangedCount; });

        QElapsedTimer wholeImport;
        wholeImport.start();
        sinceLastTick.start();
        tick.start();
        QString reasonText;
        QVERIFY2(importAndWait(importPath, reasonText), qPrintable(reasonText));
        tick.stop();

        qInfo().noquote() << QStringLiteral(
            "270 folders: %1 ms in all, longest gap %2 ms, boardChanged sent %3 times")
                .arg(wholeImport.elapsed()).arg(longestGapMilliseconds).arg(boardChangedCount);
        QCOMPARE(board->everyTargetedJob().count(), 270);
        QVERIFY2(reasonText.startsWith(QStringLiteral("Brought in 270 jobs.")), qPrintable(reasonText));
        QVERIFY2(longestGapMilliseconds < 1000,
                 qPrintable(QStringLiteral("the window stopped for %1 ms").arg(longestGapMilliseconds)));
        QVERIFY(boardChangedCount < 100);
    }

    // --- AI apps working the board (AiAppRequests) ------------------------

    void anAiAppAddsAJobAndItGetsAFolder()
    {
        startAndWait();
        const AiAppRequests requests(*board, *postingRepository, *activeJobs);
        const QDate today(2026, 10, 16);

        const AiAppAnswer added = requests.runAction(
            AiAppTools::AddJob,
            QJsonObject { { QStringLiteral("company"), QStringLiteral("Gamma Labs") },
                          { QStringLiteral("title"), QStringLiteral("C++ Engineer") },
                          { QStringLiteral("applied_on"), QStringLiteral("yesterday") },
                          { QStringLiteral("created_by"), QStringLiteral("Claude") } },
            today);
        QVERIFY2(!added.isError, qPrintable(added.text));

        const TargetedJob card = onlyCard();
        QCOMPARE(card.campaign.pipelineStage, PipelineStage::Applied);
        QCOMPARE(card.campaign.appliedTimestamp.date(), QDate(2026, 10, 15));
        QCOMPARE(card.posting.scoutSource, QStringLiteral("Claude"));
        const QString fileText = readTextFile(questPath(QStringLiteral("Gamma Labs - C++ Engineer")));
        QVERIFY2(fileText.contains(QStringLiteral("Quest created by: Claude")), qPrintable(fileText));

        // The same job again is not added twice.
        const AiAppAnswer again = requests.runAction(
            AiAppTools::AddJob,
            QJsonObject { { QStringLiteral("company"), QStringLiteral("Gamma Labs, Inc.") },
                          { QStringLiteral("title"), QStringLiteral("C++ Engineer") } },
            today);
        QVERIFY(!again.isError);
        QVERIFY2(again.text.contains(QStringLiteral("already on the board")), qPrintable(again.text));
        QCOMPARE(board->everyTargetedJob().count(), 1);
    }

    void anAiAppMovingAJobPastScoutedStampsTheDate()
    {
        startAndWait();
        const AiAppRequests requests(*board, *postingRepository, *activeJobs);
        const QDate today = QDate::currentDate();

        QVERIFY(!requests.runAction(
                    AiAppTools::AddJob,
                    QJsonObject { { QStringLiteral("company"), QStringLiteral("Echo") },
                                  { QStringLiteral("title"), QStringLiteral("C++ Dev") } },
                    today).isError);
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QVERIFY(!onlyCard().campaign.appliedTimestamp.isValid());

        // Straight from Scouted to Interview, with no applied date given.
        QVERIFY(!requests.runAction(
                    AiAppTools::MoveJob,
                    QJsonObject { { QStringLiteral("job_id"), cardId },
                                  { QStringLiteral("column"), QStringLiteral("Interview") } },
                    today).isError);
        QVERIFY(onlyCard().campaign.appliedTimestamp.isValid());
        QVERIFY(qAbs(onlyCard().campaign.appliedTimestamp.secsTo(
                    QDateTime::currentDateTime())) < 60);

        // add_job into Applied with no date is stamped right now too.
        QVERIFY(!requests.runAction(
                    AiAppTools::AddJob,
                    QJsonObject { { QStringLiteral("company"), QStringLiteral("Foxtrot") },
                                  { QStringLiteral("title"), QStringLiteral("Qt Lead") },
                                  { QStringLiteral("column"), QStringLiteral("Applied") } },
                    today).isError);
        for (const TargetedJob &card : board->everyTargetedJob()) {
            if (card.posting.companyName == QStringLiteral("Foxtrot")) {
                QVERIFY(qAbs(card.campaign.appliedTimestamp.secsTo(
                            QDateTime::currentDateTime())) < 60);
            }
        }
    }

    void anAiAppMovesMarksAndNotesAJob()
    {
        startAndWait();
        const AiAppRequests requests(*board, *postingRepository, *activeJobs);
        const QDate today(2026, 10, 16);

        QVERIFY(!requests.runAction(
                    AiAppTools::AddJob,
                    QJsonObject { { QStringLiteral("company"), QStringLiteral("Delta") },
                                  { QStringLiteral("title"), QStringLiteral("QML Dev") } },
                    today).isError);
        const qint64 cardId = onlyCard().campaign.jobApplicationId;
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Saved);

        const QJsonObject jobId { { QStringLiteral("job_id"), cardId } };
        QJsonObject markArguments = jobId;
        markArguments.insert(QStringLiteral("applied_on"), QStringLiteral("10/2/2026"));
        QVERIFY(!requests.runAction(AiAppTools::MarkApplied, markArguments, today).isError);
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Applied);
        QCOMPARE(onlyCard().campaign.appliedTimestamp.date(), QDate(2026, 10, 2));

        QJsonObject noteArguments = jobId;
        noteArguments.insert(QStringLiteral("note"), QStringLiteral("Sent the portfolio"));
        QVERIFY(!requests.runAction(AiAppTools::AddNote, noteArguments, today).isError);
        QCOMPARE(onlyCard().campaign.notesText, QStringLiteral("10/16/2026: Sent the portfolio"));

        // Applied more than two weeks ago: whats_waiting says to follow up.
        const AiAppAnswer waiting =
            requests.runAction(AiAppTools::WhatsWaiting, QJsonObject {}, QDate(2026, 10, 20));
        QVERIFY2(waiting.text.contains(QStringLiteral("follow up")), qPrintable(waiting.text));

        // mark_applied with no date keeps the date the card already has.
        QVERIFY(!requests.runAction(AiAppTools::MarkApplied, jobId, today).isError);
        QCOMPARE(onlyCard().campaign.appliedTimestamp.date(), QDate(2026, 10, 2));

        QJsonObject moveArguments = jobId;
        moveArguments.insert(QStringLiteral("column"), QStringLiteral("Rejected"));
        QVERIFY(!requests.runAction(AiAppTools::MoveJob, moveArguments, today).isError);
        QCOMPARE(onlyCard().campaign.pipelineStage, PipelineStage::Closed);

        const AiAppAnswer missing = requests.runAction(
            AiAppTools::MoveJob,
            QJsonObject { { QStringLiteral("job_id"), 9999 },
                          { QStringLiteral("column"), QStringLiteral("Offer") } },
            today);
        QVERIFY(missing.isError);
    }
};

QTEST_GUILESS_MAIN(ActiveJobsFolderTest)
#include "tst_ActiveJobsFolder.moc"
