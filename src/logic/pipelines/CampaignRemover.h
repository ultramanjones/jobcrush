#pragma once

#include <QDebug>

#include "../../model/JobApplicationRepository.h"
#include "../../model/JobCrushDatabase.h"
#include "../../model/StagedDocumentRepository.h"
#include "JobPipelines.h"

// CampaignRemover
//
// Takes a campaign off the board, and deletes its application packet with
// it. The stagedDocument table has no foreign key to the campaign, so
// deleting only the campaign would leave its packet rows behind.
//
// Both deletes run in one transaction. If either fails, both are undone and
// nothing is removed. When both work, the board reads itself in again.
//
// This lives in the Logic layer because it ties two repositories into one
// operation. Each repository only deletes its own rows. Old packet rows left
// behind before this existed are not cleaned up here.
//
// JobPipelines::removeFromBoard is the older way to take a card off. It does
// not delete the packet. The board's viewmodel now calls this class instead.
//
// Small and with no state of its own, so it stays header-only.
class CampaignRemover {
public:
    CampaignRemover(JobCrushDatabase &database,
                    JobApplicationRepository &applicationRepository,
                    StagedDocumentRepository &packetRepository,
                    JobPipelines &board)
        : jobCrushDatabase(database)
        , jobApplicationRepository(applicationRepository)
        , stagedDocumentRepository(packetRepository)
        , jobPipelines(board)
    {
    }

    // Returns false when nothing was removed. The reason is in the log.
    bool removeCampaignAndItsPacket(qint64 jobApplicationId)
    {
        if (!jobCrushDatabase.startTransaction()) {
            qWarning().noquote() << QStringLiteral(
                "CampaignRemover::removeCampaignAndItsPacket: could not start a "
                "transaction for job application %1 — %2")
                    .arg(jobApplicationId).arg(jobCrushDatabase.lastErrorText());
            return false;
        }

        QString failureText;
        if (!stagedDocumentRepository.removePacketForApplication(jobApplicationId)) {
            failureText = stagedDocumentRepository.lastErrorText();
        } else if (!jobApplicationRepository.removeJobApplication(jobApplicationId)) {
            failureText = jobApplicationRepository.lastErrorText();
        } else if (!jobCrushDatabase.commitTransaction()) {
            failureText = jobCrushDatabase.lastErrorText();
        } else {
            jobPipelines.loadFromDatabase();
            return true;
        }

        qWarning().noquote() << QStringLiteral(
            "CampaignRemover::removeCampaignAndItsPacket: could not remove job "
            "application %1 — %2. Nothing was removed.")
                .arg(jobApplicationId).arg(failureText);
        jobCrushDatabase.rollBackTransaction();
        return false;
    }

private:
    JobCrushDatabase &jobCrushDatabase;
    JobApplicationRepository &jobApplicationRepository;
    StagedDocumentRepository &stagedDocumentRepository;
    JobPipelines &jobPipelines;
};
