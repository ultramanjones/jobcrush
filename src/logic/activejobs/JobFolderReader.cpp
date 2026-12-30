#include "JobFolderReader.h"

#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <filesystem>
#include <system_error>

#include "OlderJobFolderReader.h"

namespace {

// The longest name a new job folder gets. A long folder name makes every path
// inside it long, and many Windows programs refuse a path over 260 characters.
constexpr int longestFolderNameLength = 80;

// The least time between two progressMade signals. Ten a second is enough for
// a progress bar to move smoothly.
constexpr qint64 millisecondsBetweenProgressReports = 100;

// True when a folder holds a job: a JobQuest.txt, or the older HOW TO APPLY.txt.
bool isJobFolder(const QDir &folder)
{
    return folder.exists(JobQuestFile::FileName)
           || folder.exists(OlderJobFolderReader::HowToApplyFileName);
}

// Copies a folder and everything in it. Never overwrites: the target is
// always a folder that did not exist a moment ago.
bool copyFolder(const QString &sourceFolderPath, const QString &targetFolderPath)
{
    QDir sourceFolder(sourceFolderPath);
    if (!QDir().mkpath(targetFolderPath)) {
        qWarning().noquote() << QStringLiteral(
            "JobFolderReader copyFolder: could not make folder \"%1\" — mkpath failed")
                .arg(targetFolderPath);
        return false;
    }
    // Walks every file and folder below the source, at any depth. Each one
    // goes to the same place below the target. A folder is made before the
    // files in it, because the walk reaches a folder before its contents.
    QDirIterator everyEntry(sourceFolderPath,
                            QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
                            QDirIterator::Subdirectories);
    while (everyEntry.hasNext()) {
        const QString sourcePath = everyEntry.next();
        const QString relativePath = sourceFolder.relativeFilePath(sourcePath);
        const QString targetPath = QDir(targetFolderPath).filePath(relativePath);
        if (everyEntry.fileInfo().isDir()) {
            if (!QDir().mkpath(targetPath)) {
                qWarning().noquote() << QStringLiteral(
                    "JobFolderReader copyFolder: could not make folder \"%1\" — mkpath "
                    "failed").arg(targetPath);
                return false;
            }
        } else if (!QFile::copy(sourcePath, targetPath)) {
            qWarning().noquote() << QStringLiteral(
                "JobFolderReader copyFolder: could not copy \"%1\" to \"%2\" — QFile::copy "
                "failed").arg(sourcePath, targetPath);
            return false;
        }
    }
    return true;
}

} // namespace

JobFolderReader::JobFolderReader(QObject *parent)
    : QObject(parent)
{
}

QString JobFolderReader::copyingStepText()
{
    return QStringLiteral("Copying job folders");
}

QString JobFolderReader::readingStepText()
{
    return QStringLiteral("Reading job folders");
}

QString JobFolderReader::folderNameWindowsAccepts(const QString &wantedName)
{
    // The characters Windows refuses in a name: < > : " / \ | ? * and the
    // control characters 0 to 31. Each one becomes a space.
    static const QRegularExpression refusedCharacters(
        QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1F]"));
    QString cleanName = wantedName;
    cleanName.replace(refusedCharacters, QStringLiteral(" "));
    // Runs of spaces become one space, and the ends are trimmed.
    cleanName = cleanName.simplified();
    if (cleanName.size() > longestFolderNameLength) {
        cleanName = cleanName.left(longestFolderNameLength).trimmed();
    }
    while (cleanName.endsWith(QLatin1Char('.')) || cleanName.endsWith(QLatin1Char(' '))) {
        cleanName.chop(1);
    }
    if (cleanName.isEmpty()) {
        cleanName = QStringLiteral("Job");
    }
    return cleanName;
}

bool JobFolderReader::canListFolder(const QString &folderPath)
{
    // directory_iterator opens the folder and reports an error when the
    // folder is missing or the system refuses.
    std::error_code listingError;
    const std::filesystem::directory_iterator firstEntry(
        QFileInfo(folderPath).filesystemAbsoluteFilePath(), listingError);
    return !listingError;
}

bool JobFolderReader::writeQuestFile(const QString &jobFolderPath, const QString &fileText,
                                     QDateTime &fileChangedTimestamp)
{
    const QString questFilePath = QDir(jobFolderPath).filePath(JobQuestFile::FileName);
    QSaveFile questFile(questFilePath);
    if (!questFile.open(QIODevice::WriteOnly)
            || questFile.write(fileText.toUtf8()) < 0
            || !questFile.commit()) {
        qWarning().noquote() << QStringLiteral(
            "JobFolderReader::writeQuestFile: could not write \"%1\" — %2")
                .arg(questFilePath, questFile.errorString());
        return false;
    }
    // A fresh QFileInfo. QFileInfo remembers what it read, and a remembered
    // time is how a change gets missed.
    fileChangedTimestamp = QFileInfo(questFilePath).lastModified();
    return true;
}

void JobFolderReader::readEveryJobFolder(int requestNumber,
                                         const JobFolderLookRequest &request)
{
    JobFolderLookResult lookResult;
    lookResult.activeJobsFolderPath = request.activeJobsFolderPath;
    lastProgressMilliseconds = 0;

    using FolderState = JobFolderLookResult::ActiveJobsFolderState;

    // The folder is gone, and cards depend on it. Nothing is made, copied or
    // read. The folder that holds it is watched instead, so Job Crush looks
    // again when something in there changes, such as the folder coming back.
    if (request.cardsAlreadyHaveFolders && !QDir(request.activeJobsFolderPath).exists()) {
        qWarning().noquote() << QStringLiteral(
            "JobFolderReader::readEveryJobFolder: the Active Jobs folder \"%1\" is missing")
                .arg(request.activeJobsFolderPath);
        lookResult.folderState = FolderState::IsMissing;
        const QString parentFolderPath =
            QFileInfo(QDir::cleanPath(request.activeJobsFolderPath)).absolutePath();
        if (QDir(parentFolderPath).exists()) {
            lookResult.pathsToWatch.append(parentFolderPath);
        }
        if (!request.importFromFolderPath.isEmpty()) {
            lookResult.importOutcome.importWasAsked = true;
            lookResult.importOutcome.refusalSentence = QStringLiteral(
                "Your Active Jobs folder is missing, so nothing was copied. Put it back, "
                "or pick a different Active Jobs folder above, then import again.");
        }
        emit everyJobFolderRead(requestNumber, lookResult);
        return;
    }

    if (!QDir().mkpath(request.activeJobsFolderPath)) {
        qWarning().noquote() << QStringLiteral(
            "JobFolderReader::readEveryJobFolder: could not make the Active Jobs folder "
            "\"%1\" — mkpath failed").arg(request.activeJobsFolderPath);
        lookResult.folderState = FolderState::CouldNotBeMade;
        if (!request.importFromFolderPath.isEmpty()) {
            lookResult.importOutcome.importWasAsked = true;
            lookResult.importOutcome.refusalSentence = QStringLiteral(
                "Job Crush could not make your Active Jobs folder, so nothing was "
                "copied. Pick a different Active Jobs folder above, then import again.");
        }
        emit everyJobFolderRead(requestNumber, lookResult);
        return;
    }

    if (!request.importFromFolderPath.isEmpty()) {
        lookResult.importOutcome = copyJobFoldersIn(requestNumber, request);
    }

    if (!canListFolder(request.activeJobsFolderPath)) {
        qWarning().noquote() << QStringLiteral(
            "JobFolderReader::readEveryJobFolder: could not list the Active Jobs folder \"%1\"")
                .arg(request.activeJobsFolderPath);
        lookResult.folderState = FolderState::CouldNotBeRead;
        lookResult.pathsToWatch.append(QDir(request.activeJobsFolderPath).absolutePath());
        emit everyJobFolderRead(requestNumber, lookResult);
        return;
    }

    const QDir activeJobsFolder(request.activeJobsFolderPath);
    const QStringList folderNames =
        activeJobsFolder.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    lookResult.pathsToWatch.append(activeJobsFolder.absolutePath());
    for (int folderIndex = 0; folderIndex < folderNames.count(); ++folderIndex) {
        const QString &folderName = folderNames.at(folderIndex);
        const JobFolderReading reading = readOneJobFolder(
            request.activeJobsFolderPath, folderName, request.knownFileTimestamps);
        lookResult.readings.append(reading);

        // Three kinds of path are watched: the Active Jobs folder itself, so a
        // new job folder is seen; each job folder, so a new JobQuest.txt is
        // seen; and each JobQuest.txt, so an edit to it is seen.
        const QDir jobFolder(activeJobsFolder.filePath(folderName));
        lookResult.pathsToWatch.append(jobFolder.absolutePath());
        if (reading.whatWasFound != JobFolderReading::WhatWasFound::QuestFileMissing
                && reading.whatWasFound != JobFolderReading::WhatWasFound::OlderLayoutOnly) {
            lookResult.pathsToWatch.append(jobFolder.filePath(JobQuestFile::FileName));
        }

        reportProgress(requestNumber, readingStepText(), folderIndex + 1, folderNames.count());
    }

    emit everyJobFolderRead(requestNumber, lookResult);
}

JobFolderReading JobFolderReader::readOneJobFolder(
    const QString &activeJobsFolderPath, const QString &folderName,
    const QHash<QString, QDateTime> &knownFileTimestamps) const
{
    JobFolderReading reading;
    reading.folderName = folderName;

    const QDir jobFolder(QDir(activeJobsFolderPath).filePath(folderName));
    const QString questFilePath = jobFolder.filePath(JobQuestFile::FileName);

    const QFileInfo questFileBeforeReading(questFilePath);
    if (!questFileBeforeReading.exists()) {
        reading.whatWasFound = OlderJobFolderReader::isOlderJobFolder(jobFolder)
            ? JobFolderReading::WhatWasFound::OlderLayoutOnly
            : JobFolderReading::WhatWasFound::QuestFileMissing;
        return reading;
    }

    // The time is taken before the file is read. If the file changes after
    // this moment, then its new time will not match this one, and the next
    // look reads it again.
    reading.fileChangedTimestamp = questFileBeforeReading.lastModified();

    const QDateTime knownTimestamp = knownFileTimestamps.value(folderName.toLower());
    if (knownTimestamp.isValid() && knownTimestamp == reading.fileChangedTimestamp) {
        reading.whatWasFound = JobFolderReading::WhatWasFound::QuestFileUnchanged;
        return reading;
    }

    QFile questFile(questFilePath);
    if (!questFile.open(QIODevice::ReadOnly)) {
        reading.whatWasFound = JobFolderReading::WhatWasFound::CouldNotOpen;
        return reading;
    }
    const QByteArray fileBytes = questFile.readAll();
    questFile.close();

    // If the file's time or size moved while it was being read, then another
    // program was writing it at that moment. What was read may be half old
    // and half new, so it is not used. The other program's write makes
    // Windows report a change, and the next look reads the finished file.
    const QFileInfo questFileAfterReading(questFilePath);
    if (questFileAfterReading.lastModified() != reading.fileChangedTimestamp
            || fileBytes.size() != questFileBeforeReading.size()) {
        reading.whatWasFound = JobFolderReading::WhatWasFound::ChangedWhileBeingRead;
        return reading;
    }

    reading.whatWasFound = JobFolderReading::WhatWasFound::QuestFileRead;
    reading.readResult = JobQuestFile::readQuestText(QString::fromUtf8(fileBytes));
    return reading;
}

JobFolderImportOutcome JobFolderReader::copyJobFoldersIn(int requestNumber,
                                                         const JobFolderLookRequest &request)
{
    JobFolderImportOutcome importOutcome;
    importOutcome.importWasAsked = true;

    const QDir chosenFolder(QDir::cleanPath(request.importFromFolderPath));
    if (!chosenFolder.exists()) {
        importOutcome.refusalSentence =
            QStringLiteral("That folder is not there any more. Pick it again.");
        return importOutcome;
    }

    // The folder picked may be one job, or a folder of jobs. Only the folders
    // directly inside it are looked at. Deeper folders are left alone, so a
    // folder of jobs not yet sent, kept inside it, is never read.
    QList<QDir> jobFolders;
    if (isJobFolder(chosenFolder)) {
        jobFolders.append(chosenFolder);
    } else {
        for (const QString &folderName :
             chosenFolder.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QDir candidate(chosenFolder.filePath(folderName));
            if (isJobFolder(candidate)) {
                jobFolders.append(candidate);
            }
        }
    }
    if (jobFolders.isEmpty()) {
        importOutcome.refusalSentence = QStringLiteral(
            "No job folders in there. A job folder holds a JobQuest.txt or a HOW TO "
            "APPLY.txt. Pick the folder that holds the job folders.");
        return importOutcome;
    }

    const QDir activeJobsFolder(request.activeJobsFolderPath);
    for (int folderIndex = 0; folderIndex < jobFolders.count(); ++folderIndex) {
        const QDir &sourceFolder = jobFolders.at(folderIndex);
        reportProgress(requestNumber, copyingStepText(), folderIndex, jobFolders.count());

        const QString folderName = folderNameWindowsAccepts(sourceFolder.dirName());
        if (activeJobsFolder.exists(folderName)) {
            ++importOutcome.jobsAlreadyThere;
            continue;
        }

        // Read the older layout before copying. A copy is a new folder, and
        // its date would be today, not the day the application was sent.
        JobQuest olderQuest;
        const bool isOlder = OlderJobFolderReader::isOlderJobFolder(sourceFolder);
        if (isOlder) {
            QString problemSentence;
            if (!OlderJobFolderReader::readOlderJobFolder(sourceFolder, olderQuest,
                                                          problemSentence)) {
                importOutcome.jobsThatFailed.append(
                    QStringLiteral("%1: %2").arg(sourceFolder.dirName(), problemSentence));
                continue;
            }
        }

        const QString targetPath = activeJobsFolder.filePath(folderName);
        if (!copyFolder(sourceFolder.absolutePath(), targetPath)) {
            importOutcome.jobsThatFailed.append(
                QStringLiteral("%1: Job Crush could not copy it.").arg(sourceFolder.dirName()));
            continue;
        }
        if (isOlder) {
            // The time is not needed: the reading after the copy reads the new
            // file anyway. writeQuestFile logs a failed write itself.
            QDateTime ignoredTimestamp;
            writeQuestFile(targetPath, JobQuestFile::questTextFor(olderQuest), ignoredTimestamp);
        }
        ++importOutcome.jobsCopied;
    }
    reportProgress(requestNumber, copyingStepText(), jobFolders.count(), jobFolders.count());
    return importOutcome;
}

void JobFolderReader::reportProgress(int requestNumber, const QString &stepText,
                                     int foldersDone, int folderCount)
{
    const qint64 nowMilliseconds = QDateTime::currentMSecsSinceEpoch();
    const bool isLastFolder = foldersDone >= folderCount;
    if (!isLastFolder
            && nowMilliseconds - lastProgressMilliseconds < millisecondsBetweenProgressReports) {
        return;
    }
    lastProgressMilliseconds = nowMilliseconds;
    emit progressMade(requestNumber, stepText, foldersDone, folderCount);
}
