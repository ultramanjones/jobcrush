#pragma once

#include <QString>
#include <QStringList>

// AiProviderKind
//
// The AI vendors AIBrain knows how to speak to. The roster can hold
// credentials for any of them. Whether a provider class exists for a kind is
// a separate question that AiBrain::providerFor answers. Today all five have
// one. Stored in settings as human-readable text, the same as the database.
enum class AiProviderKind {
    Anthropic,
    OpenRouter,
    OpenAi,
    Gemini,
    Ollama
};

// Converts an AiProviderKind to the exact text stored in settings
// (and shown, capitalized properly elsewhere, in the UI).
inline QString aiProviderKindToStorageText(AiProviderKind providerKind)
{
    switch (providerKind) {
    case AiProviderKind::Anthropic:  return QStringLiteral("anthropic");
    case AiProviderKind::OpenRouter: return QStringLiteral("openrouter");
    case AiProviderKind::OpenAi:     return QStringLiteral("openai");
    case AiProviderKind::Gemini:     return QStringLiteral("gemini");
    case AiProviderKind::Ollama:     return QStringLiteral("ollama");
    }
    return QStringLiteral("anthropic"); // never reached; keeps the compiler from warning
}

// Converts stored text back to an AiProviderKind.
// Unknown text falls back to Anthropic rather than crashing.
inline AiProviderKind aiProviderKindFromStorageText(const QString &storageText)
{
    if (storageText == QStringLiteral("openrouter")) return AiProviderKind::OpenRouter;
    if (storageText == QStringLiteral("openai"))     return AiProviderKind::OpenAi;
    if (storageText == QStringLiteral("gemini"))     return AiProviderKind::Gemini;
    if (storageText == QStringLiteral("ollama"))     return AiProviderKind::Ollama;
    return AiProviderKind::Anthropic;
}

// The storage name of every provider, in the order Settings shows their
// tabs: anthropic, openrouter, openai, gemini, ollama.
inline QStringList allAiProviderKindNames()
{
    return {
        aiProviderKindToStorageText(AiProviderKind::Anthropic),
        aiProviderKindToStorageText(AiProviderKind::OpenRouter),
        aiProviderKindToStorageText(AiProviderKind::OpenAi),
        aiProviderKindToStorageText(AiProviderKind::Gemini),
        aiProviderKindToStorageText(AiProviderKind::Ollama),
    };
}

// AiCredential
//
// One entry in the credential roster: a key for one provider, kept in a list
// beside the other keys (Hermes-style). Pure data.
//
// How users sign in: an API key always works, so it is the baseline.
// OAuth ("Sign in with ChatGPT" and friends) slots in beside it later as a
// second credential source feeding this same struct — verified 2026-08-21:
// OpenAI's program is a closed beta (six named partners, no open enrollment),
// so the OAuth strategy stays a designed-for seam, not built yet.
struct AiCredential {
    AiProviderKind providerKind = AiProviderKind::Anthropic;
    QString secretKey;                    // the API key itself
    QString displayLabel;                 // the user's name for it: "personal key", "work key"
    bool isEnabled = true;                // disabled keys stay in the roster but are never used
};
