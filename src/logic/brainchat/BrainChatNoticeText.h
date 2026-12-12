#pragma once

#include <QString>

// Words the Moonlight chat shows when an answer fails. Every one says what to
// do now. They sit in a header so a test can read them.
namespace BrainChatNoticeText {

// The reason, then the step the reply suggested. A reply with no step of its
// own gets one here.
inline QString answerFailedText(const QString &reason, const QString &suggestedNextStep)
{
    const QString nextStep = suggestedNextStep.trimmed().isEmpty()
        ? QStringLiteral("Send your message again in a minute. If it fails again, "
                         "open Settings and check the key for the brain you picked.")
        : suggestedNextStep.trimmed();
    return QStringLiteral("Moonlight could not answer: %1 %2").arg(reason, nextStep);
}

inline QString providerWentAwayText()
{
    return QStringLiteral("The AI provider went away before the request could start. "
                          "Open Settings, check that a brain is picked and its key is "
                          "saved, then send your message again.");
}

} // namespace BrainChatNoticeText
