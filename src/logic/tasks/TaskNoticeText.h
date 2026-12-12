#pragma once

#include <QString>

// Words the Staging page shows when a task goes wrong. Every one says what
// to do now. They sit in a header so a test can read them.
namespace TaskNoticeText {

// The brain did not start. The user has to pick one in Settings.
inline QString brainNotActiveNextStep()
{
    return QStringLiteral("Open Settings, pick one brain, and add its key. Then press "
                          "the button again.");
}

// A task failed and the brain gave no advice of its own.
inline QString failedWithNoAdviceNextStep()
{
    return QStringLiteral("Press the button again in a minute. If it fails again, open "
                          "Settings and check the key for the brain you picked.");
}

// The draft came back but could not be saved.
inline QString couldNotFileDraftNextStep()
{
    return QStringLiteral("Copy the text out of the panel now, so you keep it. Then "
                          "press the button again.");
}

inline QString couldNotMoveToAppliedText()
{
    return QStringLiteral("Job Crush couldn't move that card to Applied. Nothing was "
                          "lost. Open the board and drag the card to Applied yourself.");
}

inline QString markedAsSentText()
{
    return QStringLiteral("Marked as sent. The card moved to Applied and the date is "
                          "stamped on it. Look for it in the Applied column on the "
                          "board.");
}

} // namespace TaskNoticeText
