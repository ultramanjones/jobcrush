#include <QTest>

#include "logic/prodocs/ResumeInsightParser.h"

// Tests for ResumeInsightParser, which reads jobs, schooling and skills out
// of resume text. No network, no AI, no window.
class TestResumeInsightParser : public QObject {
    Q_OBJECT

private slots:
    void aRoleWordInsideALongerWordIsNotARole()
    {
        // "Leadership" holds the letters "lead", but it is not the word
        // "lead". So this line names an employer and a job title.
        const QString resumeText = QStringLiteral(
            "EXPERIENCE\n"
            "Leadership Institute | Software Engineer   2016 - 2019\n");

        const ParsedResumeInsights insights =
            ResumeInsightParser().parseResumeText(resumeText);

        QCOMPARE(insights.workExperiences.count(), 1);
        QCOMPARE(insights.workExperiences.first().employerName,
                 QStringLiteral("Leadership Institute"));
        QCOMPARE(insights.workExperiences.first().roleTitle,
                 QStringLiteral("Software Engineer"));
    }

    void aWholeRoleWordIsStillARole()
    {
        const QString resumeText = QStringLiteral(
            "EXPERIENCE\n"
            "Acme Robotics | Team Lead   2016 - 2019\n");

        const ParsedResumeInsights insights =
            ResumeInsightParser().parseResumeText(resumeText);

        QCOMPARE(insights.workExperiences.count(), 1);
        QCOMPARE(insights.workExperiences.first().roleTitle, QStringLiteral("Team Lead"));
    }
};

QTEST_GUILESS_MAIN(TestResumeInsightParser)
#include "tst_ResumeInsightParser.moc"
