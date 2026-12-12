#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/AppPreferences.h"

// Tests for AppPreferences, the saved choices behind the Settings page.
class TestAppPreferences : public QObject {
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

    void loadingTellsListenersThatTipsChanged()
    {
        QSettings().setValue(QStringLiteral("moonlight/tipsTurnedOn"), false);

        AppPreferences preferences;
        QSignalSpy tipsSpy(&preferences, &AppPreferences::moonlightTipsTurnedOnChanged);
        preferences.loadFromSettings();

        QVERIFY(!preferences.moonlightTipsAreTurnedOn());
        QCOMPARE(tipsSpy.count(), 1);
    }

private:
    QTemporaryDir settingsFolder;
};

QTEST_GUILESS_MAIN(TestAppPreferences)
#include "tst_AppPreferences.moc"
