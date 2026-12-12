#pragma once

#include <QString>

// PlainEnglish
//
// Small rules of English that the app's sentences need. No state, so it
// stays header-only.

// "a" or "an" for the word that follows it. The rule only looks at the first
// letter: "an" before a lowercase a, e, i, o or u, and "a" before anything
// else. So it is "an anthropic key" but "a gemini key". It does not know
// about words like "hour" or "user", and it treats a capital vowel as a
// consonant. The words it is used on today are lowercase provider names.
inline QString indefiniteArticleFor(const QString &followingWord)
{
    static const QString lowercaseVowels = QStringLiteral("aeiou");
    if (!followingWord.isEmpty() && lowercaseVowels.contains(followingWord.at(0))) {
        return QStringLiteral("an");
    }
    return QStringLiteral("a");
}
