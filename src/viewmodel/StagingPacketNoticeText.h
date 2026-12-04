#pragma once

#include <QString>

// Next steps the Staging page shows after a failed save. They sit in a header
// so a test can read them.
namespace StagingPacketNoticeText {

inline QString couldNotRecordTickNextStep()
{
    return QStringLiteral("Click the box again. If it fails again, close Job Crush and "
                          "open it again.");
}

inline QString couldNotRemovePieceNextStep()
{
    return QStringLiteral("Click the × again. If it fails again, close Job Crush and "
                          "open it again.");
}

inline QString couldNotAddPieceNextStep()
{
    return QStringLiteral("Add the note again. If it fails again, close Job Crush and "
                          "open it again.");
}

} // namespace StagingPacketNoticeText
