#include <QTest>

#include "logic/prodocs/DocumentKind.h"

// Tests for DocumentKind::nextDocumentKindAfter. It pins what the click on a
// document's kind did in ProDocsPage.qml before the rule moved to C++.
class TestDocumentKind : public QObject {
    Q_OBJECT

private slots:
    void eachKindMovesToTheNextOne()
    {
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Resume),
                 DocumentKind::CoverLetter);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::CoverLetter),
                 DocumentKind::Transcript);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Transcript),
                 DocumentKind::Certification);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Certification),
                 DocumentKind::Reference);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Reference),
                 DocumentKind::Photo);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Photo),
                 DocumentKind::Other);
    }

    void afterTheLastKindComesTheFirst()
    {
        QCOMPARE(DocumentKind::nextDocumentKindAfter(DocumentKind::Other),
                 DocumentKind::Resume);
    }

    void anUnknownKindMovesToTheFirst()
    {
        QCOMPARE(DocumentKind::nextDocumentKindAfter(QStringLiteral("menu")),
                 DocumentKind::Resume);
        QCOMPARE(DocumentKind::nextDocumentKindAfter(QString()), DocumentKind::Resume);
    }
};

QTEST_GUILESS_MAIN(TestDocumentKind)
#include "tst_DocumentKind.moc"
