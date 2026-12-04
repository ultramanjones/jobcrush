#include <QTemporaryDir>
#include <QTest>

#include "model/JobApplicationRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/JobPostingRepository.h"
#include "model/StagedDocumentRepository.h"

// Tests for JobApplicationRepository, which saves the user's campaigns.
// Uses a database in a temporary folder, never the real one.
class TestJobApplicationRepository : public QObject {
    Q_OBJECT

private slots:
    void removingACampaignDeletesOnlyTheCampaignRow()
    {
        QTemporaryDir workFolder;
        QVERIFY(workFolder.isValid());
        JobCrushDatabase database;
        QVERIFY(database.openAtFilePath(workFolder.filePath(QStringLiteral("jobcrush.sqlite"))));

        JobPosting posting;
        posting.companyName = QStringLiteral("Acme");
        posting.positionTitle = QStringLiteral("Qt Developer");
        posting.discoveredTimestamp = QDateTime::currentDateTime();
        bool wasAlreadyKnown = false;
        JobPostingRepository postingRepository(database);
        QVERIFY(postingRepository.insertDiscoveryIfNew(posting, wasAlreadyKnown));

        JobApplicationRepository campaignRepository(database);
        JobApplication campaign;
        campaign.jobPostingId = posting.jobPostingId;
        campaign.targetedTimestamp = QDateTime::currentDateTime();
        QVERIFY(campaignRepository.insertJobApplication(campaign));

        // A second campaign, whose packet must be left alone.
        JobApplication otherCampaign = campaign;
        otherCampaign.jobApplicationId = 0;
        QVERIFY(campaignRepository.insertJobApplication(otherCampaign));

        StagedDocumentRepository packetRepository(database);
        StagedDocument coverLetter;
        coverLetter.jobApplicationId = campaign.jobApplicationId;
        coverLetter.documentKind = StagedDocumentKind::CoverLetter;
        coverLetter.markdownText = QStringLiteral("Dear Acme,");
        QVERIFY(packetRepository.insertStagedDocument(coverLetter));
        StagedDocument otherCoverLetter = coverLetter;
        otherCoverLetter.stagedDocumentId = 0;
        otherCoverLetter.jobApplicationId = otherCampaign.jobApplicationId;
        QVERIFY(packetRepository.insertStagedDocument(otherCoverLetter));

        QVERIFY(campaignRepository.removeJobApplication(campaign.jobApplicationId));

        // The repository deletes only its own row. Deleting the packet too is
        // CampaignRemover's job, in the Logic layer. See tst_CampaignRemover.
        QCOMPARE(packetRepository.countForApplication(campaign.jobApplicationId), 1);
        QCOMPARE(packetRepository.countForApplication(otherCampaign.jobApplicationId), 1);
        QCOMPARE(campaignRepository.loadAllJobApplications().count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestJobApplicationRepository)
#include "tst_JobApplicationRepository.moc"
