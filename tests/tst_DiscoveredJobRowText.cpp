#include <QTest>

#include "viewmodel/DiscoveredJobRowText.h"

// Tests for the words a Discoveries row shows about where a job came from.
class TestDiscoveredJobRowText : public QObject {
    Q_OBJECT

private slots:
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
