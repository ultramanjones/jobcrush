#pragma once

#include <QString>

// DocumentFileSizeText
//
// Turns a file size in bytes into short text for the document list, such as
// "812 bytes", "54 KB" or "2.3 MB". Each step rounds down.
// Under a kilobyte: the exact byte count.
// Under a megabyte: whole kilobytes.
// Otherwise: whole megabytes, a point, then one digit for the tenths.
//
// The tenths digit: take the bytes left over past the whole megabytes, times
// 10, divided by the bytes in a megabyte. A tenth of a megabyte is not a
// whole number of bytes (104,857.6), so the code multiplies first and
// divides last. That keeps the math in whole numbers and still exact.
inline QString fileSizeTextFor(qint64 fileSizeBytes)
{
    const qint64 bytesPerKilobyte = 1024;
    const qint64 bytesPerMegabyte = 1024 * 1024;

    if (fileSizeBytes <= 0) {
        return QString();
    }
    if (fileSizeBytes < bytesPerKilobyte) {
        return QStringLiteral("%1 bytes").arg(fileSizeBytes);
    }
    if (fileSizeBytes < bytesPerMegabyte) {
        return QStringLiteral("%1 KB").arg(fileSizeBytes / bytesPerKilobyte);
    }
    return QStringLiteral("%1.%2 MB")
        .arg(fileSizeBytes / bytesPerMegabyte)
        .arg((fileSizeBytes % bytesPerMegabyte) * 10 / bytesPerMegabyte);
}
