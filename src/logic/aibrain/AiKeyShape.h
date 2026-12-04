#pragma once

#include <QString>

// AiKeyShape
//
// Works out which AI provider a pasted key looks like it belongs to, from
// how the key starts. Settings uses this to warn when a key is pasted into
// the wrong provider's slot. It only warns. It never blocks the add.
//
// No state, so it stays header-only.

// Returns the provider's storage name ("anthropic", "openrouter", "gemini",
// "openai") that the key looks like it belongs to. Returns an empty string
// when the key is empty or its start is not one we know. Key prefixes change
// over time, so an unknown start is not an error.
//
// Order matters: "sk-ant-" and "sk-or-" also start with "sk-", so they are
// checked before the plain "sk-" that OpenAI uses.
inline QString providerKindNameThatKeyLooksLike(const QString &candidateKey)
{
    const QString trimmedCandidateKey = candidateKey.trimmed();
    if (trimmedCandidateKey.startsWith(QStringLiteral("sk-ant-"))) {
        return QStringLiteral("anthropic");
    }
    if (trimmedCandidateKey.startsWith(QStringLiteral("sk-or-"))) {
        return QStringLiteral("openrouter");
    }
    if (trimmedCandidateKey.startsWith(QStringLiteral("AIza"))) {
        return QStringLiteral("gemini");
    }
    if (trimmedCandidateKey.startsWith(QStringLiteral("sk-"))) {
        return QStringLiteral("openai");
    }
    return QString();
}
