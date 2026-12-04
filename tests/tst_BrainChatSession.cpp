#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/aibrain/AiBrain.h"
#include "logic/aibrain/AiBrainSoul.h"
#include "logic/aibrain/AiCredentialRoster.h"
#include "logic/brainchat/BrainChatSession.h"

// Tests for BrainChatSession.
//
// No live AI is used. The brain is Ollama, which talks only to this computer
// at localhost:11434. The test starts a small fake server on that port. The
// fake says "I have no models", so Ollama fails the answer on purpose and
// gives its own next step. The test then checks the chat shows that step.
class TestBrainChatSession : public QObject {
    Q_OBJECT

private slots:
    void aFailedAnswerShowsTheNextStepTheReplySuggested()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        useIsolatedTestSettings(folder);

        QTcpServer fakeOllama;
        if (!fakeOllama.listen(QHostAddress::LocalHost, 11434)) {
            QSKIP("Port 11434 is in use, so the fake Ollama cannot start.");
        }
        connect(&fakeOllama, &QTcpServer::newConnection, &fakeOllama, [&fakeOllama]() {
            while (QTcpSocket *socket = fakeOllama.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
                    socket->readAll();
                    const QByteArray body = "{\"models\":[]}";
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                                  "Connection: close\r\nContent-Length: "
                                  + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });

        AiCredentialRoster credentialRoster;
        AiBrainSoul soul(folder.filePath(QStringLiteral("soul")));
        AiBrain brain(credentialRoster, soul);
        brain.selectProviderKind(AiProviderKind::Ollama);
        QVERIFY(brain.isConfigured());

        BrainChatSession session(brain);
        session.sendHumanMessage(QStringLiteral("Hello"));
        QTRY_VERIFY_WITH_TIMEOUT(!session.brainIsResponding(), 5000);

        const BrainChatMessage lastMessage = session.messageAt(session.messageCount() - 1);
        QVERIFY(lastMessage.author == BrainChatMessage::Author::SystemNotice);
        QVERIFY2(lastMessage.messageText.contains(QStringLiteral("ollama pull")),
                 qPrintable(lastMessage.messageText));
    }
};

QTEST_GUILESS_MAIN(TestBrainChatSession)
#include "tst_BrainChatSession.moc"
