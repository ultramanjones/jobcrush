#pragma once

#include <QList>
#include <QString>

#include "../../model/StagedDocument.h"
#include "../../model/StagedDocumentRepository.h"

// ApplicationPacketKeeper
//
// The Logic layer's door to the saved application packets, for the screens
// that show and edit them. The Staging list and the Staging packet page go
// through here, not straight to StagedDocumentRepository. So no viewmodel
// learns how packets are stored.
//
// Today each call hands the work straight to the repository. Any rule about
// reading or changing a packet from a screen goes here later, not in a
// viewmodel. StagingWorkbench still makes the AI-written pieces.
//
// No state of its own, and small, so it stays header-only.
class ApplicationPacketKeeper {
public:
    explicit ApplicationPacketKeeper(StagedDocumentRepository &packetRepository)
        : stagedDocumentRepository(packetRepository)
    {
    }

    // One campaign's packet, in packet order (letter first). An empty list is
    // a normal answer, not an error.
    QList<StagedDocument> loadPacketFor(qint64 jobApplicationId)
    {
        return stagedDocumentRepository.loadPacketForApplication(jobApplicationId);
    }

    // How many pieces a campaign's packet has, and how many the user has
    // approved.
    int pieceCountFor(qint64 jobApplicationId)
    {
        return stagedDocumentRepository.countForApplication(jobApplicationId);
    }
    int approvedPieceCountFor(qint64 jobApplicationId)
    {
        return stagedDocumentRepository.approvedCountForApplication(jobApplicationId);
    }

    // Adds, saves or removes one piece. Each returns false when the database
    // refuses. lastErrorText then says why.
    bool addPiece(StagedDocument &stagedDocument)
    {
        return stagedDocumentRepository.insertStagedDocument(stagedDocument);
    }
    bool savePiece(const StagedDocument &stagedDocument)
    {
        return stagedDocumentRepository.updateStagedDocument(stagedDocument);
    }
    bool removePiece(qint64 stagedDocumentId)
    {
        return stagedDocumentRepository.removeStagedDocument(stagedDocumentId);
    }

    QString lastErrorText() const
    {
        return stagedDocumentRepository.lastErrorText();
    }

private:
    StagedDocumentRepository &stagedDocumentRepository;
};
