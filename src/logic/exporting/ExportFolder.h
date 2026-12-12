#pragma once

#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>

#include "../AppPreferences.h"

// ExportFolder
//
// The one place Job Crush writes the files it makes: exported packets, and
// documents converted from one format to another.
//
// It lived inside StagingPacketViewModel until ProDocs needed the same answer.
// Two screens deciding separately where the app's output goes is two screens
// that will eventually disagree, and the user is the one who then cannot find
// their file.
namespace ExportFolder {

// The user's choice when they have made one. Otherwise Documents/Job Crush
// Packets, and if there is no Documents folder at all, a folder beside the
// app's own data.
inline QString folderJobCrushWritesTo(const AppPreferences &preferences,
                                      const QString &applicationDataFolderPath)
{
    const QString chosenFolderPath = preferences.exportFolderPath();
    if (!chosenFolderPath.trimmed().isEmpty()) {
        return chosenFolderPath;
    }

    const QString documentsFolderPath =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsFolderPath.isEmpty()) {
        return QDir(applicationDataFolderPath).filePath(QStringLiteral("packets"));
    }
    return QDir(documentsFolderPath).filePath(QStringLiteral("Job Crush Packets"));
}

// Where one application packet is exported. The job's own folder in Active
// Jobs when it has one, so the resume and cover letter sit with the job's
// JobQuest.txt. Pass an empty jobFolderPath when the job has no folder. Then
// it is the export folder from Settings, as folderJobCrushWritesTo says.
inline QString folderForPacket(const QString &jobFolderPath,
                               const AppPreferences &preferences,
                               const QString &applicationDataFolderPath)
{
    if (!jobFolderPath.isEmpty()) {
        return jobFolderPath;
    }
    return folderJobCrushWritesTo(preferences, applicationDataFolderPath);
}

// The file name for one exported packet, with no extension: "Company -
// Position". "Application packet" when both are empty, or when nothing is
// left after the cleanup below.
inline QString packetFileNameFor(const QString &companyName, const QString &positionTitle)
{
    QString fileName = QStringLiteral("%1 - %2").arg(companyName, positionTitle).trimmed();
    if (fileName == QStringLiteral("-")) {
        fileName = QStringLiteral("Application packet");
    }

    // Windows refuses these characters in a file name. The pattern is one
    // character class holding < > : " / and a backslash, then | ? *, then
    // every control character from code 0 to code 31. The backslash is
    // written four times over because both C++ and the pattern need it
    // escaped.
    static const QRegularExpression charactersAFilesystemRefuses(
        QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1F]"));
    fileName.remove(charactersAFilesystemRefuses);
    fileName = fileName.simplified();

    return fileName.isEmpty() ? QStringLiteral("Application packet") : fileName;
}

} // namespace ExportFolder
