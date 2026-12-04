#include <QTest>

#include "logic/aibrain/AiKeyShape.h"

// Tests for providerKindNameThatKeyLooksLike, which guesses a key's provider
// from how the key starts. These pin what Settings did before the code
// moved out of AiCredentialRosterViewModel.
class TestAiKeyShape : public QObject {
    Q_OBJECT

private slots:
    void eachKnownStartNamesItsProvider()
    {
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("sk-ant-api03-abc")),
                 QStringLiteral("anthropic"));
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("sk-or-v1-abc")),
                 QStringLiteral("openrouter"));
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("AIzaSyAbc")),
                 QStringLiteral("gemini"));
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("sk-proj-abc")),
                 QStringLiteral("openai"));
    }

    void spacesAroundTheKeyAreIgnored()
    {
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("  sk-ant-abc \n")),
                 QStringLiteral("anthropic"));
    }

    void anEmptyOrUnknownKeyNamesNoProvider()
    {
        QCOMPARE(providerKindNameThatKeyLooksLike(QString()), QString());
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("   ")), QString());
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("xai-abc")), QString());
        // Case matters, as it did before: "SK-ANT-" is not a known start.
        QCOMPARE(providerKindNameThatKeyLooksLike(QStringLiteral("SK-ANT-abc")), QString());
    }
};

QTEST_GUILESS_MAIN(TestAiKeyShape)
#include "tst_AiKeyShape.moc"
