#pragma once

#include <QString>

// Words Moonlight shows when reading or laying out a document goes wrong.
// Every one says what to do now. They sit in a header so a test can read them.
namespace MoonlightNoticeText {

// The reason, then the step the reply suggested. A reply with no step of its
// own gets one here.
inline QString failureText(const QString &reason, const QString &suggestedNextStep)
{
    const QString nextStep = suggestedNextStep.trimmed().isEmpty()
        ? QStringLiteral("Press the button again in a minute. If it fails again, open "
                         "Settings and check the key for the brain you picked.")
        : suggestedNextStep.trimmed();
    return QStringLiteral("%1 %2").arg(reason, nextStep);
}

inline QString answerWasWrongShape()
{
    return QStringLiteral("Moonlight's answer wasn't in the shape Job Crush asked for. "
                          "Press the button again. If it happens twice, pick a "
                          "different brain in Settings.");
}

inline QString answerCouldNotBeRead()
{
    return QStringLiteral("Moonlight's answer couldn't be read. Press the button "
                          "again. If it happens twice, pick a different brain in "
                          "Settings.");
}

inline QString foundNothing()
{
    return QStringLiteral("Moonlight found no jobs or schools in that document, so "
                          "nothing was changed. Check that the document has jobs or "
                          "schooling in it, or add them by hand on the Experience and "
                          "Education tab.");
}

inline QString noWordsToRead(const QString &documentName)
{
    return QStringLiteral("There are no words in %1 for Moonlight to read. It may be a "
                          "scan. Drop in the original digital copy, or add the "
                          "entries by hand on the Experience and Education tab.")
        .arg(documentName);
}

inline QString noWordsToLayOut(const QString &documentName)
{
    return QStringLiteral("There are no words in %1 for Moonlight to lay out. It may "
                          "be a scan. Drop in the original digital copy, or use the "
                          "plain Word copy.")
        .arg(documentName);
}

inline QString sentNothingBack()
{
    return QStringLiteral("Moonlight sent nothing back. Press the button again. If it "
                          "happens twice, use the plain Word copy or pick a different "
                          "brain in Settings.");
}

inline QString answerCutOff(int wordsBack, int wordsSent)
{
    return QStringLiteral("Moonlight's answer was cut off: %1 words came back out of "
                          "%2. No file was made. Press the button again. If it is cut "
                          "off a second time, use the plain Word copy.")
        .arg(wordsBack).arg(wordsSent);
}

} // namespace MoonlightNoticeText
