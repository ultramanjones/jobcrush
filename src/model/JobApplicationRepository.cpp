#include "JobApplicationRepository.h"

#include <QDebug>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>

#include "JobCrushDatabase.h"

namespace {

// An unassigned QString is NULL, not empty, and binding NULL to a NOT NULL
// column makes SQLite refuse the whole row. This trap has now cost this
// project twice — it swallowed every Arbeitnow discovery for days, and then
// it stopped SCOUT putting anything on the board at all, because a campaign
// that has not been applied to yet has no appliedTimestamp. Every repository
// in Job Crush carries this guard for exactly that reason.
QString textOrEmpty(const QString &possiblyNullText)
{
    return possiblyNullText.isNull() ? QString::fromLatin1("") : possiblyNullText;
}

// One place that knows how a query row becomes a JobApplication.
JobApplication jobApplicationFromQueryRow(const QSqlQuery &row)
{
    JobApplication jobApplication;
    jobApplication.jobApplicationId = row.value(QStringLiteral("jobApplicationId")).toLongLong();
    jobApplication.jobPostingId     = row.value(QStringLiteral("jobPostingId")).toLongLong();
    jobApplication.pipelineStage    = pipelineStageFromStorageText(
        row.value(QStringLiteral("pipelineStage")).toString());
    jobApplication.targetedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("targetedTimestamp")).toString(), Qt::ISODate);
    jobApplication.appliedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("appliedTimestamp")).toString(), Qt::ISODate);
    jobApplication.interviewedTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("interviewedTimestamp")).toString(), Qt::ISODate);
    jobApplication.offeredTimestamp = QDateTime::fromString(
        row.value(QStringLiteral("offeredTimestamp")).toString(), Qt::ISODate);
    jobApplication.notesText = row.value(QStringLiteral("notesText")).toString();
    jobApplication.fitScorePercent = row.value(QStringLiteral("fitScorePercent")).toInt();
    return jobApplication;
}

// A time as stored text, or an empty string for "no time".
QString timestampTextFor(const QDateTime &timestamp)
{
    return timestamp.isValid() ? timestamp.toString(Qt::ISODate) : QString::fromLatin1("");
}

} // namespace

JobApplicationRepository::JobApplicationRepository(JobCrushDatabase &database)
    : jobCrushDatabase(database)
{
}

bool JobApplicationRepository::insertJobApplication(JobApplication &jobApplication)
{
    QSqlQuery insertQuery(jobCrushDatabase.connection());
    insertQuery.prepare(QStringLiteral(
        "INSERT INTO jobApplication "
        "  (jobPostingId, pipelineStage, targetedTimestamp, appliedTimestamp, "
        "   interviewedTimestamp, offeredTimestamp, notesText) "
        "VALUES "
        "  (:jobPostingId, :pipelineStage, :targetedTimestamp, :appliedTimestamp, "
        "   :interviewedTimestamp, :offeredTimestamp, :notesText)"));

    insertQuery.bindValue(QStringLiteral(":jobPostingId"),  jobApplication.jobPostingId);
    insertQuery.bindValue(QStringLiteral(":pipelineStage"),
                          pipelineStageToStorageText(jobApplication.pipelineStage));
    insertQuery.bindValue(QStringLiteral(":targetedTimestamp"),
                          textOrEmpty(jobApplication.targetedTimestamp.toString(Qt::ISODate)));
    insertQuery.bindValue(QStringLiteral(":appliedTimestamp"),
                          jobApplication.appliedTimestamp.isValid()
                              ? jobApplication.appliedTimestamp.toString(Qt::ISODate)
                              : QString::fromLatin1(""));
    insertQuery.bindValue(QStringLiteral(":interviewedTimestamp"),
                          timestampTextFor(jobApplication.interviewedTimestamp));
    insertQuery.bindValue(QStringLiteral(":offeredTimestamp"),
                          timestampTextFor(jobApplication.offeredTimestamp));
    insertQuery.bindValue(QStringLiteral(":notesText"),
                          textOrEmpty(jobApplication.notesText));

    if (!insertQuery.exec()) {
        // Keep the reason. Without it, every caller above has to guess why
        // the row was refused.
        lastErrorDescription = insertQuery.lastError().text();
        return false;
    }

    jobApplication.jobApplicationId = insertQuery.lastInsertId().toLongLong();
    return true;
}

QList<JobApplication> JobApplicationRepository::loadAllJobApplications()
{
    QList<JobApplication> allJobApplications;

    QSqlQuery selectQuery(jobCrushDatabase.connection());
    if (!selectQuery.exec(QStringLiteral(
            "SELECT * FROM jobApplication ORDER BY targetedTimestamp ASC"))) {
        // The board then shows no cards. The log line tells this apart from
        // a board that really is empty.
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::loadAllJobApplications: query failed for "
            "every job application — %1").arg(selectQuery.lastError().text());
    }

    while (selectQuery.next()) {
        allJobApplications.append(jobApplicationFromQueryRow(selectQuery));
    }
    return allJobApplications;
}

bool JobApplicationRepository::updatePipelineStage(qint64 jobApplicationId,
                                                   PipelineStage newPipelineStage)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET pipelineStage = :pipelineStage "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":pipelineStage"),
                          pipelineStageToStorageText(newPipelineStage));
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::updatePipelineStage: update failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(updateQuery.lastError().text());
        return false;
    }
    return true;
}

bool JobApplicationRepository::updateNotesText(qint64 jobApplicationId,
                                               const QString &newNotesText)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET notesText = :notesText "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":notesText"), textOrEmpty(newNotesText));
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::updateNotesText: update failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(updateQuery.lastError().text());
        return false;
    }
    return true;
}

bool JobApplicationRepository::updateAppliedTimestamp(qint64 jobApplicationId,
                                                      const QDateTime &appliedTimestamp)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET appliedTimestamp = :appliedTimestamp "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":appliedTimestamp"),
                          appliedTimestamp.isValid()
                              ? appliedTimestamp.toString(Qt::ISODate)
                              : QString::fromLatin1(""));
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        lastErrorDescription = updateQuery.lastError().text();
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::updateAppliedTimestamp: update failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(lastErrorDescription);
        return false;
    }
    return true;
}

bool JobApplicationRepository::updateInterviewedTimestamp(
    qint64 jobApplicationId, const QDateTime &interviewedTimestamp)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET interviewedTimestamp = :interviewedTimestamp "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":interviewedTimestamp"),
                          timestampTextFor(interviewedTimestamp));
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        lastErrorDescription = updateQuery.lastError().text();
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::updateInterviewedTimestamp: update failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(lastErrorDescription);
        return false;
    }
    return true;
}

bool JobApplicationRepository::updateOfferedTimestamp(qint64 jobApplicationId,
                                                      const QDateTime &offeredTimestamp)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET offeredTimestamp = :offeredTimestamp "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":offeredTimestamp"),
                          timestampTextFor(offeredTimestamp));
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        lastErrorDescription = updateQuery.lastError().text();
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::updateOfferedTimestamp: update failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(lastErrorDescription);
        return false;
    }
    return true;
}

bool JobApplicationRepository::updateFitScorePercent(qint64 jobApplicationId,
                                                     int fitScorePercent)
{
    QSqlQuery updateQuery(jobCrushDatabase.connection());
    updateQuery.prepare(QStringLiteral(
        "UPDATE jobApplication SET fitScorePercent = :fitScorePercent "
        "WHERE jobApplicationId = :jobApplicationId"));
    updateQuery.bindValue(QStringLiteral(":fitScorePercent"), fitScorePercent);
    updateQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!updateQuery.exec()) {
        lastErrorDescription = updateQuery.lastError().text();
        return false;
    }
    return true;
}

bool JobApplicationRepository::removeJobApplication(qint64 jobApplicationId)
{
    QSqlQuery deleteQuery(jobCrushDatabase.connection());
    deleteQuery.prepare(QStringLiteral(
        "DELETE FROM jobApplication WHERE jobApplicationId = :jobApplicationId"));
    deleteQuery.bindValue(QStringLiteral(":jobApplicationId"), jobApplicationId);
    if (!deleteQuery.exec()) {
        lastErrorDescription = deleteQuery.lastError().text();
        qWarning().noquote() << QStringLiteral(
            "JobApplicationRepository::removeJobApplication: delete failed for job "
            "application %1 — %2").arg(jobApplicationId).arg(lastErrorDescription);
        return false;
    }
    return true;
}

QString JobApplicationRepository::lastErrorText() const
{
    return lastErrorDescription;
}
