#include <QTest>

#include "logic/prodocs/DocumentFileSizeText.h"

// Tests for the file size text on the Professional Documents list.
class TestDocumentFileSizeText : public QObject {
    Q_OBJECT

private slots:
    void smallFilesShowBytesAndKilobytes()
    {
        QCOMPARE(fileSizeTextFor(0), QString());
        QCOMPARE(fileSizeTextFor(812), QStringLiteral("812 bytes"));
        QCOMPARE(fileSizeTextFor(54 * 1024 + 300), QStringLiteral("54 KB"));
    }

    void aMegabyteAndAHalfShowsOnePointFive()
    {
        const qint64 oneAndAHalfMegabytes = 1024 * 1024 + 512 * 1024;
        QCOMPARE(fileSizeTextFor(oneAndAHalfMegabytes), QStringLiteral("1.5 MB"));
    }

    void aSizeJustUnderTheNextMegabyteShowsPointNine()
    {
        const qint64 justUnderTwoMegabytes = 2 * 1024 * 1024 - 1;
        QCOMPARE(fileSizeTextFor(justUnderTwoMegabytes), QStringLiteral("1.9 MB"));
    }
};

QTEST_GUILESS_MAIN(TestDocumentFileSizeText)
#include "tst_DocumentFileSizeText.moc"
