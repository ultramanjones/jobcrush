#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/jobscout/CompanyList.h"
#include "logic/jobscout/FollowedEmployerRoster.h"

namespace {

CompanyListEntry companyWithLink(const QString &companyName, const QString &followLink)
{
    CompanyListEntry entry;
    entry.companyName = companyName;
    entry.followLink = followLink;
    return entry;
}

} // namespace

// Tests for FollowedEmployerRoster, the companies the user is watching. No
// network. Saves go to a temporary settings file.
class TestFollowedEmployerRoster : public QObject {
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

    void aBoardThatCannotBeReadIsNotCalledAlreadyOnTheList()
    {
        CompanyList companyList;
        companyList.companies = {
            companyWithLink(QStringLiteral("Acme"),
                            QStringLiteral("https://boards.greenhouse.io/acme/jobs/4055")),
            // Workable is a board Job Crush knows but cannot read yet.
            companyWithLink(QStringLiteral("Bolt"),
                            QStringLiteral("https://apply.workable.com/bolt/j/ABC123DEF/")),
        };

        FollowedEmployerRoster roster;
        const QString sentence = roster.followEveryReadableCompanyOn(companyList);

        QCOMPARE(roster.followedEmployerCount(), 1);
        QVERIFY2(!sentence.contains(QStringLiteral("already on your list")),
                 qPrintable(sentence));
    }

    void aCompanyWatchedBeforeIsCalledAlreadyOnTheList()
    {
        CompanyList companyList;
        companyList.companies = {
            companyWithLink(QStringLiteral("Acme"),
                            QStringLiteral("https://boards.greenhouse.io/acme/jobs/4055")),
        };

        FollowedEmployerRoster roster;
        roster.followEveryReadableCompanyOn(companyList);
        const QString sentence = roster.followEveryReadableCompanyOn(companyList);

        QCOMPARE(roster.followedEmployerCount(), 1);
        QVERIFY2(sentence.contains(QStringLiteral("1 were already on your list")),
                 qPrintable(sentence));
    }

private:
    QTemporaryDir settingsFolder;
};

QTEST_GUILESS_MAIN(TestFollowedEmployerRoster)
#include "tst_FollowedEmployerRoster.moc"
