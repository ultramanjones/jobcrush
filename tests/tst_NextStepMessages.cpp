#include <QRegularExpression>
#include <QTest>

#include "logic/brainchat/BrainChatNoticeText.h"
#include "logic/jobscout/JobSiteFailureText.h"
#include "logic/prodocs/MoonlightNoticeText.h"
#include "logic/tasks/TaskNoticeText.h"
#include "logic/tasks/TaskReplyReader.h"
#include "viewmodel/StagingPacketNoticeText.h"

namespace {

// True when the message has a word that tells the user to do something.
bool namesAnAction(const QString &messageText)
{
    static const QRegularExpression actionWord(QStringLiteral(
        "\\b(Press|Open|Click|Drop|Drag|Close|Copy|Check|Add|Sweep|Send|Pick|Look|Use)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    return actionWord.match(messageText).hasMatch();
}

} // namespace

// Every failure message must tell the user what to do now. These tests check
// that each message has a word that asks for an action.
class TestNextStepMessages : public QObject {
    Q_OBJECT

private slots:
    void staging_messagesNameAnAction()
    {
        QVERIFY(namesAnAction(TaskNoticeText::brainNotActiveNextStep()));
        QVERIFY(namesAnAction(TaskNoticeText::failedWithNoAdviceNextStep()));
        QVERIFY(namesAnAction(TaskNoticeText::couldNotFileDraftNextStep()));
        QVERIFY(namesAnAction(TaskNoticeText::couldNotMoveToAppliedText()));
        QVERIFY(namesAnAction(TaskNoticeText::markedAsSentText()));
    }

    void stagingPacket_messagesNameAnAction()
    {
        QVERIFY(namesAnAction(StagingPacketNoticeText::couldNotRecordTickNextStep()));
        QVERIFY(namesAnAction(StagingPacketNoticeText::couldNotRemovePieceNextStep()));
        QVERIFY(namesAnAction(StagingPacketNoticeText::couldNotAddPieceNextStep()));
    }

    void taskReplyReader_emptyAnswerNamesAnAction()
    {
        const TaskOutcome outcome =
            TaskReplyReader().read(AiBrainTaskKind::ParsePosting, QStringLiteral("  "));
        QVERIFY(!outcome.succeeded);
        QVERIFY2(namesAnAction(outcome.whatToDoNextText),
                 qPrintable(outcome.whatToDoNextText));
    }

    void jobSites_messagesNameAnAction()
    {
        const QString site = QStringLiteral("Remotive");
        QVERIFY(namesAnAction(JobSiteFailureText::refusedRequest(site, 403)));
        QVERIFY(namesAnAction(JobSiteFailureText::couldNotReach(site, QStringLiteral("timeout"))));
        QVERIFY(namesAnAction(JobSiteFailureText::answeredWithWebPage(site)));
        QVERIFY(namesAnAction(JobSiteFailureText::sentNoJobs(site)));
    }

    void brainChat_failureUsesTheRepliesStep()
    {
        const QString text = BrainChatNoticeText::answerFailedText(
            QStringLiteral("The key was refused."), QStringLiteral("Paste a new key."));
        QVERIFY(text.contains(QStringLiteral("Paste a new key.")));
    }

    void brainChat_failureWithNoStepStillNamesAnAction()
    {
        const QString text = BrainChatNoticeText::answerFailedText(
            QStringLiteral("The key was refused."), QString());
        QVERIFY2(namesAnAction(text), qPrintable(text));
        QVERIFY(namesAnAction(BrainChatNoticeText::providerWentAwayText()));
    }

    void jobSites_messagesUseTheNamesOnScreen()
    {
        // The button on Discoveries is "Scout now". The app never shows the
        // word "sweep", so the messages must not use it. They also must not
        // promise that the other sites work, because nothing checked that.
        const QString site = QStringLiteral("Remotive");
        const QStringList messages = {
            JobSiteFailureText::refusedRequest(site, 403),
            JobSiteFailureText::couldNotReach(site, QStringLiteral("timeout")),
            JobSiteFailureText::answeredWithWebPage(site),
            JobSiteFailureText::sentNoJobs(site),
        };
        for (const QString &message : messages) {
            QVERIFY2(!message.contains(QStringLiteral("sweep"), Qt::CaseInsensitive),
                     qPrintable(message));
            QVERIFY2(!message.contains(QStringLiteral("other sites still work")),
                     qPrintable(message));
            QVERIFY2(message.contains(QStringLiteral("Scout now")), qPrintable(message));
        }
    }

    void stagingPacket_addNoteMessageDoesNotPointAtAMissingButton()
    {
        // There is no button to add a note, so the message must not say to
        // add it again.
        const QString message = StagingPacketNoticeText::couldNotAddPieceNextStep();
        QVERIFY2(!message.contains(QStringLiteral("Add the note")), qPrintable(message));
        QVERIFY2(namesAnAction(message), qPrintable(message));
    }

    void moonlight_messagesUseTheTabNameOnScreen()
    {
        const QString name = QStringLiteral("Resume.pdf");
        for (const QString &message : { MoonlightNoticeText::foundNothing(),
                                        MoonlightNoticeText::noWordsToRead(name) }) {
            QVERIFY2(message.contains(QStringLiteral("Experience & Education")),
                     qPrintable(message));
        }
    }

    void moonlight_messagesNameAnAction()
    {
        const QString name = QStringLiteral("Resume.pdf");
        QVERIFY(namesAnAction(MoonlightNoticeText::failureText(QStringLiteral("It failed."), QString())));
        QVERIFY(namesAnAction(MoonlightNoticeText::answerWasWrongShape()));
        QVERIFY(namesAnAction(MoonlightNoticeText::answerCouldNotBeRead()));
        QVERIFY(namesAnAction(MoonlightNoticeText::foundNothing()));
        QVERIFY(namesAnAction(MoonlightNoticeText::noWordsToRead(name)));
        QVERIFY(namesAnAction(MoonlightNoticeText::noWordsToLayOut(name)));
        QVERIFY(namesAnAction(MoonlightNoticeText::sentNothingBack()));
        QVERIFY(namesAnAction(MoonlightNoticeText::answerCutOff(10, 100)));
    }
};

QTEST_GUILESS_MAIN(TestNextStepMessages)
#include "tst_NextStepMessages.moc"
