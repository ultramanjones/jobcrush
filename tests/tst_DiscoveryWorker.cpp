#include <QtTest>

#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>

#include "logic/jobscout/DiscoveryWorker.h"
#include "model/JobCrushDatabase.h"
#include "model/JobPostingRepository.h"

namespace {

// More jobs than DiscoveryWorker saves in one batch (200), so the save has
// to run over more than one batch.
constexpr int jobsInMoreThanOneBatch = 450;

// A job as a sweep would hand it over: Acme, on one board, with its own id.
JobPosting foundJob(const QString &externalSourceId, const QString &positionTitle,
                    const QString &locationText = QStringLiteral("Pittsburgh, PA"))
{
    JobPosting jobPosting;
    jobPosting.companyName = QStringLiteral("Acme");
    jobPosting.positionTitle = positionTitle;
    jobPosting.locationText = locationText;
    jobPosting.postingSource = QStringLiteral("employerboards");
    jobPosting.externalSourceId = externalSourceId;
    jobPosting.sourceUrl = QStringLiteral("https://boards.greenhouse.io/acme/jobs/%1")
                               .arg(externalSourceId);
    jobPosting.discoveredTimestamp = QDateTime::currentDateTime();
    jobPosting.postedTimestamp = QDateTime::currentDateTime();
    return jobPosting;
}

} // namespace

// Tests for DiscoveryWorker: saving found jobs, and preparing the rows for a
// Discoveries tab. The worker is called straight from the test here, on the
// test's own thread. In the app it runs on a background thread, but what it
// does is the same. Uses a database in a temporary folder.
class DiscoveryWorkerTest : public QObject {
    Q_OBJECT

private:
    QTemporaryDir workFolder;
    QString databaseFilePath;
    std::unique_ptr<JobCrushDatabase> mainDatabase;
    std::unique_ptr<DiscoveryWorker> discoveryWorker;

private slots:
    void init()
    {
        QVERIFY(workFolder.isValid());
        static int databaseNumber = 0;
        databaseFilePath = workFolder.filePath(
            QStringLiteral("jobcrush-%1.sqlite").arg(++databaseNumber));

        // The main connection makes the schema first, the way the app does.
        mainDatabase = std::make_unique<JobCrushDatabase>();
        QVERIFY(mainDatabase->openAtFilePath(databaseFilePath));

        discoveryWorker = std::make_unique<DiscoveryWorker>(databaseFilePath);
        discoveryWorker->openDatabase();
    }

    void cleanup()
    {
        discoveryWorker.reset();
        mainDatabase.reset();
    }

    void savesNewJobsAndCountsKnownOnes()
    {
        QSignalSpy savedSpy(discoveryWorker.get(), &DiscoveryWorker::findingsSaved);

        // findingsSaved's second argument is the save outcome.
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer")),
                                        foundJob(QStringLiteral("2"), QStringLiteral("C++ Engineer")) });
        QCOMPARE(savedSpy.count(), 1);
        FindingsSaveOutcome firstOutcome = savedSpy.at(0).at(1).value<FindingsSaveOutcome>();
        QCOMPARE(firstOutcome.jobsSaved, 2);
        QCOMPARE(firstOutcome.newJobs, 2);
        QCOMPARE(firstOutcome.jobsRefused, 0);

        // The same two again, plus one new one: only the new one is saved.
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer")),
                                        foundJob(QStringLiteral("2"), QStringLiteral("C++ Engineer")),
                                        foundJob(QStringLiteral("3"), QStringLiteral("QML Developer")) });
        QCOMPARE(savedSpy.count(), 2);
        const FindingsSaveOutcome secondOutcome = savedSpy.at(1).at(1).value<FindingsSaveOutcome>();
        QCOMPARE(secondOutcome.jobsSaved, 3);
        QCOMPARE(secondOutcome.newJobs, 1);

        JobPostingRepository mainRepository(*mainDatabase);
        QCOMPARE(mainRepository.loadAllJobPostings().count(), 3);
    }

    void aBatchThatFailsToCommitIsNotCountedAsSaved()
    {
        // Make every COMMIT fail. Each new job also adds a row that points at
        // a parent row that does not exist. The check on that link waits
        // until COMMIT, so the inserts work and the COMMIT fails.
        QSqlQuery setupQuery(mainDatabase->connection());
        QVERIFY(setupQuery.exec(QStringLiteral(
            "CREATE TABLE testParent (id INTEGER PRIMARY KEY)")));
        QVERIFY(setupQuery.exec(QStringLiteral(
            "CREATE TABLE testChild (parentId INTEGER REFERENCES testParent(id) "
            "DEFERRABLE INITIALLY DEFERRED)")));
        QVERIFY(setupQuery.exec(QStringLiteral(
            "CREATE TRIGGER failCommitTrigger AFTER INSERT ON jobPosting "
            "BEGIN INSERT INTO testChild (parentId) VALUES (-1); END")));

        QSignalSpy savedSpy(discoveryWorker.get(), &DiscoveryWorker::findingsSaved);
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer")),
                                        foundJob(QStringLiteral("2"), QStringLiteral("C++ Engineer")) });
        QCOMPARE(savedSpy.count(), 1);
        const FindingsSaveOutcome failedOutcome =
            savedSpy.at(0).at(1).value<FindingsSaveOutcome>();
        QCOMPARE(failedOutcome.jobsSaved, 0);
        QCOMPARE(failedOutcome.newJobs, 0);
        QCOMPARE(failedOutcome.jobsRefused, 2);
        QVERIFY(!failedOutcome.firstRefusalReason.isEmpty());

        JobPostingRepository mainRepository(*mainDatabase);
        QCOMPARE(mainRepository.loadAllJobPostings().count(), 0);

        // The failed batch must not leave its transaction open. With the
        // trigger gone, the next save works.
        QVERIFY(setupQuery.exec(QStringLiteral("DROP TRIGGER failCommitTrigger")));
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer")) });
        const FindingsSaveOutcome laterOutcome =
            savedSpy.at(1).at(1).value<FindingsSaveOutcome>();
        QCOMPARE(laterOutcome.jobsSaved, 1);
        QCOMPARE(laterOutcome.newJobs, 1);
        QCOMPARE(mainRepository.loadAllJobPostings().count(), 1);
    }

    void aSweptJobPastedInLaterIsTheTopRowOnManualAdd()
    {
        JobPostingRepository mainRepository(*mainDatabase);

        // A sweep found this job two days ago.
        JobPosting sweptJob = foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer"));
        sweptJob.scoutSource = ScoutSourceText::Scout;
        sweptJob.discoveredTimestamp = QDateTime::currentDateTime().addDays(-2);
        bool wasAlreadyKnown = false;
        QVERIFY(mainRepository.insertDiscoveryIfNew(sweptJob, wasAlreadyKnown));

        // The user added a different job by hand yesterday.
        JobPosting typedJob = foundJob(QString(), QStringLiteral("C++ Engineer"));
        typedJob.scoutSource = ScoutSourceText::You;
        typedJob.discoveredTimestamp = QDateTime::currentDateTime().addDays(-1);
        QVERIFY(mainRepository.insertDiscoveryIfNew(typedJob, wasAlreadyKnown));

        // Now the user pastes in the job the sweep found. It is the job they
        // just added, so it must be the top row on Manual Add.
        QVERIFY(mainRepository.markJobPostingAsHandAdded(sweptJob.jobPostingId));

        const QList<JobPosting> handAddedJobs = mainRepository.loadHandAddedJobPostings();
        QCOMPARE(handAddedJobs.count(), 2);
        QCOMPARE(handAddedJobs.first().positionTitle, QStringLiteral("Qt Developer"));

        // The time the sweep found it is kept, not overwritten.
        bool jobWasFound = false;
        const JobPosting reloadedJob =
            mainRepository.loadJobPostingById(sweptJob.jobPostingId, jobWasFound);
        QVERIFY(jobWasFound);
        QVERIFY(reloadedJob.discoveredTimestamp
                < QDateTime::currentDateTime().addDays(-1));
    }

    void aDatabaseFromBeforeHandAddedTimestampStillLoads()
    {
        // Save a hand-added job, then take the new column away, the way a
        // database saved by an older Job Crush looks.
        {
            JobPostingRepository mainRepository(*mainDatabase);
            JobPosting typedJob = foundJob(QString(), QStringLiteral("C++ Engineer"));
            typedJob.scoutSource = ScoutSourceText::You;
            bool wasAlreadyKnown = false;
            QVERIFY(mainRepository.insertDiscoveryIfNew(typedJob, wasAlreadyKnown));
        }
        discoveryWorker.reset();
        QSqlQuery dropColumnQuery(mainDatabase->connection());
        QVERIFY2(dropColumnQuery.exec(QStringLiteral(
                     "ALTER TABLE jobPosting DROP COLUMN handAddedTimestamp")),
                 qPrintable(dropColumnQuery.lastError().text()));
        mainDatabase.reset();

        // Open it again. The column is added back, and the job is still there.
        mainDatabase = std::make_unique<JobCrushDatabase>();
        QVERIFY(mainDatabase->openAtFilePath(databaseFilePath));
        JobPostingRepository reopenedRepository(*mainDatabase);
        const QList<JobPosting> handAddedJobs = reopenedRepository.loadHandAddedJobPostings();
        QCOMPARE(handAddedJobs.count(), 1);
        QCOMPARE(handAddedJobs.first().positionTitle, QStringLiteral("C++ Engineer"));
    }

    void savesMoreJobsThanOneBatchHolds()
    {
        QList<JobPosting> manyJobs;
        for (int jobNumber = 0; jobNumber < jobsInMoreThanOneBatch; ++jobNumber) {
            manyJobs.append(foundJob(QString::number(jobNumber),
                                     QStringLiteral("Qt Developer %1").arg(jobNumber)));
        }
        QSignalSpy savedSpy(discoveryWorker.get(), &DiscoveryWorker::findingsSaved);
        discoveryWorker->saveFindings(QStringLiteral("employerboards"), manyJobs);

        const FindingsSaveOutcome saveOutcome = savedSpy.at(0).at(1).value<FindingsSaveOutcome>();
        QCOMPARE(saveOutcome.newJobs, jobsInMoreThanOneBatch);
        JobPostingRepository mainRepository(*mainDatabase);
        QCOMPARE(mainRepository.loadAllJobPostings().count(), jobsInMoreThanOneBatch);
    }

    // The user pressed "still open" while a check was waiting on the
    // network. The check's "gone" must not land.
    void aJobTheUserSaysIsOpenIsNeverMarkedGone()
    {
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Qt Developer")) });
        JobPostingRepository mainRepository(*mainDatabase);
        const qint64 jobPostingId = mainRepository.loadAllJobPostings().first().jobPostingId;

        QVERIFY(mainRepository.markStillOpenByUser(jobPostingId));
        QVERIFY(mainRepository.updatePostingGoneSince(jobPostingId, QDateTime::currentDateTime()));
        bool jobPostingWasFound = false;
        QVERIFY(!mainRepository.loadJobPostingById(jobPostingId, jobPostingWasFound)
                     .postingGoneSinceTimestamp.isValid());
        QVERIFY(jobPostingWasFound);
    }

    // Qt Developer ranks above Nurse. The Berlin job is outside the search
    // area, so it is held back from Top Prospects, counted, and listed in
    // its own set of rows.
    // The request numbers 7 and 8 are any numbers: the worker sends each one
    // back with its rows, so the caller can match answer to request.
    void topProspectsAreRankedAndTheHeldBackJobsCounted()
    {
        discoveryWorker->saveFindings(
            QStringLiteral("employerboards"),
            { foundJob(QStringLiteral("1"), QStringLiteral("Nurse")),
              foundJob(QStringLiteral("2"), QStringLiteral("Qt Developer")),
              foundJob(QStringLiteral("3"), QStringLiteral("Qt Developer, Berlin"),
                       QStringLiteral("Berlin, Germany")) });

        ScoringProfile scoringProfile;
        scoringProfile.targetJobTitles = { QStringLiteral("Qt Developer") };
        scoringProfile.preferredWorkLocations = { QStringLiteral("Pittsburgh, PA") };

        QSignalSpy rowsSpy(discoveryWorker.get(), &DiscoveryWorker::rowsPrepared);
        DiscoveryRowRequest topProspectsRequest;
        topProspectsRequest.rowKind = DiscoveryRowRequest::RowKind::TopProspects;
        discoveryWorker->prepareRows(7, topProspectsRequest, scoringProfile);

        QCOMPARE(rowsSpy.count(), 1);
        QCOMPARE(rowsSpy.at(0).at(0).toInt(), 7);
        const DiscoveryRows topRows = rowsSpy.at(0).at(1).value<DiscoveryRows>();
        QCOMPARE(topRows.scoredJobPostings.count(), 2);
        QCOMPARE(topRows.scoredJobPostings.first().jobPosting.positionTitle,
                 QStringLiteral("Qt Developer"));
        QCOMPARE(topRows.jobCountOutsideSearchArea, 1);

        DiscoveryRowRequest outsideRequest;
        outsideRequest.rowKind = DiscoveryRowRequest::RowKind::OutsideSearchArea;
        discoveryWorker->prepareRows(8, outsideRequest, scoringProfile);
        const DiscoveryRows outsideRows = rowsSpy.at(1).at(1).value<DiscoveryRows>();
        QCOMPARE(outsideRows.scoredJobPostings.count(), 1);
        QCOMPARE(outsideRows.scoredJobPostings.first().jobPosting.locationText,
                 QStringLiteral("Berlin, Germany"));
    }

    void aJobTwoSitesFoundCountsOnceOutsideTheArea()
    {
        // The same Berlin job, found by two different sites.
        JobPosting berlinJobFromBoard = foundJob(QStringLiteral("10"),
                                                 QStringLiteral("Qt Developer"),
                                                 QStringLiteral("Berlin, Germany"));
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { berlinJobFromBoard });

        JobPosting berlinJobFromRemotive = berlinJobFromBoard;
        berlinJobFromRemotive.postingSource = QStringLiteral("remotive");
        berlinJobFromRemotive.externalSourceId = QStringLiteral("r-10");
        berlinJobFromRemotive.sourceUrl = QStringLiteral("https://remotive.com/jobs/r-10");
        discoveryWorker->saveFindings(QStringLiteral("remotive"),
                                      { berlinJobFromRemotive });

        ScoringProfile scoringProfile;
        scoringProfile.targetJobTitles = { QStringLiteral("Qt Developer") };
        scoringProfile.preferredWorkLocations = { QStringLiteral("Pittsburgh, PA") };

        QSignalSpy rowsSpy(discoveryWorker.get(), &DiscoveryWorker::rowsPrepared);
        DiscoveryRowRequest outsideRequest;
        outsideRequest.rowKind = DiscoveryRowRequest::RowKind::OutsideSearchArea;
        discoveryWorker->prepareRows(1, outsideRequest, scoringProfile);

        // The tab shows the job once, so the count in its label must be 1.
        const DiscoveryRows outsideRows = rowsSpy.at(0).at(1).value<DiscoveryRows>();
        QCOMPARE(outsideRows.scoredJobPostings.count(), 1);
        QCOMPARE(outsideRows.jobCountOutsideSearchArea, 1);
    }

    void removedJobsAndBoardJobsAreLeftOff()
    {
        // Three jobs from one board, and a second copy of the Nurse job from
        // another site.
        discoveryWorker->saveFindings(
            QStringLiteral("employerboards"),
            { foundJob(QStringLiteral("1"), QStringLiteral("Nurse")),
              foundJob(QStringLiteral("2"), QStringLiteral("Qt Developer")),
              foundJob(QStringLiteral("3"), QStringLiteral("C++ Engineer")) });
        JobPosting nurseOnAnotherSite = foundJob(QStringLiteral("9"), QStringLiteral("Nurse"));
        nurseOnAnotherSite.postingSource = QStringLiteral("remotive");
        discoveryWorker->saveFindings(QStringLiteral("remotive"), { nurseOnAnotherSite });

        JobPostingRepository postingRepository(*mainDatabase);
        qint64 nurseId = 0;
        qint64 qtDeveloperId = 0;
        for (const JobPosting &stored : postingRepository.loadAllJobPostings()) {
            if (stored.postingSource == QStringLiteral("employerboards")
                    && stored.positionTitle == QStringLiteral("Nurse")) {
                nurseId = stored.jobPostingId;
            }
            if (stored.positionTitle == QStringLiteral("Qt Developer")) {
                qtDeveloperId = stored.jobPostingId;
            }
        }
        QVERIFY(nurseId != 0 && qtDeveloperId != 0);

        // The user removes the Nurse job, and the Qt Developer job goes on
        // the board.
        QVERIFY(postingRepository.markRemovedByUser(nurseId));
        QSqlQuery cardQuery(mainDatabase->connection());
        QVERIFY(cardQuery.exec(QStringLiteral(
            "INSERT INTO jobApplication (jobPostingId, pipelineStage, targetedTimestamp) "
            "VALUES (%1, 'closed', '2026-11-18T12:00:00')").arg(qtDeveloperId)));

        QSignalSpy rowsSpy(discoveryWorker.get(), &DiscoveryWorker::rowsPrepared);
        const ScoringProfile scoringProfile;

        // Top Prospects shows only the C++ Engineer job. Both copies of the
        // Nurse job are gone, and the board job is left off.
        DiscoveryRowRequest topProspectsRequest;
        topProspectsRequest.rowKind = DiscoveryRowRequest::RowKind::TopProspects;
        discoveryWorker->prepareRows(1, topProspectsRequest, scoringProfile);
        const DiscoveryRows topRows = rowsSpy.at(0).at(1).value<DiscoveryRows>();
        QCOMPARE(topRows.scoredJobPostings.count(), 1);
        QCOMPARE(topRows.scoredJobPostings.first().jobPosting.positionTitle,
                 QStringLiteral("C++ Engineer"));

        // The board's own tab still shows the board job, but not the removed one.
        DiscoveryRowRequest oneSourceRequest;
        oneSourceRequest.rowKind = DiscoveryRowRequest::RowKind::OneSource;
        oneSourceRequest.sourceStorageName = QStringLiteral("employerboards");
        discoveryWorker->prepareRows(2, oneSourceRequest, scoringProfile);
        const DiscoveryRows sourceRows = rowsSpy.at(1).at(1).value<DiscoveryRows>();
        QCOMPARE(sourceRows.scoredJobPostings.count(), 2);
        for (const ScoredJobPosting &row : sourceRows.scoredJobPostings) {
            QVERIFY(row.jobPosting.positionTitle != QStringLiteral("Nurse"));
        }

        // The other site's tab does not show its copy of the removed job.
        oneSourceRequest.sourceStorageName = QStringLiteral("remotive");
        discoveryWorker->prepareRows(3, oneSourceRequest, scoringProfile);
        QCOMPARE(rowsSpy.at(2).at(1).value<DiscoveryRows>().scoredJobPostings.count(), 0);

        // A sweep that finds the Nurse job again does not bring it back.
        discoveryWorker->saveFindings(QStringLiteral("employerboards"),
                                      { foundJob(QStringLiteral("1"), QStringLiteral("Nurse")) });
        discoveryWorker->prepareRows(4, topProspectsRequest, scoringProfile);
        QCOMPARE(rowsSpy.at(3).at(1).value<DiscoveryRows>().scoredJobPostings.count(), 1);
    }
};

QTEST_GUILESS_MAIN(DiscoveryWorkerTest)
#include "tst_DiscoveryWorker.moc"
