#include <QTest>

#include "logic/prodocs/WordDocumentReader.h"

// Tests for the text WordDocumentReader pulls out of a Word file's XML.
class TestWordDocumentReader : public QObject {
    Q_OBJECT

private slots:
    void anEscapedAmpersandIsDecodedOnlyOnce()
    {
        // The document says "&lt;" in plain words. Word saves the "&" as
        // "&amp;". Decoding must give back "&lt;", not "<".
        const QString documentXml = QStringLiteral(
            "<w:p><w:r><w:t>Type &amp;lt; for less than</w:t></w:r></w:p>");
        QCOMPARE(WordDocumentReader::plainTextFromWordXml(documentXml),
                 QStringLiteral("Type &lt; for less than"));
    }

    void numberEscapesAreDecoded()
    {
        // &#8217; is a curly apostrophe. &#x2014; is a long dash.
        const QString documentXml = QStringLiteral(
            "<w:p><w:r><w:t>Matt&#8217;s resume &#x2014; 2026</w:t></w:r></w:p>");
        QCOMPARE(WordDocumentReader::plainTextFromWordXml(documentXml),
                 QStringLiteral("Matt’s resume — 2026"));
    }

    void namedEscapesStillWork()
    {
        const QString documentXml = QStringLiteral(
            "<w:p><w:r><w:t>R&amp;D &lt;C++&gt; &quot;Qt&quot; &apos;QML&apos;</w:t></w:r></w:p>");
        QCOMPARE(WordDocumentReader::plainTextFromWordXml(documentXml),
                 QStringLiteral("R&D <C++> \"Qt\" 'QML'"));
    }
};

QTEST_GUILESS_MAIN(TestWordDocumentReader)
#include "tst_WordDocumentReader.moc"
