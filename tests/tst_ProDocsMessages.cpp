#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "model/CareerHistoryRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/ProfessionalDocumentRepository.h"
#include "logic/prodocs/DocumentTextExtractor.h"
#include "logic/prodocs/ProDocsIntake.h"

namespace {

// True when the message has a word that tells the user to do something.
bool namesAnAction(const QString &messageText)
{
    static const QRegularExpression actionWord(QStringLiteral(
        "\\b(Press|Open|Click|Drop|Drag|Close|Copy|Check|Add|Sweep|Send|Pick|Look|Use|Remove|Save)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    return actionWord.match(messageText).hasMatch();
}

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

} // namespace

// Failure messages from document intake must tell the user what to do now.
class TestProDocsMessages : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(folder.isValid());
        database = std::make_unique<JobCrushDatabase>();
        QVERIFY(database->openAtFilePath(folder.filePath(QStringLiteral("test.db"))));
        documents = std::make_unique<ProfessionalDocumentRepository>(*database);
        career = std::make_unique<CareerHistoryRepository>(*database);
    }

    void extractor_unreadableTextFileNamesAnAction()
    {
        const auto result = DocumentTextExtractor().extractTextFrom(
            folder.filePath(QStringLiteral("missing.txt")));
        QVERIFY2(namesAnAction(result.note), qPrintable(result.note));
    }

    void extractor_brokenPdfNamesAnAction()
    {
        const QString path = folder.filePath(QStringLiteral("broken.pdf"));
        writeFile(path, "this is not a pdf");
        const auto result = DocumentTextExtractor().extractTextFrom(path);
        QVERIFY2(namesAnAction(result.note), qPrintable(result.note));
    }

    void extractor_unreadableKindNamesAnAction()
    {
        const QString path = folder.filePath(QStringLiteral("letter.rtf"));
        writeFile(path, "{\\rtf1 hello}");
        const auto result = DocumentTextExtractor().extractTextFrom(path);
        QVERIFY2(namesAnAction(result.note), qPrintable(result.note));
    }

    void extractor_imageNamesAnAction()
    {
        const QString path = folder.filePath(QStringLiteral("photo.png"));
        writeFile(path, "not really a png");
        const auto result = DocumentTextExtractor().extractTextFrom(path);
        QVERIFY2(namesAnAction(result.note), qPrintable(result.note));
    }

    void intake_emptyDropNamesAnAction()
    {
        ProDocsIntake intake(*documents, *career, folder.path());
        const QString spoken = intake.acceptDroppedFiles({});
        QVERIFY2(namesAnAction(spoken), qPrintable(spoken));
    }

    void intake_failedCopyNamesAnAction()
    {
        // A plain file where the storage folder should be, so no copy can be made.
        const QString blocker = folder.filePath(QStringLiteral("blocker"));
        writeFile(blocker, "x");
        const QString dropped = folder.filePath(QStringLiteral("resume.txt"));
        writeFile(dropped, "Jane Doe");
        ProDocsIntake intake(*documents, *career, blocker);
        const QString spoken = intake.acceptDroppedFiles({ dropped });
        QVERIFY2(spoken.contains(QStringLiteral("copy")), qPrintable(spoken));
        QVERIFY2(namesAnAction(spoken), qPrintable(spoken));
    }

    void intake_emptyDropDoesNotTalkAboutFoldersAndNamesPictures()
    {
        ProDocsIntake intake(*documents, *career, folder.path());
        const QString spoken = intake.acceptDroppedFiles({});
        QVERIFY2(spoken.contains(QStringLiteral("Nothing came through")), qPrintable(spoken));
        QVERIFY2(!spoken.contains(QStringLiteral("folder"), Qt::CaseInsensitive),
                 qPrintable(spoken));
        QVERIFY2(spoken.contains(QStringLiteral("picture"), Qt::CaseInsensitive),
                 qPrintable(spoken));
    }

    void intake_aDroppedFolderGetsItsOwnMessage()
    {
        QTemporaryDir storage;
        QTemporaryDir droppedFolder;
        ProDocsIntake intake(*documents, *career, storage.path());
        const QString spoken = intake.acceptDroppedFiles({ droppedFolder.path() });
        QVERIFY2(spoken.contains(QStringLiteral("folder")), qPrintable(spoken));
        QVERIFY2(!spoken.contains(QStringLiteral("extension")), qPrintable(spoken));
        QVERIFY2(namesAnAction(spoken), qPrintable(spoken));
    }

    void intake_aResumePointsAtTheExperienceTab()
    {
        QTemporaryDir storage;
        const QString dropped = folder.filePath(QStringLiteral("resume-for-tab-test.txt"));
        writeFile(dropped,
                  "EXPERIENCE\nAcme Robotics | Software Engineer   2016 - 2019\n");
        ProDocsIntake intake(*documents, *career, storage.path());
        const QString spoken = intake.acceptDroppedFiles({ dropped });
        QVERIFY2(spoken.contains(QStringLiteral("Experience & Education")), qPrintable(spoken));
        QVERIFY2(!spoken.contains(QStringLiteral("below")), qPrintable(spoken));
    }

    void intake_aPhotoDoesNotClaimJobsWereRead()
    {
        // Nothing is read from a photo, so the message must not ask the user
        // to check jobs and schooling.
        QTemporaryDir storage;
        const QString dropped = folder.filePath(QStringLiteral("headshot.png"));
        writeFile(dropped, "not really a picture");
        ProDocsIntake intake(*documents, *career, storage.path());
        const QString spoken = intake.acceptDroppedFiles({ dropped });
        QVERIFY2(spoken.contains(QStringLiteral("filed under ProDocs")), qPrintable(spoken));
        QVERIFY2(!spoken.contains(QStringLiteral("jobs and schooling")), qPrintable(spoken));
        QVERIFY2(!spoken.contains(QStringLiteral("below")), qPrintable(spoken));
    }

private:
    QTemporaryDir folder;
    std::unique_ptr<JobCrushDatabase> database;
    std::unique_ptr<ProfessionalDocumentRepository> documents;
    std::unique_ptr<CareerHistoryRepository> career;
};

QTEST_GUILESS_MAIN(TestProDocsMessages)
#include "tst_ProDocsMessages.moc"
