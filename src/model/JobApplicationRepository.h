#pragma once

#include <QList>
#include <QString>

#include "JobApplication.h"

class JobCrushDatabase;

// JobApplicationRepository
//
// Reads and writes JobApplication rows: the campaigns that live on the
// board. Same rules as JobPostingRepository. Callers pass and get back plain
// JobApplication records. Only this class writes SQL for them.
class JobApplicationRepository {
public:
    explicit JobApplicationRepository(JobCrushDatabase &database);

    // Saves a new application (a SCOUT!) and returns it with
    // jobApplicationId filled in. Returns false on database failure.
    bool insertJobApplication(JobApplication &jobApplication);

    // Every campaign, oldest first (stable board order).
    QList<JobApplication> loadAllJobApplications();

    // Moves a campaign to a new pipeline stage.
    bool updatePipelineStage(qint64 jobApplicationId, PipelineStage newPipelineStage);

    // Replaces the user's notes for a campaign.
    bool updateNotesText(qint64 jobApplicationId, const QString &newNotesText);

    // Records WHEN the human actually sent the application. Separate from the
    // stage move that triggers it, because the stage is where the card sits
    // and this is a fact about the world.
    bool updateAppliedTimestamp(qint64 jobApplicationId, const QDateTime &appliedTimestamp);

    // Records when the job reached an interview, or an offer. An invalid time
    // clears it.
    bool updateInterviewedTimestamp(qint64 jobApplicationId,
                                    const QDateTime &interviewedTimestamp);
    bool updateOfferedTimestamp(qint64 jobApplicationId, const QDateTime &offeredTimestamp);

    // Saves the AI's fit score, 0-100. Stored on the campaign, not in the
    // packet, because things that never open a packet need it: board sorting
    // and the Stats page.
    bool updateFitScorePercent(qint64 jobApplicationId, int fitScorePercent);

    // Deletes the campaign row only. Its packet (the job's documents) and the
    // posting it targeted are kept. CampaignRemover in the Logic layer calls
    // this.
    bool removeJobApplication(qint64 jobApplicationId);

    // Why the last write failed, so the caller can show or log the real
    // reason instead of guessing.
    QString lastErrorText() const;

private:
    JobCrushDatabase &jobCrushDatabase;
    QString lastErrorDescription;
};
