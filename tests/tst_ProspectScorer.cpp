#include <QDateTime>
#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/jobscout/JobSearchProfile.h"
#include "logic/jobscout/ClearanceDetector.h"
#include "logic/jobscout/ProspectScorer.h"

namespace {

// A posting with only the fields a scoring test cares about.
JobPosting postingWith(const QString &positionTitle,
                       const QString &descriptionText = QString(),
                       const QString &locationText = QString(),
                       bool isRemoteRole = false)
{
    JobPosting posting;
    posting.positionTitle = positionTitle;
    posting.fullDescriptionText = descriptionText;
    posting.locationText = locationText;
    posting.isRemoteRole = isRemoteRole;
    return posting;
}

} // namespace

// Tests for ProspectScorer, the arithmetic behind Top Prospects. No network,
// no AI, no window. If any of these fail, the ranking on Discoveries is wrong.
class TestProspectScorer : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(settingsFolder.isValid());
        useIsolatedTestSettings(settingsFolder);
    }

    void init()
    {
        QSettings().clear();
    }

    void aDirectTitleMatchBeatsAPartialOne()
    {
        JobSearchProfile profile;
        profile.setTargetJobTitles({ QStringLiteral("Qt Developer") });
        const ProspectScorer scorer(profile);

        const int directScore =
            scorer.scoreJobPosting(postingWith(QStringLiteral("Senior Qt Developer")))
                .matchScoreOutOfOneHundred;
        const int partialScore =
            scorer.scoreJobPosting(postingWith(QStringLiteral("Qt Software Engineer")))
                .matchScoreOutOfOneHundred;
        QCOMPARE(directScore, 40); // all of the title points
        QVERIFY(partialScore > 0);
        QVERIFY(directScore > partialScore);
    }

    void aGenericRoleWordAloneEarnsAlmostNothing()
    {
        JobSearchProfile profile;
        profile.setTargetJobTitles({ QStringLiteral("Qt Developer") });
        const ProspectScorer scorer(profile);

        const int qtScore =
            scorer.scoreJobPosting(postingWith(QStringLiteral("Qt Engineer")))
                .matchScoreOutOfOneHundred;
        const int javascriptScore =
            scorer.scoreJobPosting(postingWith(QStringLiteral("JavaScript Developer")))
                .matchScoreOutOfOneHundred;
        QVERIFY(qtScore > javascriptScore);
        QVERIFY(javascriptScore < 8);
    }

    void aTargetOfOnlyRoleWordsKeepsItsFullPartialPoints()
    {
        JobSearchProfile profile;
        profile.setTargetJobTitles({ QStringLiteral("Software Engineer") });
        const ProspectScorer scorer(profile);

        // Every word of the target is in the title, just in another order.
        // That is a good match, so it gets the full 35 partial points.
        const int reorderedScore =
            scorer.scoreJobPosting(postingWith(QStringLiteral("Engineer, Software")))
                .matchScoreOutOfOneHundred;
        QCOMPARE(reorderedScore, 35);

        // Only one of the two words matches, and it is a common role word.
        // That is a weak match, so the points are cut to a quarter: 17 / 4.
        for (const QString &weakTitle : { QStringLiteral("Sales Engineer"),
                                          QStringLiteral("Mechanical Engineer"),
                                          QStringLiteral("Software Sales Manager") }) {
            QCOMPARE(scorer.scoreJobPosting(postingWith(weakTitle)).matchScoreOutOfOneHundred,
                     4);
        }
    }

    void javaDoesNotMatchJavaScript()
    {
        JobSearchProfile profile;
        profile.setSkillKeywords({ QStringLiteral("Java") });
        const ProspectScorer scorer(profile);

        const ProspectMatchResult result = scorer.scoreJobPosting(
            postingWith(QStringLiteral("Web Developer"),
                        QStringLiteral("We use JavaScript and TypeScript.")));
        QCOMPARE(result.matchScoreOutOfOneHundred, 0);
    }

    // The first "java" here is inside "JavaScript". The second one is a whole
    // word and must still be found.
    void javaIsFoundAfterJavaScript()
    {
        JobSearchProfile profile;
        profile.setSkillKeywords({ QStringLiteral("Java") });
        const ProspectScorer scorer(profile);

        const ProspectMatchResult result = scorer.scoreJobPosting(
            postingWith(QStringLiteral("Web Developer"),
                        QStringLiteral("We use JavaScript on the front and Java on the back.")));
        QCOMPARE(result.matchScoreOutOfOneHundred, 35); // all of the skill points
    }

    void matchIsStrongFromSixtyAndFairFromThirty()
    {
        QCOMPARE(ProspectScorer::matchStrengthFor(60), ProspectMatchStrength::Strong);
        QCOMPARE(ProspectScorer::matchStrengthFor(59), ProspectMatchStrength::Fair);
        QCOMPARE(ProspectScorer::matchStrengthFor(30), ProspectMatchStrength::Fair);
        QCOMPARE(ProspectScorer::matchStrengthFor(29), ProspectMatchStrength::Weak);
    }

    void cPlusPlusMatchesEvenWithSymbols()
    {
        JobSearchProfile profile;
        profile.setSkillKeywords({ QStringLiteral("C++"), QStringLiteral("QML") });
        const ProspectScorer scorer(profile);

        const ProspectMatchResult result = scorer.scoreJobPosting(
            postingWith(QStringLiteral("Engineer"),
                        QStringLiteral("Strong C++, some QML.")));
        QCOMPARE(result.matchScoreOutOfOneHundred, 35); // 2 of 2 skills: all 35 points
        QVERIFY(result.matchReasons.join(QLatin1Char(' ')).contains(QStringLiteral("2 of your 2")));
    }

    void aSkillRepeatedCountsOnce()
    {
        JobSearchProfile profile;
        profile.setSkillKeywords({ QStringLiteral("Qt"), QStringLiteral("Python") });
        const ProspectScorer scorer(profile);

        const ProspectMatchResult result = scorer.scoreJobPosting(
            postingWith(QStringLiteral("Engineer"), QStringLiteral("Qt Qt Qt Qt Qt Qt")));
        QCOMPARE(result.matchScoreOutOfOneHundred, 17); // 1 of 2 skills: 35 * 1 / 2, rounded down
    }

    void aStateCodeMatchesOnlyAsAWholeWord()
    {
        JobSearchProfile profile;
        profile.addPreferredWorkLocation(QStringLiteral("PA"));
        const ProspectScorer scorer(profile);

        QCOMPARE(scorer.matchedWorkLocationFor(
                     postingWith(QStringLiteral("x"), {}, QStringLiteral("Pittsburgh, PA"))),
                 QStringLiteral("PA"));
        QVERIFY(scorer.matchedWorkLocationFor(
                    postingWith(QStringLiteral("x"), {}, QStringLiteral("Palo Alto, CA")))
                    .isEmpty());
    }

    void oneSharedWordIsNotTheSamePlace()
    {
        JobSearchProfile profile;
        profile.addPreferredWorkLocation(QStringLiteral("New York"));
        profile.addPreferredWorkLocation(QStringLiteral("Pittsburgh, PA"));
        const ProspectScorer scorer(profile);

        const auto placeFor = [&scorer](const QString &postingLocation) {
            return scorer.matchedWorkLocationFor(
                postingWith(QStringLiteral("x"), {}, postingLocation));
        };

        // "New" alone does not make New Jersey into New York.
        QVERIFY(placeFor(QStringLiteral("Newark, New Jersey")).isEmpty());
        // "PA" alone does not make Erie into Pittsburgh.
        QVERIFY(placeFor(QStringLiteral("Erie, PA")).isEmpty());
        // "York" alone does not make York, PA into New York.
        QVERIFY(placeFor(QStringLiteral("York, PA")).isEmpty());

        // The ways job sites write the same place still match.
        QCOMPARE(placeFor(QStringLiteral("New York, NY")), QStringLiteral("New York"));
        QCOMPARE(placeFor(QStringLiteral("Pittsburgh PA, USA")),
                 QStringLiteral("Pittsburgh, PA"));
        QCOMPARE(placeFor(QStringLiteral("Greater Pittsburgh Area")),
                 QStringLiteral("Pittsburgh, PA"));
    }

    void remoteAndPlacelessJobsAreAlwaysInsideTheSearchArea()
    {
        JobSearchProfile profile;
        profile.addPreferredWorkLocation(QStringLiteral("Pittsburgh"));
        const ProspectScorer scorer(profile);

        QVERIFY(scorer.jobPostingIsInsideSearchArea(
            postingWith(QStringLiteral("x"), {}, QStringLiteral("Berlin"), true)));
        QVERIFY(scorer.jobPostingIsInsideSearchArea(postingWith(QStringLiteral("x"))));
        QVERIFY(!scorer.jobPostingIsInsideSearchArea(
            postingWith(QStringLiteral("x"), {}, QStringLiteral("Houston, TX"))));
    }

    void noPlacesNamedMeansNothingIsFiltered()
    {
        JobSearchProfile profile;
        const ProspectScorer scorer(profile);
        QVERIFY(scorer.jobPostingIsInsideSearchArea(
            postingWith(QStringLiteral("x"), {}, QStringLiteral("Houston, TX"))));
    }

    void remoteOnlyHalvesAnOnSiteJobButKeepsIt()
    {
        JobSearchProfile profile;
        profile.setTargetJobTitles({ QStringLiteral("Qt Developer") });
        profile.setRemoteRolesOnly(true);
        const ProspectScorer scorer(profile);

        const ProspectMatchResult onSite = scorer.scoreJobPosting(
            postingWith(QStringLiteral("Qt Developer"), {}, QStringLiteral("Austin, TX")));
        QCOMPARE(onSite.matchScoreOutOfOneHundred, 20); // 40 title points, halved
        QVERIFY(onSite.matchReasons.contains(QStringLiteral("Not listed as remote")));
    }

    void payInThousandsIsReadAsThousands()
    {
        JobSearchProfile profile;
        profile.setMinimumAcceptableSalary(120000);
        const ProspectScorer scorer(profile);

        JobPosting posting = postingWith(QStringLiteral("x"));
        // The top of the range reaches the floor: all 5 pay points. A range
        // that stays under the floor earns none.
        posting.salaryText = QStringLiteral("$110k - $130k");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 5);

        posting.salaryText = QStringLiteral("$90,000 - $110,000");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 0);
    }

    void hourlyPayIsReadAsAYearOfFullTimeHours()
    {
        JobSearchProfile profile;
        profile.setMinimumAcceptableSalary(90000);
        const ProspectScorer scorer(profile);

        JobPosting posting = postingWith(QStringLiteral("x"));
        // $45 an hour for 2080 hours is $93,600 a year. That meets $90,000.
        posting.salaryText = QStringLiteral("$45/hour");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 5);

        posting.salaryText = QStringLiteral("$40 - $45 per hour");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 5);

        posting.salaryText = QStringLiteral("$45/hr");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 5);

        // $40 an hour is $83,200 a year. That does not meet $90,000.
        posting.salaryText = QStringLiteral("$40 hourly");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 0);
    }

    void aYearlyFigureNearTheWordHourStaysYearly()
    {
        // The minimum is $100,000. If these were read as hourly, they would
        // be times 2080 and far over it. They are yearly pay, so they stay
        // under it and earn no pay points.
        JobSearchProfile profile;
        profile.setMinimumAcceptableSalary(100000);
        const ProspectScorer scorer(profile);

        JobPosting posting = postingWith(QStringLiteral("x"));
        posting.salaryText = QStringLiteral("$90,000 per year, 40 hours per week");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 0);

        posting.salaryText = QStringLiteral("$80,000 - $95,000 (hourly)");
        QCOMPARE(scorer.scoreJobPosting(posting).matchScoreOutOfOneHundred, 0);
    }

    void aFreshPostingScoresHigherThanAStaleOne()
    {
        JobSearchProfile profile;
        const ProspectScorer scorer(profile);

        JobPosting fresh = postingWith(QStringLiteral("x"));
        fresh.postedTimestamp = QDateTime::currentDateTime();
        JobPosting stale = postingWith(QStringLiteral("x"));
        stale.postedTimestamp = QDateTime::currentDateTime().addDays(-60);

        // Posted today: all 5 freshness points. Sixty days old: none.
        QCOMPARE(scorer.scoreJobPosting(fresh).matchScoreOutOfOneHundred, 5);
        QCOMPARE(scorer.scoreJobPosting(stale).matchScoreOutOfOneHundred, 0);
    }

    // ClearanceDetector lives beside the scorer and is tested here with it.
    void clearanceIsFlaggedFromTitleOrDescription()
    {
        JobPosting secretJob;
        secretJob.positionTitle = QStringLiteral("Embedded C++ Engineer");
        secretJob.fullDescriptionText =
            QStringLiteral("Must be able to obtain a DoD Secret clearance.");
        QVERIFY(ClearanceDetector::asksForClearance(secretJob));

        JobPosting tsJob;
        tsJob.positionTitle = QStringLiteral("Qt Developer (TS/SCI)");
        QVERIFY(ClearanceDetector::asksForClearance(tsJob));

        JobPosting plainJob;
        plainJob.positionTitle = QStringLiteral("Qt Developer");
        plainJob.fullDescriptionText = QStringLiteral("Build QML screens for robots.");
        QVERIFY(!ClearanceDetector::asksForClearance(plainJob));
    }

private:
    QTemporaryDir settingsFolder;
};

QTEST_GUILESS_MAIN(TestProspectScorer)
#include "tst_ProspectScorer.moc"
