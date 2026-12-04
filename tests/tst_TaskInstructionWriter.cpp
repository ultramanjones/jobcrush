#include <QTest>

#include "logic/tasks/TaskInstructionWriter.h"

// Tests for TaskInstructionWriter, which writes the text sent to the AI for
// one task. No network and no AI.
class TestTaskInstructionWriter : public QObject {
    Q_OBJECT

private slots:
    void notesAreSentEvenWithNoHistoryAndNoDocuments()
    {
        TaskBriefing briefing;
        briefing.posting.companyName = QStringLiteral("Acme");
        briefing.posting.positionTitle = QStringLiteral("Qt Developer");
        briefing.userNotesText = QStringLiteral("I met their lead engineer at a meetup.");

        const QString instructions =
            TaskInstructionWriter().instructionsFor(AiBrainTaskKind::DraftCoverLetter, briefing);

        QVERIFY2(instructions.contains(QStringLiteral("I met their lead engineer at a meetup.")),
                 qPrintable(instructions));
        // The AI is still told that no resume or history is on file.
        QVERIFY(instructions.contains(QStringLiteral("nothing on file")));
    }

    void notesAreSentWithHistory()
    {
        TaskBriefing briefing;
        briefing.careerHistoryText = QStringLiteral("Qt Developer at Acme, 2016 - 2019");
        briefing.userNotesText = QStringLiteral("Ask about the night shift.");

        const QString instructions =
            TaskInstructionWriter().instructionsFor(AiBrainTaskKind::DraftCoverLetter, briefing);

        QVERIFY(instructions.contains(QStringLiteral("Ask about the night shift.")));
        QVERIFY(!instructions.contains(QStringLiteral("nothing on file")));
    }
};

QTEST_GUILESS_MAIN(TestTaskInstructionWriter)
#include "tst_TaskInstructionWriter.moc"
