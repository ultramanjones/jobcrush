#include <QTest>

#include "logic/prodocs/AcademicTranscriptReader.h"

// Tests for AcademicTranscriptReader, which reads the school and the first
// and last term out of a transcript.
class TestAcademicTranscriptReader : public QObject {
    Q_OBJECT

private slots:
    void winterIsTheFirstTermOfItsYear()
    {
        // Winter 2001 is January to March 2001. It comes before Spring 2001
        // and long before Fall 2001.
        const QString transcriptText = QStringLiteral(
            "Lakeside State University\n"
            "Official Academic Transcript\n"
            "Winter 2001\n"
            "Spring 2001\n"
            "Fall 2001\n"
            "Winter 2002\n"
            "Spring 2002\n");

        const ParsedResumeInsights insights =
            AcademicTranscriptReader().parseTranscriptText(transcriptText);

        QCOMPARE(insights.educationRecords.count(), 1);
        QCOMPARE(insights.educationRecords.first().startDateText,
                 QStringLiteral("Winter 2001"));
        QCOMPARE(insights.educationRecords.first().endDateText,
                 QStringLiteral("Spring 2002"));
    }

    void fallIsStillTheLastTermOfItsYear()
    {
        const QString transcriptText = QStringLiteral(
            "Lakeside State University\n"
            "Official Academic Transcript\n"
            "Spring 2000\n"
            "Summer 2000\n"
            "Fall 2000\n");

        const ParsedResumeInsights insights =
            AcademicTranscriptReader().parseTranscriptText(transcriptText);

        QCOMPARE(insights.educationRecords.count(), 1);
        QCOMPARE(insights.educationRecords.first().startDateText,
                 QStringLiteral("Spring 2000"));
        QCOMPARE(insights.educationRecords.first().endDateText,
                 QStringLiteral("Fall 2000"));
    }
};

QTEST_GUILESS_MAIN(TestAcademicTranscriptReader)
#include "tst_AcademicTranscriptReader.moc"
