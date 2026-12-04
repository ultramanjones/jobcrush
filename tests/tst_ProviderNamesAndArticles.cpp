#include <QTest>

#include "logic/PlainEnglish.h"
#include "logic/aibrain/AiCredential.h"

// Tests for the provider list and the "a" or "an" rule. Both lived in
// SettingsPage.qml before they moved to C++. These pin what the page did.
class TestProviderNamesAndArticles : public QObject {
    Q_OBJECT

private slots:
    void theProviderListMatchesTheOldSettingsTabs()
    {
        QCOMPARE(allAiProviderKindNames(),
                 QStringList({ QStringLiteral("anthropic"), QStringLiteral("openrouter"),
                               QStringLiteral("openai"), QStringLiteral("gemini"),
                               QStringLiteral("ollama") }));
    }

    void anComesBeforeALowercaseVowel()
    {
        QCOMPARE(indefiniteArticleFor(QStringLiteral("anthropic")), QStringLiteral("an"));
        QCOMPARE(indefiniteArticleFor(QStringLiteral("openai")), QStringLiteral("an"));
        QCOMPARE(indefiniteArticleFor(QStringLiteral("openrouter")), QStringLiteral("an"));
        QCOMPARE(indefiniteArticleFor(QStringLiteral("ollama")), QStringLiteral("an"));
    }

    void aComesBeforeEverythingElse()
    {
        QCOMPARE(indefiniteArticleFor(QStringLiteral("gemini")), QStringLiteral("a"));
        QCOMPARE(indefiniteArticleFor(QString()), QStringLiteral("a"));
        // The old QML pattern /^[aeiou]/ looked at lowercase letters only.
        QCOMPARE(indefiniteArticleFor(QStringLiteral("Anthropic")), QStringLiteral("a"));
    }
};

QTEST_GUILESS_MAIN(TestProviderNamesAndArticles)
#include "tst_ProviderNamesAndArticles.moc"
