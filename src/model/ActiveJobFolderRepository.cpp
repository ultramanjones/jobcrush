#include "ActiveJobFolderRepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "JobCrushDatabase.h"

namespace {

// A QString that was never assigned is NULL, and SQLite refuses NULL in a
// NOT NULL column. Same guard as every other repository.
QString textOrEmpty(const QString &possiblyNullText)
{
    return possiblyNullText.isNull() ? QString::fromLatin1("") : possiblyNullText;
}

// A time as stored text, with milliseconds, or an empty string for "no time".
// Milliseconds matter here: a file's changed time is compared exactly.
QString timestampTextFor(const QDateTime &timestamp)
{
    return timestamp.isValid() ? timestamp.toString(Qt::ISODateWithMs)
                               : QString::fromLatin1("");
}

// The one place that turns a query row into an ActiveJobFolder.
ActiveJobFolder activeJobFolderFromQueryRow(const QSqlQuery &row)
{
    ActiveJobFolder activeJobFolder;
    activeJobFolder.activeJobFolderId =
        row.value(QStringLiteral("activeJobFolderId")).toLongLong();
    activeJobFolder.folderName = row.value(QStringLiteral("folderName")).toString();
    activeJobFolder.jobApplicationId =
        row.value(QStringLiteral("jobApplicationId")).toLongLong();
    activeJobFolder.fileChangedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("fileChangedTimestamp")).toString(), Qt::ISODateWithMs);
    activeJobFolder.syncedStageText = row.value(QStringLiteral("syncedStage")).toString();
    activeJobFolder.syncedAppliedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("syncedAppliedTimestamp")).toString(), Qt::ISODateWithMs);
    activeJobFolder.syncedInterviewedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("syncedInterviewedTimestamp")).toString(), Qt::ISODateWithMs);
    activeJobFolder.syncedOfferedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("syncedOfferedTimestamp")).toString(), Qt::ISODateWithMs);
    activeJobFolder.syncedNotesText = row.value(QStringLiteral("syncedNotesText")).toString();
    activeJobFolder.userKeepsCardWithoutFolder =
        row.value(QStringLiteral("userKeepsCardWithoutFolder")).toInt() != 0;
    return activeJobFolder;
}

// Binds every field except the id. Shared by insert and update, so the two
// can never bind the fields differently.
void bindEveryField(QSqlQuery &query, const ActiveJobFolder &activeJobFolder)
{
    query.bindValue(QStringLiteral(":folderName"), textOrEmpty(activeJobFolder.folderName));
    query.bindValue(QStringLiteral(":jobApplicationId"), activeJobFolder.jobApplicationId);
    query.bindValue(QStringLiteral(":fileChangedTimestamp"),
                    timestampTextFor(activeJobFolder.fileChangedTimestamp));
    query.bindValue(QStringLiteral(":syncedStage"),
                    textOrEmpty(activeJobFolder.syncedStageText));
    query.bindValue(QStringLiteral(":syncedAppliedTimestamp"),
                    timestampTextFor(activeJobFolder.syncedAppliedTimestamp));
    query.bindValue(QStringLiteral(":syncedInterviewedTimestamp"),
                    timestampTextFor(activeJobFolder.syncedInterviewedTimestamp));
    query.bindValue(QStringLiteral(":syncedOfferedTimestamp"),
                    timestampTextFor(activeJobFolder.syncedOfferedTimestamp));
    query.bindValue(QStringLiteral(":syncedNotesText"),
                    textOrEmpty(activeJobFolder.syncedNotesText));
    query.bindValue(QStringLiteral(":userKeepsCardWithoutFolder"),
                    activeJobFolder.userKeepsCardWithoutFolder ? 1 : 0);
}

} // namespace

ActiveJobFolderRepository::ActiveJobFolderRepository(JobCrushDatabase &database)
    : jobCrushDatabase(database)
{
}

bool ActiveJobFolderRepository::insertActiveJobFolder(ActiveJobFolder &activeJobFolder)
{
    QSqlQuery insertQuery(jobCrushDatabase.connection());
    insertQuery.prepare(QStringLiteral(
        "INSERT INTO activeJobFolder "
        "  (folderName, jobApplicationId, fileChangedTimestamp, syncedStage, "
        "   syncedAppliedTimestamp, syncedInterviewedTimestamp, syncedOfferedTimestamp, "
        "   syncedNotesText, userKeepsCardWithoutFolder) "
        "VALUES "
        "  (:folderName, :jobApplicationId, :fileChangedTimestamp, :syncedStage, "
        "   :syncedAppliedTimestamp, :syncedInterviewedTimestamp, :syncedOfferedTimestamp, "
        "   :syncedNotesText, :userKeepsCardWithoutFolder)"));
    bindEveryField(insertQuery, activeJobFolder);

    if (!insertQuery.exec()) {
        lastErrorDescription = insertQuery.lastError().text();
        return false;
    }
    activeJobFolder.activeJobFolderId = insertQuery.lastInsertId().toLongLong();
    return true;
}

QList<ActiveJobFolder> ActiveJobFolderRepository::loadAllActiveJobFolders()
{
    QList<ActiveJobFolder> everyActiveJobFolder;

    QSqlQuery selectQuery(jobCrushDatabase.connection());
    if (!selectQuery.exec(QStringLiteral(
            "SELECT * FROM activeJobFolder ORDER BY activeJobFolderId ASC"))) {
        lastErrorDescription = selectQuery.lastError().text();
        return everyActiveJobFolder;
    }
    while (selectQuery.next()) {
        everyActiveJobFolder.append(activeJobFolderFromQueryRow(selectQuery));
    }
    return everyActiveJobFolder;
}

bool ActiveJobFolderRepository::updateActiveJobFolder(const ActiveJobFolder &activeJobFolder)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE activeJobFolder SET "
        "  folderName = :folderName, "
        "  jobApplicationId = :jobApplicationId, "
        "  fileChangedTimestamp = :fileChangedTimestamp, "
        "  syncedStage = :syncedStage, "
        "  syncedAppliedTimestamp = :syncedAppliedTimestamp, "
        "  syncedInterviewedTimestamp = :syncedInterviewedTimestamp, "
        "  syncedOfferedTimestamp = :syncedOfferedTimestamp, "
        "  syncedNotesText = :syncedNotesText, "
        "  userKeepsCardWithoutFolder = :userKeepsCardWithoutFolder "
        "WHERE activeJobFolderId = :activeJobFolderId"));
    bindEveryField(updateQuery, activeJobFolder);
    updateQuery.bindValue(QStringLiteral(":activeJobFolderId"),
                          activeJobFolder.activeJobFolderId);

    if (!updateQuery.exec()) {
        lastErrorDescription = updateQuery.lastError().text();
        return false;
    }
    return true;
}

bool ActiveJobFolderRepository::removeActiveJobFolder(qint64 activeJobFolderId)
{
    QSqlQuery deleteQuery(jobCrushDatabase.connection());
    deleteQuery.prepare(QStringLiteral(
        "DELETE FROM activeJobFolder WHERE activeJobFolderId = :activeJobFolderId"));
    deleteQuery.bindValue(QStringLiteral(":activeJobFolderId"), activeJobFolderId);
    if (!deleteQuery.exec()) {
        lastErrorDescription = deleteQuery.lastError().text();
        return false;
    }
    return true;
}

bool ActiveJobFolderRepository::removeAllActiveJobFolders()
{
    QSqlQuery deleteQuery(jobCrushDatabase.connection());
    if (!deleteQuery.exec(QStringLiteral("DELETE FROM activeJobFolder"))) {
        lastErrorDescription = deleteQuery.lastError().text();
        return false;
    }
    return true;
}

QString ActiveJobFolderRepository::lastErrorText() const
{
    return lastErrorDescription;
}
