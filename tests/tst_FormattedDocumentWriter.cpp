#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "logic/exporting/FormattedDocumentWriter.h"

// Tests for FormattedDocumentWriter, which writes markdown out as a PDF or a
// Word file. Files go to a temporary folder.
class TestFormattedDocumentWriter : public QObject {
    Q_OBJECT

private slots:
    void aWrittenPdfStartsLikeAPdf()
    {
        QTemporaryDir outputFolder;
        QVERIFY(outputFolder.isValid());
        const QString pdfPath = outputFolder.filePath(QStringLiteral("resume.pdf"));

        QString reasonText;
        QVERIFY(FormattedDocumentWriter().writePortableDocument(
            QStringLiteral("# Matt\n\nQt and C++."), pdfPath, reasonText));

        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        QVERIFY(pdfFile.read(4) == QByteArray("%PDF"));
    }

    void anOldFileIsReplacedByTheNewPdf()
    {
        QTemporaryDir outputFolder;
        QVERIFY(outputFolder.isValid());
        const QString pdfPath = outputFolder.filePath(QStringLiteral("resume.pdf"));
        QFile oldFile(pdfPath);
        QVERIFY(oldFile.open(QIODevice::WriteOnly));
        oldFile.write("old text, not a PDF");
        oldFile.close();

        QString reasonText;
        QVERIFY(FormattedDocumentWriter().writePortableDocument(
            QStringLiteral("# Matt"), pdfPath, reasonText));

        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        QVERIFY(pdfFile.read(4) == QByteArray("%PDF"));
    }

    void somethingAlreadyAtThePathDoesNotCountAsWritten()
    {
        // Something is already at the path, and the new PDF cannot be
        // written there. Here that thing is a folder, so the write must
        // fail. Finding something at the path is not proof the PDF was
        // written.
        QTemporaryDir outputFolder;
        QVERIFY(outputFolder.isValid());
        const QString pdfPath = outputFolder.filePath(QStringLiteral("resume.pdf"));
        QVERIFY(QDir(outputFolder.path()).mkdir(QStringLiteral("resume.pdf")));

        QString reasonText;
        QVERIFY(!FormattedDocumentWriter().writePortableDocument(
            QStringLiteral("# Matt"), pdfPath, reasonText));
        QVERIFY(!reasonText.isEmpty());
    }
};

QTEST_MAIN(TestFormattedDocumentWriter)
#include "tst_FormattedDocumentWriter.moc"
