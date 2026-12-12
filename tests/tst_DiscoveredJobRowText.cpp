#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "IsolatedTestSettings.h"
#include "logic/aibrain/AiBrain.h"
#include "logic/aibrain/AiBrainSoul.h"
#include "logic/aibrain/AiCredentialRoster.h"
#include "logic/jobscout/FollowedEmployerRoster.h"
#include "logic/jobscout/JobScout.h"
#include "logic/jobscout/JobSearchProfile.h"
#include "logic/jobscout/JobSourceRoster.h"
#include "logic/pipelines/JobPipelines.h"
#include "model/JobApplicationRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/JobPostingRepository.h"
#include "model/PostingSourceRepository.h"
#include "viewmodel/DiscoveredJobListViewModel.h"
#include "viewmodel/DiscoveredJobRowText.h"

// Tests for the words a Discoveries row shows about where a job came from.
//
// SourceDisplayNameRole is WHO BROUGHT THE JOB IN: "You" when the user added
// it, "Job Crush" when a sweep found it. PostingSourceDisplayNameRole is WHERE
// THE POSTING WAS READ: a board or site such as "Ashby". A row has both.
class TestDiscoveredJobRowText : public QObject {
    Q_OBJECT

private slots:
    // Reads the two roles from the real view model, not from the helper
    // functions. If the two roles ever return the same text again, this fails.
    void theViewModelGivesTheTwoRolesDifferentValues()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        useIsolatedTestSettings(folder);

        const QString databasePath = folder.filePath(QStringLiteral("test.db"));
        JobCrushDatabase database;
        QVERIFY(database.openAtFilePath(databasePath));
        JobPostingRepository postingRepository(database);
        PostingSourceRepository sourceRepository(database);
        JobApplicationRepository applicationRepository(database);

        AiCredentialRoster credentialRoster;
        AiBrainSoul soul(folder.filePath(QStringLiteral("soul")));
        AiBrain brain(credentialRoster, soul);
        JobSourceRoster sourceRoster;
        FollowedEmployerRoster employerRoster;
        JobSearchProfile searchProfile;
        JobScout jobScout(postingRepository, sourceRepository, sourceRoster, employerRoster,
                          searchProfile, brain, folder.path(), databasePath);
        JobPipelines pipelines(applicationRepository, postingRepository, sourceRepository);

        QSignalSpy rowsSpy(&jobScout, &JobScout::rowsReady);
        DiscoveredJobListViewModel viewModel(jobScout, pipelines);

        // Let the real, empty answer arrive first, so it cannot replace ours.
        QTRY_VERIFY(rowsSpy.count() >= 1);
        const int requestNumber = rowsSpy.last().at(0).toInt();

        ScoredJobPosting scored;
        scored.jobPosting.positionTitle = QStringLiteral("Qt Developer");
        scored.jobPosting.postingSource = QStringLiteral("ashby");
        scored.jobPosting.scoutSource = ScoutSourceText::You;
        DiscoveryRows rows;
        rows.scoredJobPostings.append(scored);
        emit jobScout.rowsReady(requestNumber, rows);
        QCOMPARE(viewModel.rowCount(), 1);

        const QModelIndex row = viewModel.index(0);
        const QVariant whoBroughtItIn =
            viewModel.data(row, DiscoveredJobListViewModel::SourceDisplayNameRole);
        const QVariant whereItWasRead =
            viewModel.data(row, DiscoveredJobListViewModel::PostingSourceDisplayNameRole);
        QCOMPARE(whoBroughtItIn.toString(), QStringLiteral("You"));
        QCOMPARE(whereItWasRead.toString(), QStringLiteral("Ashby"));
        QVERIFY(whoBroughtItIn != whereItWasRead);
    }

    void whoBroughtItInIsYouForAHandAddedJob()
    {
        JobPosting posting;
        posting.scoutSource = ScoutSourceText::You;
        posting.postingSource = QStringLiteral("ashby");
        QCOMPARE(whoBroughtItInTextFor(posting), QStringLiteral("You"));
    }

    void whoBroughtItInIsJobCrushForASweepFind()
    {
        JobPosting posting;
        posting.scoutSource = ScoutSourceText::Scout;
        posting.postingSource = QStringLiteral("ashby");
        QCOMPARE(whoBroughtItInTextFor(posting), QStringLiteral("Job Crush"));
    }

    void theBoardOrSiteTextNamesTheBoard()
    {
        JobPosting posting;
        posting.scoutSource = ScoutSourceText::Scout;
        posting.postingSource = QStringLiteral("ashby");
        QVERIFY(!boardOrSiteTextFor(posting).isEmpty());
        QVERIFY(boardOrSiteTextFor(posting) != QStringLiteral("Job Crush"));
    }

    void theBoardOrSiteTextIsEmptyWhenNothingWasRead()
    {
        JobPosting posting;
        posting.scoutSource = ScoutSourceText::You;
        QVERIFY(boardOrSiteTextFor(posting).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDiscoveredJobRowText)
#include "tst_DiscoveredJobRowText.moc"
