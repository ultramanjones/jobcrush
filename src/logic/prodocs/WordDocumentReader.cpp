#include "WordDocumentReader.h"

#include <QDebug>
#include <QRegularExpression>

#include "ZipArchiveReader.h"

namespace {

// Where Word keeps the body text inside the archive. Always this path — it is
// fixed by the Office Open XML standard, not chosen by whoever saved the file.
const QString wordBodyEntryName = QStringLiteral("word/document.xml");

} // namespace

// Turns Word's XML into plain readable text.
//
// The tags that matter:
//   <w:t>…</w:t>   holds the actual characters
//   </w:p>         ends a paragraph — becomes a line break
//   <w:tab/>       becomes a tab, which keeps table-like layouts readable
//   <w:br/>        a line break inside a paragraph
//   </w:tc>        ends a table cell — becomes a tab
//   </w:tr>        ends a table row — becomes a line break
// Everything else is styling and is discarded.
//
// This works on the XML as text with regular expressions. It does not use
// an XML parser. That is enough here because only the characters are kept,
// never the structure.
//
// The steps, in order:
//   1. Turn the tags above into line breaks and tabs.
//   2. Delete every other tag. What is left is the text inside <w:t>.
//   3. Turn XML escapes such as &amp; and &#8217; back into the characters
//      they stand for, in one pass.
//   4. Tidy up the blank space left behind.
QString WordDocumentReader::plainTextFromWordXml(const QString &documentXml)
{
    QString workingText = documentXml;

    // Step 1. Structure first, while the tags are still there to recognise.
    static const QRegularExpression paragraphEndPattern(
        QStringLiteral("</w:p>"), QRegularExpression::CaseInsensitiveOption);
    workingText.replace(paragraphEndPattern, QStringLiteral("\n"));

    // "<w:br", then any spaces, then an optional "/", then ">". This matches
    // "<w:br/>", "<w:br />" and "<w:br>". It does not match a <w:br> that
    // carries attributes, such as <w:br w:type="page"/>. Those are removed
    // in step 2 with no line break.
    static const QRegularExpression lineBreakPattern(
        QStringLiteral("<w:br\\s*/?>"), QRegularExpression::CaseInsensitiveOption);
    workingText.replace(lineBreakPattern, QStringLiteral("\n"));

    static const QRegularExpression tabPattern(
        QStringLiteral("<w:tab\\s*/?>"), QRegularExpression::CaseInsensitiveOption);
    workingText.replace(tabPattern, QStringLiteral("\t"));

    // A table cell ending is a column boundary — worth a tab so a transcript
    // laid out as a table doesn't come out as one long run of words.
    static const QRegularExpression tableCellEndPattern(
        QStringLiteral("</w:tc>"), QRegularExpression::CaseInsensitiveOption);
    workingText.replace(tableCellEndPattern, QStringLiteral("\t"));

    static const QRegularExpression tableRowEndPattern(
        QStringLiteral("</w:tr>"), QRegularExpression::CaseInsensitiveOption);
    workingText.replace(tableRowEndPattern, QStringLiteral("\n"));

    // Step 2. Every remaining tag goes: "<", then anything that is not ">",
    // then ">".
    static const QRegularExpression anyTagPattern(QStringLiteral("<[^>]*>"));
    workingText.remove(anyTagPattern);

    // Step 3. Decode XML's escapes in ONE pass, left to right. Each escape
    // is decoded once, and the text it turns into is never read again. So
    // "&amp;lt;" becomes "&lt;", which is what the document says. Decoding
    // "&amp;" first and then "&lt;" would wrongly give "<".
    //
    // The escapes:
    //   &amp; &lt; &gt; &quot; &apos;   the five named ones
    //   &#8217;                          a character by its decimal number
    //   &#x2019;                         a character by its hex number
    // A number that is not a real character is left as it is.
    //
    // Then the non-breaking space Word uses often becomes a plain space.
    static const QRegularExpression escapePattern(
        QStringLiteral("&(amp|lt|gt|quot|apos|#[0-9]+|#[xX][0-9a-fA-F]+);"));
    QString decodedText;
    int copiedUpTo = 0;
    QRegularExpressionMatchIterator escapes = escapePattern.globalMatch(workingText);
    while (escapes.hasNext()) {
        const QRegularExpressionMatch escape = escapes.next();
        decodedText += workingText.mid(copiedUpTo, escape.capturedStart() - copiedUpTo);
        copiedUpTo = escape.capturedEnd();

        const QString escapeName = escape.captured(1);
        if (escapeName == QStringLiteral("amp")) {
            decodedText += QLatin1Char('&');
        } else if (escapeName == QStringLiteral("lt")) {
            decodedText += QLatin1Char('<');
        } else if (escapeName == QStringLiteral("gt")) {
            decodedText += QLatin1Char('>');
        } else if (escapeName == QStringLiteral("quot")) {
            decodedText += QLatin1Char('"');
        } else if (escapeName == QStringLiteral("apos")) {
            decodedText += QLatin1Char('\'');
        } else {
            // A number escape. "#x..." is hex. "#..." is decimal.
            const bool isHex = escapeName.at(1) == QLatin1Char('x')
                || escapeName.at(1) == QLatin1Char('X');
            bool numberRead = false;
            const uint characterNumber = isHex
                ? escapeName.mid(2).toUInt(&numberRead, 16)
                : escapeName.mid(1).toUInt(&numberRead, 10);
            const bool isRealCharacter = numberRead && characterNumber > 0
                && characterNumber <= 0x10FFFF
                && !(characterNumber >= 0xD800 && characterNumber <= 0xDFFF);
            if (isRealCharacter) {
                const char32_t character = characterNumber;
                decodedText += QString::fromUcs4(&character, 1);
            } else {
                decodedText += escape.captured(0);
            }
        }
    }
    decodedText += workingText.mid(copiedUpTo);
    workingText = decodedText;
    workingText.replace(QChar(0x00A0), QLatin1Char(' '));

    // Step 4. Tidy the blank space that stripping always leaves behind.
    // Spaces and tabs at the end of a line are dropped. Then three or more
    // line breaks in a row become two, so there is never more than one
    // blank line between paragraphs.
    static const QRegularExpression trailingSpacePattern(QStringLiteral("[ \\t]+\\n"));
    workingText.replace(trailingSpacePattern, QStringLiteral("\n"));
    static const QRegularExpression runOfBlankLinesPattern(QStringLiteral("\\n{3,}"));
    workingText.replace(runOfBlankLinesPattern, QStringLiteral("\n\n"));

    return workingText.trimmed();
}

QString WordDocumentReader::readTextFrom(const QString &wordDocumentFilePath,
                                         QString &reasonText) const
{
    reasonText.clear();

    const ZipArchiveReader archiveReader(wordDocumentFilePath);
    if (!archiveReader.isOpen()) {
        reasonText = QStringLiteral("Job Crush couldn't open that Word file — it may be "
                                    "damaged, or still downloading. Try opening it in "
                                    "Word, saving it again, and dropping the new copy in.");
        return QString();
    }

    if (!archiveReader.containsEntry(wordBodyEntryName)) {
        qWarning().noquote() << QStringLiteral(
            "WordDocumentReader::readTextFrom: \"%1\" has no %2"
            " — it is a ZIP archive but not a Word document")
                .arg(wordDocumentFilePath, wordBodyEntryName);
        // A .docx that has no word/document.xml is almost always something
        // else wearing the extension — most often an old .doc renamed.
        reasonText = QStringLiteral("That file is named .docx but isn't shaped like a "
                                    "Word document inside. If it started life as an "
                                    "older .doc, open it in Word and use Save As to make "
                                    "a real .docx or a PDF, then drop that in.");
        return QString();
    }

    bool found = false;
    const QByteArray documentXmlBytes = archiveReader.readEntry(wordBodyEntryName, found);
    if (!found || documentXmlBytes.isEmpty()) {
        qWarning().noquote() << QStringLiteral(
            "WordDocumentReader::readTextFrom: could not unpack %1 from \"%2\"")
                .arg(wordBodyEntryName, wordDocumentFilePath);
        reasonText = QStringLiteral("Job Crush found the text inside that Word file but "
                                    "couldn't unpack it. Opening it in Word and saving a "
                                    "fresh copy usually sorts it out — or export it as a "
                                    "PDF and drop that in instead.");
        return QString();
    }

    const QString documentText = plainTextFromWordXml(QString::fromUtf8(documentXmlBytes));
    if (documentText.isEmpty()) {
        reasonText = QStringLiteral("That Word document opened, but there are no words "
                                    "in it — it may be empty, or everything in it may be "
                                    "a picture.");
    }
    return documentText;
}
