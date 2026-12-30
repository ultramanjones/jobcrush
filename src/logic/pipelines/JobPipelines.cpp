#include "JobPipelines.h"

#include <QDebug>

#include <QDateTime>
#include <QHash>

#include "../../model/JobApplicationRepository.h"
#include "../../model/JobPostingRepository.h"
#include "../../model/PostingSourceRepository.h"

namespace {

// The hour an applied date is stored at. See setAppliedDate for why it is noon.
constexpr int appliedHourOfDay = 12;

// True for the columns a job only reaches after the user sent the
// application: Applied, Interview and Offer. A card in one of these columns
// must have an applied date. Saved means not sent yet. Closed can mean either,
// because a job can be closed without ever being sent.
bool stageMeansTheJobWasApplied(PipelineStage pipelineStage)
{
    return pipelineStage == PipelineStage::Applied
           || pipelineStage == PipelineStage::Interview
           || pipelineStage == PipelineStage::Offer;
}

// True when a stage was stamped today and the card is going back to a column
// before it. The card was most likely dropped there by mistake.
bool stampIsAMistakeFromToday(const QDateTime &stampedTimestamp)
{
    return stampedTimestamp.isValid()
           && stampedTimestamp.date() == QDate::currentDate();
}

} // namespace

JobPipelines::JobPipelines(JobApplicationRepository &applicationRepository,
                           JobPostingRepository &postingRepositoryToUse,
                           PostingSourceRepository &postingSourceRepository,
                           QObject *parent)
    : QObject(parent)
    , campaignRepository(applicationRepository)
    , postingRepository(postingRepositoryToUse)
    , jobRouteRepository(postingSourceRepository)
{
}

void JobPipelines::loadFromDatabase()
{
    loadedTargetedJobs.clear();

    // Every posting on the board, read in one query and kept by id. Reading
    // them one card at a time would cost one query per card, and this runs
    // after every change to the board.
    QHash<qint64, JobPosting> boardPostingsById;
    for (const JobPosting &posting : postingRepository.loadJobPostingsOnTheBoard()) {
        boardPostingsById.insert(posting.jobPostingId, posting);
    }

    for (const JobApplication &campaign : campaignRepository.loadAllJobApplications()) {
        const auto postingFound = boardPostingsById.constFind(campaign.jobPostingId);

        // A campaign whose posting has vanished is a card with no job on it.
        // Skipping it keeps the board honest; it is not deleted, because the
        // row is evidence that something went wrong and deleting evidence
        // makes the next bug harder to find. The log line says which row it is.
        if (postingFound == boardPostingsById.constEnd()) {
            qWarning().noquote() << QStringLiteral(
                "JobPipelines::loadFromDatabase: no posting for job application %1 — job "
                "posting %2 is missing, so the card is left off the board")
                    .arg(campaign.jobApplicationId).arg(campaign.jobPostingId);
            continue;
        }
        loadedTargetedJobs.append({ campaign, postingFound.value() });
    }

    if (boardChangedHoldCount > 0) {
        boardChangedWhileHeld = true;
        return;
    }
    emit boardChanged();
}

void JobPipelines::holdBoardChanged()
{
    ++boardChangedHoldCount;
}

void JobPipelines::releaseBoardChanged()
{
    if (boardChangedHoldCount == 0) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelines::releaseBoardChanged: called with no hold in place");
        return;
    }
    --boardChangedHoldCount;
    if (boardChangedHoldCount == 0 && boardChangedWhileHeld) {
        boardChangedWhileHeld = false;
        emit boardChanged();
    }
}

QList<TargetedJob> JobPipelines::everyTargetedJob() const
{
    return loadedTargetedJobs;
}

bool JobPipelines::markStillOpenByUser(qint64 jobApplicationId)
{
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        if (targetedJob.campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        if (!postingRepository.markStillOpenByUser(targetedJob.posting.jobPostingId)) {
            return false;
        }
        loadFromDatabase();
        return true;
    }
    qWarning().noquote() << QStringLiteral(
        "JobPipelines::markStillOpenByUser: no card has job application id %1")
            .arg(jobApplicationId);
    return false;
}

QList<TargetedJob> JobPipelines::everyOpenTargetedJob() const
{
    QList<TargetedJob> openTargetedJobs;
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        if (targetedJob.campaign.pipelineStage != PipelineStage::Closed
                && targetedJob.campaign.pipelineStage != PipelineStage::Escaped) {
            openTargetedJobs.append(targetedJob);
        }
    }
    return openTargetedJobs;
}

int JobPipelines::countInStage(PipelineStage pipelineStage) const
{
    int cardCount = 0;
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        if (targetedJob.campaign.pipelineStage == pipelineStage) {
            ++cardCount;
        }
    }
    return cardCount;
}

bool JobPipelines::jobPostingIsOnTheBoard(qint64 jobPostingId) const
{
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        if (targetedJob.campaign.jobPostingId == jobPostingId) {
            return true;
        }
    }
    return false;
}

bool JobPipelines::crushJobPosting(qint64 jobPostingId, QString &reasonText)
{
    bool postingFound = false;
    const JobPosting posting = postingRepository.loadJobPostingById(jobPostingId, postingFound);
    if (!postingFound) {
        reasonText = QStringLiteral(
            "That job isn't in Job Crush any more. Run a sweep on Discoveries and "
            "it should come back — job boards do take postings down.");
        return false;
    }

    if (jobPostingIsOnTheBoard(jobPostingId)) {
        reasonText = QStringLiteral("%1 at %2 is already on your board.")
            .arg(posting.positionTitle, posting.companyName);
        return false;
    }

    JobApplication newCampaign;
    newCampaign.jobPostingId = jobPostingId;
    newCampaign.pipelineStage = PipelineStage::Saved;
    newCampaign.targetedTimestamp = QDateTime::currentDateTime();

    if (!campaignRepository.insertJobApplication(newCampaign)) {
        // The database's own words, so the user sees what really went wrong
        // instead of a guess.
        qWarning().noquote() << QStringLiteral(
            "JobPipelines::crushJobPosting: could not add a card for job posting %1 — %2")
                .arg(jobPostingId).arg(campaignRepository.lastErrorText());
        reasonText = QStringLiteral(
            "Job Crush couldn't put that on the board — %1. The job is still on "
            "Discoveries, so nothing was lost.")
                .arg(campaignRepository.lastErrorText());
        return false;
    }

    loadFromDatabase();
    // Deliberately does NOT name the column. "Saved" is what the stage is
    // called in the database; "Scouted" is what it says on the board. This
    // layer knows the first and has no business asserting the second, and a
    // sentence naming a column the user cannot find is worse than one that
    // does not try.
    reasonText = QStringLiteral("%1 at %2 is on your board.")
        .arg(posting.positionTitle, posting.companyName);

    // StagingWorkbench listens for this and starts the packet.
    emit jobWasCrushed(newCampaign.jobApplicationId);
    return true;
}

qint64 JobPipelines::putOnBoardFromJobFolder(qint64 jobPostingId,
                                             PipelineStage pipelineStage,
                                             const QDateTime &appliedTimestamp,
                                             const QString &notesText,
                                             QString &reasonText)
{
    if (jobPostingIsOnTheBoard(jobPostingId)) {
        reasonText = QStringLiteral("That job is already on your board.");
        return 0;
    }

    JobApplication newCampaign;
    newCampaign.jobPostingId = jobPostingId;
    newCampaign.pipelineStage = pipelineStage;
    newCampaign.targetedTimestamp = QDateTime::currentDateTime();
    newCampaign.appliedTimestamp = appliedTimestamp;
    newCampaign.notesText = notesText;

    // If the job goes into Applied, Interview or Offer and the caller gave no
    // applied date, then the date and time right now are stamped. The callers
    // try to give a date. This check makes sure no card in those columns is
    // ever left without one.
    if (stageMeansTheJobWasApplied(pipelineStage) && !appliedTimestamp.isValid()) {
        newCampaign.appliedTimestamp = QDateTime::currentDateTime();
    }
    if (pipelineStage == PipelineStage::Interview) {
        newCampaign.interviewedTimestamp = QDateTime::currentDateTime();
    }
    if (pipelineStage == PipelineStage::Offer) {
        newCampaign.offeredTimestamp = QDateTime::currentDateTime();
    }

    if (!campaignRepository.insertJobApplication(newCampaign)) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelines::putOnBoardFromJobFolder: could not add a card for job posting "
            "%1 — %2").arg(jobPostingId).arg(campaignRepository.lastErrorText());
        reasonText = QStringLiteral("Job Crush couldn't put that job on the board: %1.")
                         .arg(campaignRepository.lastErrorText());
        return 0;
    }

    loadFromDatabase();
    if (pipelineStage == PipelineStage::Saved) {
        emit jobWasCrushed(newCampaign.jobApplicationId);
    }
    return newCampaign.jobApplicationId;
}

bool JobPipelines::closeJobPosting(qint64 jobPostingId, QString &reasonText)
{
    bool postingFound = false;
    const JobPosting posting = postingRepository.loadJobPostingById(jobPostingId, postingFound);
    if (!postingFound) {
        reasonText = QStringLiteral("That job isn't in Job Crush any more, so there was "
                                    "nothing to close.");
        return false;
    }

    // Already on the board: move its card.
    for (const TargetedJob &targetedJob : std::as_const(loadedTargetedJobs)) {
        if (targetedJob.campaign.jobPostingId != jobPostingId) {
            continue;
        }
        if (targetedJob.campaign.pipelineStage == PipelineStage::Closed) {
            reasonText = QStringLiteral("%1 at %2 is already in Closed on your board.")
                             .arg(posting.positionTitle, posting.companyName);
            return false;
        }
        if (!moveToStage(targetedJob.campaign.jobApplicationId, PipelineStage::Closed)) {
            reasonText = QStringLiteral("Job Crush couldn't move %1 at %2 to Closed. "
                                        "Nothing changed.")
                             .arg(posting.positionTitle, posting.companyName);
            return false;
        }
        reasonText = QStringLiteral("%1 at %2 moved to Closed on your board.")
                         .arg(posting.positionTitle, posting.companyName);
        return true;
    }

    // Not on the board: make a card straight in Closed.
    QString putOnBoardReasonText;
    if (putOnBoardFromJobFolder(jobPostingId, PipelineStage::Closed, QDateTime(), QString(),
                                putOnBoardReasonText) == 0) {
        reasonText = putOnBoardReasonText;
        return false;
    }
    reasonText = QStringLiteral("%1 at %2 is in Closed on your board.")
                     .arg(posting.positionTitle, posting.companyName);
    return true;
}

qint64 JobPipelines::jobApplicationIdForPosting(qint64 jobPostingId) const
{
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        if (targetedJob.campaign.jobPostingId == jobPostingId) {
            return targetedJob.campaign.jobApplicationId;
        }
    }
    return 0;
}

bool JobPipelines::moveToStage(qint64 jobApplicationId, PipelineStage newPipelineStage)
{
    if (!campaignRepository.updatePipelineStage(jobApplicationId, newPipelineStage)) {
        return false; // the repository logs why
    }

    // Arriving at Applied stamps the date and time, once. "When did I apply?"
    // is the question every job search fails to answer three weeks later, and
    // the only moment anyone reliably knows the answer is the moment the card
    // moves.
    //
    // Every move goes through this function: a drag on the board, an AI app's
    // move_job or mark_applied, and a Status line changed in a JobQuest.txt
    // file. So all three get the stamp.
    //
    // Interview and Offer stamp it too, if the card has no date yet. A job
    // that jumps straight from Scouted to Interview was still applied to, and
    // the Stats page places every job by its applied date.
    //
    // Dragging back out does NOT clear it. You applied on the 3rd; moving the
    // card somewhere else does not make that untrue, and erasing the date
    // would destroy the one fact the board was keeping for you.
    if (stageMeansTheJobWasApplied(newPipelineStage)) {
        for (const TargetedJob &targetedJob : loadedTargetedJobs) {
            if (targetedJob.campaign.jobApplicationId == jobApplicationId
                    && !targetedJob.campaign.appliedTimestamp.isValid()) {
                // A failed save is logged by the repository.
                campaignRepository.updateAppliedTimestamp(jobApplicationId,
                                                          QDateTime::currentDateTime());
                break;
            }
        }
    }

    // The dates for Interview and Offer. The card's own values are read from
    // before the move.
    //  - Arriving for the first time stamps the date and time right now.
    //  - Going back to an earlier column on the same day clears the stamp.
    //    Closed and Escaped are not earlier columns. They are where a job
    //    ends, so they never clear anything.
    for (const TargetedJob &targetedJob : loadedTargetedJobs) {
        const JobApplication &campaign = targetedJob.campaign;
        if (campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        const bool goesBeforeInterview = newPipelineStage == PipelineStage::Saved
                                         || newPipelineStage == PipelineStage::Applied;
        const bool goesBeforeOffer = goesBeforeInterview
                                     || newPipelineStage == PipelineStage::Interview;

        // A failed save is logged by the repository.
        if (newPipelineStage == PipelineStage::Interview
                && !campaign.interviewedTimestamp.isValid()) {
            campaignRepository.updateInterviewedTimestamp(jobApplicationId,
                                                          QDateTime::currentDateTime());
        } else if (goesBeforeInterview
                   && stampIsAMistakeFromToday(campaign.interviewedTimestamp)) {
            campaignRepository.updateInterviewedTimestamp(jobApplicationId, QDateTime());
        }
        if (newPipelineStage == PipelineStage::Offer && !campaign.offeredTimestamp.isValid()) {
            campaignRepository.updateOfferedTimestamp(jobApplicationId,
                                                      QDateTime::currentDateTime());
        } else if (goesBeforeOffer && stampIsAMistakeFromToday(campaign.offeredTimestamp)) {
            campaignRepository.updateOfferedTimestamp(jobApplicationId, QDateTime());
        }
        break;
    }

    loadFromDatabase();
    return true;
}

bool JobPipelines::setNotesText(qint64 jobApplicationId, const QString &notesText)
{
    if (!campaignRepository.updateNotesText(jobApplicationId, notesText)) {
        return false; // the repository logs why
    }
    loadFromDatabase();
    return true;
}

bool JobPipelines::setAppliedDate(qint64 jobApplicationId, const QDate &appliedDate,
                                  QString &reasonText)
{
    if (appliedDate.isValid() && appliedDate > QDate::currentDate()) {
        reasonText = QStringLiteral("That date is in the future, so Job Crush kept the "
                                    "old one. Type the day you sent it.");
        return false;
    }

    // Noon, not midnight. A date stored at midnight can slide to the day
    // before when it is read back in another time zone. Noon has twelve hours
    // of room either way.
    const QDateTime appliedTimestamp = appliedDate.isValid()
        ? QDateTime(appliedDate, QTime(appliedHourOfDay, 0))
        : QDateTime();

    if (!campaignRepository.updateAppliedTimestamp(jobApplicationId, appliedTimestamp)) {
        reasonText = QStringLiteral("The date did not save. Nothing has changed. "
                                    "Try typing it again.");
        return false;
    }

    loadFromDatabase();
    return true;
}

bool JobPipelines::setStageReachedDate(qint64 jobApplicationId, PipelineStage stageReached,
                                       const QDate &reachedDate)
{
    if (!reachedDate.isValid()) {
        return false;
    }
    // Noon, for the reason given in setAppliedDate.
    const QDateTime reachedTimestamp(reachedDate, QTime(appliedHourOfDay, 0));
    bool wasSaved = false;
    if (stageReached == PipelineStage::Interview) {
        wasSaved = campaignRepository.updateInterviewedTimestamp(jobApplicationId,
                                                                 reachedTimestamp);
    } else if (stageReached == PipelineStage::Offer) {
        wasSaved = campaignRepository.updateOfferedTimestamp(jobApplicationId, reachedTimestamp);
    }
    if (wasSaved) {
        loadFromDatabase();
    }
    return wasSaved;
}

bool JobPipelines::removeFromBoard(qint64 jobApplicationId)
{
    if (!campaignRepository.removeJobApplication(jobApplicationId)) {
        return false; // the repository logs why
    }
    loadFromDatabase();
    return true;
}

QList<PostingSource> JobPipelines::routesToJobPosting(qint64 jobPostingId) const
{
    return jobRouteRepository.loadPostingSourcesFor(jobPostingId);
}
