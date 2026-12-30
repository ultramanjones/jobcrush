#pragma once

#include <QList>

#include "../../model/JobApplicationRepository.h"
#include "JobPipelines.h"

// CampaignRemover
//
// Takes a campaign off the board. Only the campaign row is deleted. The
// job's documents (its application packet) are kept on purpose, so the user
// can look back at what they sent. The Owner decided this on 2026-12-04.
// When the delete works, the board reads itself in again.
//
// This lives in the Logic layer so the board's viewmodel never calls a
// repository. Small and with no state of its own, so it stays header-only.
class CampaignRemover {
public:
    CampaignRemover(JobApplicationRepository &applicationRepository, JobPipelines &board)
        : jobApplicationRepository(applicationRepository)
        , jobPipelines(board)
    {
    }

    // Returns false when nothing was removed. The repository logs why.
    bool removeCampaign(qint64 jobApplicationId)
    {
        if (!jobApplicationRepository.removeJobApplication(jobApplicationId)) {
            return false;
        }
        jobPipelines.loadFromDatabase();
        return true;
    }

    // Takes several campaigns off the board, then reads the board in once.
    // Returns the ids that were removed. The repository logs any that were not.
    QList<qint64> removeCampaigns(const QList<qint64> &jobApplicationIds)
    {
        QList<qint64> removedIds;
        for (const qint64 jobApplicationId : jobApplicationIds) {
            if (jobApplicationRepository.removeJobApplication(jobApplicationId)) {
                removedIds.append(jobApplicationId);
            }
        }
        if (!removedIds.isEmpty()) {
            jobPipelines.loadFromDatabase();
        }
        return removedIds;
    }

private:
    JobApplicationRepository &jobApplicationRepository;
    JobPipelines &jobPipelines;
};
