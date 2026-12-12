#include <QTest>

#include "logic/prodocs/DocumentKind.h"
#include "logic/prodocs/DroppedFileClassifier.h"

// Tests for DroppedFileClassifier, which guesses what kind of document a
// dropped file is from its name and its words.
class TestDroppedFileClassifier : public QObject {
    Q_OBJECT

private slots:
    void aReferenceLetterIsFiledAsAReference()
    {
        const DroppedFileClassifier classifier;
        QCOMPARE(classifier.classifyDocument(QStringLiteral("/docs/Reference letter.pdf"),
                                             QString()),
                 DocumentKind::Reference);
        QCOMPARE(classifier.classifyDocument(
                     QStringLiteral("/docs/Recommendation Letter.docx"), QString()),
                 DocumentKind::Reference);
    }

    void aCoverLetterIsStillFiledAsACoverLetter()
    {
        const DroppedFileClassifier classifier;
        QCOMPARE(classifier.classifyDocument(QStringLiteral("/docs/Cover letter.pdf"),
                                             QString()),
                 DocumentKind::CoverLetter);
        QCOMPARE(classifier.classifyDocument(QStringLiteral("/docs/coverletter_acme.pdf"),
                                             QString()),
                 DocumentKind::CoverLetter);
    }

    void aTieBetweenTwoKindsIsFiledAsOther()
    {
        // The name says resume AND cover letter. The app does not guess
        // which. "Other" is honest, and the user can fix it in one click.
        const DroppedFileClassifier classifier;
        QCOMPARE(classifier.classifyDocument(
                     QStringLiteral("/docs/Resume and cover.pdf"), QString()),
                 DocumentKind::Other);
    }
};

QTEST_GUILESS_MAIN(TestDroppedFileClassifier)
#include "tst_DroppedFileClassifier.moc"
