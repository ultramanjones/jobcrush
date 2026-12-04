#include <QTest>

#include "logic/jobscout/UrlCanonicalizer.h"

// Tests for UrlCanonicalizer, which turns a job link into one stable form so
// two links to the same job compare equal.
class TestUrlCanonicalizer : public QObject {
    Q_OBJECT

private slots:
    void trackingTagsAreStillDropped()
    {
        const UrlCanonicalizer canonicalizer;
        QVERIFY(canonicalizer.sameJob(
            QStringLiteral("https://boards.greenhouse.io/acme/jobs/4055?gh_src=abc123"),
            QStringLiteral("http://www.boards.greenhouse.io/acme/jobs/4055/#app")));
    }

    void greenhouseJobIdsAreKept()
    {
        // Some company career pages show a Greenhouse job with only gh_jid
        // to say which job it is. Two different ids are two different jobs.
        const UrlCanonicalizer canonicalizer;
        QVERIFY(!canonicalizer.sameJob(
            QStringLiteral("https://careers.acme.com/jobs?gh_jid=4055"),
            QStringLiteral("https://careers.acme.com/jobs?gh_jid=7781")));
    }

    void ashbyJobIdsAreKept()
    {
        const UrlCanonicalizer canonicalizer;
        QVERIFY(!canonicalizer.sameJob(
            QStringLiteral("https://acme.com/careers?ashby_jid=1a2b"),
            QStringLiteral("https://acme.com/careers?ashby_jid=9z8y")));
    }
};

QTEST_GUILESS_MAIN(TestUrlCanonicalizer)
#include "tst_UrlCanonicalizer.moc"
