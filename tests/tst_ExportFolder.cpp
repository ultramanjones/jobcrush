#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/AppPreferences.h"
#include "logic/exporting/ExportFolder.h"

// Tests for ExportFolder: where an exported packet goes, and its file name.
// These pin what StagingPacketViewModel did before the code moved here.
class TestExportFolder : public QObject {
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

    void aFileNameIsCompanyThenPosition()
    {
        QCOMPARE(ExportFolder::packetFileNameFor(QStringLiteral("Acme"),
                                                 QStringLiteral("Qt Developer")),
                 QStringLiteral("Acme - Qt Developer"));
    }

    void charactersWindowsRefusesAreRemoved()
    {
        QCOMPARE(ExportFolder::packetFileNameFor(QStringLiteral("A/B: \"Co\""),
                                                 QStringLiteral("C++ <Lead>? *|\\")),
                 QStringLiteral("AB Co - C++ Lead"));
    }

    void noCompanyAndNoPositionGivesApplicationPacket()
    {
        QCOMPARE(ExportFolder::packetFileNameFor(QString(), QString()),
                 QStringLiteral("Application packet"));
        QCOMPARE(ExportFolder::packetFileNameFor(QStringLiteral("///"), QStringLiteral("??")),
                 QStringLiteral("-"));
        QCOMPARE(ExportFolder::packetFileNameFor(QStringLiteral(""), QStringLiteral("Qt")),
                 QStringLiteral("- Qt"));
    }

    void theJobsOwnFolderWinsWhenItHasOne()
    {
        AppPreferences preferences;
        preferences.setExportFolderPath(QStringLiteral("/chosen/folder"));
        QCOMPARE(ExportFolder::folderForPacket(QStringLiteral("/active/Acme - Qt"),
                                               preferences, QStringLiteral("/appdata")),
                 QStringLiteral("/active/Acme - Qt"));
    }

    void withNoJobFolderTheSettingsFolderIsUsed()
    {
        AppPreferences preferences;
        preferences.setExportFolderPath(QStringLiteral("/chosen/folder"));
        QCOMPARE(ExportFolder::folderForPacket(QString(), preferences,
                                               QStringLiteral("/appdata")),
                 QStringLiteral("/chosen/folder"));
    }

private:
    QTemporaryDir settingsFolder;
};

QTEST_GUILESS_MAIN(TestExportFolder)
#include "tst_ExportFolder.moc"
