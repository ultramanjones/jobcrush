#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include "logic/pipelines/CampaignRemover.h"
#include "logic/pipelines/JobPipelines.h"
#include "model/JobApplicationRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/JobPostingRepository.h"
#include "model/PostingSourceRepository.h"
#include "model/StagedDocumentRepository.h"

// Tests for CampaignRemover, which takes a campaign off the board. The
// job's documents (its packet) are kept, so the user can look back at what
// they sent. Uses a database in a temporary
// folder, never the real one.
class TestCampaignRemover : public QObject {
    Q_OBJECT

private:
    QTemporaryDir workFolder;
    std::unique_ptr<JobCrushDatabase> database;
    std::unique_ptr<JobPostingRepository> postingRepository;
    std::unique_ptr<JobApplicationRepository> campaignRepository;
    std::unique_ptr<PostingSourceRepository> postingSourceRepository;
    std::unique_ptr<StagedDocumentRepository> packetRepository;
    std::unique_ptr<JobPipelines> board;
    qint64 campaignId = 0;
    qint64 otherCampaignId = 0;

    qint64 addCampaignWithACoverLetter(qint64 jobPostingId)
    {
        JobApplication campaign;
        campaign.jobPostingId = jobPostingId;
        campaign.targetedTimestamp = QDateTime::currentDateTime();
        if (!campaignRepository->insertJobApplication(campaign)) {
            return 0;
        }
        StagedDocument coverLetter;
        coverLetter.jobApplicationId = campaign.jobApplicationId;
        coverLetter.documentKind = StagedDocumentKind::CoverLetter;
        coverLetter.markdownText = QStringLiteral("Dear Acme,");
        if (!packetRepository->insertStagedDocument(coverLetter)) {
            return 0;
        }
        return campaign.jobApplicationId;
    }

private slots:
    void init()
    {
        static int databaseNumber = 0;
        database = std::make_unique<JobCrushDatabase>();
        QVERIFY(database->openAtFilePath(
            workFolder.filePath(QStringLiteral("jobcrush-%1.sqlite").arg(++databaseNumber))));
        postingRepository = std::make_unique<JobPostingRepository>(*database);
        campaignRepository = std::make_unique<JobApplicationRepository>(*database);
        postingSourceRepository = std::make_unique<PostingSourceRepository>(*database);
        packetRepository = std::make_unique<StagedDocumentRepository>(*database);
        board = std::make_unique<JobPipelines>(*campaignRepository, *postingRepository,
                                               *postingSourceRepository);

        JobPosting posting;
        posting.companyName = QStringLiteral("Acme");
        posting.positionTitle = QStringLiteral("Qt Developer");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        bool wasAlreadyKnown = false;
        QVERIFY(postingRepository->insertDiscoveryIfNew(posting, wasAlreadyKnown));

        campaignId = addCampaignWithACoverLetter(posting.jobPostingId);
        otherCampaignId = addCampaignWithACoverLetter(posting.jobPostingId);
        QVERIFY(campaignId > 0 && otherCampaignId > 0);
        board->loadFromDatabase();
    }

    void cleanup()
    {
        board.reset();
        packetRepository.reset();
        postingSourceRepository.reset();
        campaignRepository.reset();
        postingRepository.reset();
        database.reset();
    }

    void removingACampaignKeepsItsPacketAndRefreshesTheBoard()
    {
        CampaignRemover remover(*campaignRepository, *board);
        QCOMPARE(board->everyTargetedJob().count(), 2);

        QVERIFY(remover.removeCampaign(campaignId));

        // The card is gone, and its documents are kept.
        QCOMPARE(packetRepository->countForApplication(campaignId), 1);
        QCOMPARE(packetRepository->countForApplication(otherCampaignId), 1);
        QCOMPARE(campaignRepository->loadAllJobApplications().count(), 1);
        QCOMPARE(board->everyTargetedJob().count(), 1);
    }

    void whenTheCampaignWillNotDeleteThePacketIsKept()
    {
        QSqlQuery triggerQuery(database->connection());
        QVERIFY2(triggerQuery.exec(QStringLiteral(
                     "CREATE TRIGGER refuseCampaignDelete BEFORE DELETE ON jobApplication "
                     "BEGIN SELECT RAISE(ABORT, 'refused by the test'); END")),
                 qPrintable(triggerQuery.lastError().text()));

        CampaignRemover remover(*campaignRepository, *board);
        QVERIFY(!remover.removeCampaign(campaignId));

        // Nothing was removed: the card and its documents are both still there.
        QCOMPARE(packetRepository->countForApplication(campaignId), 1);
        QCOMPARE(campaignRepository->loadAllJobApplications().count(), 2);
    }
};

QTEST_GUILESS_MAIN(TestCampaignRemover)
#include "tst_CampaignRemover.moc"
