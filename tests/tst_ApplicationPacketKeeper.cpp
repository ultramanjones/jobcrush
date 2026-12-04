#include <QTemporaryDir>
#include <QTest>

#include "logic/tasks/ApplicationPacketKeeper.h"
#include "model/JobCrushDatabase.h"
#include "model/StagedDocumentRepository.h"

// Tests for ApplicationPacketKeeper, the Logic door the Staging screens use
// for saved packets. They pin what the screens got when they called the
// repository straight. Uses a database in a temporary folder.
class TestApplicationPacketKeeper : public QObject {
    Q_OBJECT

private slots:
    void piecesAreAddedCountedSavedAndRemoved()
    {
        QTemporaryDir workFolder;
        QVERIFY(workFolder.isValid());
        JobCrushDatabase database;
        QVERIFY(database.openAtFilePath(workFolder.filePath(QStringLiteral("jobcrush.sqlite"))));
        StagedDocumentRepository packetRepository(database);
        ApplicationPacketKeeper packetKeeper(packetRepository);

        const qint64 campaignId = 7;
        QCOMPARE(packetKeeper.loadPacketFor(campaignId).count(), 0);
        QCOMPARE(packetKeeper.pieceCountFor(campaignId), 0);

        StagedDocument coverLetter;
        coverLetter.jobApplicationId = campaignId;
        coverLetter.documentKind = StagedDocumentKind::CoverLetter;
        coverLetter.markdownText = QStringLiteral("Dear Acme,");
        QVERIFY(packetKeeper.addPiece(coverLetter));
        QVERIFY(coverLetter.stagedDocumentId > 0);

        StagedDocument checklist;
        checklist.jobApplicationId = campaignId;
        checklist.documentKind = StagedDocumentKind::Checklist;
        QVERIFY(packetKeeper.addPiece(checklist));

        QCOMPARE(packetKeeper.pieceCountFor(campaignId), 2);
        QCOMPARE(packetKeeper.approvedPieceCountFor(campaignId), 0);
        QCOMPARE(packetKeeper.pieceCountFor(campaignId),
                 packetRepository.countForApplication(campaignId));

        coverLetter.isApprovedByUser = true;
        coverLetter.markdownText = QStringLiteral("Dear Acme team,");
        QVERIFY(packetKeeper.savePiece(coverLetter));
        QCOMPARE(packetKeeper.approvedPieceCountFor(campaignId), 1);

        const QList<StagedDocument> packet = packetKeeper.loadPacketFor(campaignId);
        QCOMPARE(packet.count(), 2);
        // Packet order: the letter comes first, as the repository orders it.
        QCOMPARE(packet.first().stagedDocumentId, coverLetter.stagedDocumentId);
        QCOMPARE(packet.first().markdownText, QStringLiteral("Dear Acme team,"));

        QVERIFY(packetKeeper.removePiece(checklist.stagedDocumentId));
        QCOMPARE(packetKeeper.pieceCountFor(campaignId), 1);
        QVERIFY(packetKeeper.lastErrorText().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestApplicationPacketKeeper)
#include "tst_ApplicationPacketKeeper.moc"
