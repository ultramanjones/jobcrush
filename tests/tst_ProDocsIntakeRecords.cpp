#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/prodocs/DocumentKind.h"
#include "logic/prodocs/ProDocsIntake.h"
#include "model/CareerHistoryRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/ProfessionalDocumentRepository.h"

// Tests for the record methods on ProDocsIntake. The ProDocs page's lists
// now read and edit saved records through these, not through the
// repositories. They pin what the lists got before. Uses a database in a
// temporary folder.
class TestProDocsIntakeRecords : public QObject {
    Q_OBJECT

private:
    QTemporaryDir workFolder;
    std::unique_ptr<JobCrushDatabase> database;
    std::unique_ptr<CareerHistoryRepository> careerRepository;
    std::unique_ptr<ProfessionalDocumentRepository> documentRepository;
    std::unique_ptr<ProDocsIntake> intake;

private slots:
    void initTestCase()
    {
        QVERIFY(workFolder.isValid());
        useIsolatedTestSettings(workFolder);
    }

    void init()
    {
        static int databaseNumber = 0;
        database = std::make_unique<JobCrushDatabase>();
        QVERIFY(database->openAtFilePath(
            workFolder.filePath(QStringLiteral("jobcrush-%1.sqlite").arg(++databaseNumber))));
        careerRepository = std::make_unique<CareerHistoryRepository>(*database);
        documentRepository = std::make_unique<ProfessionalDocumentRepository>(*database);
        intake = std::make_unique<ProDocsIntake>(*documentRepository, *careerRepository,
                                                 workFolder.path());
    }

    void cleanup()
    {
        intake.reset();
        documentRepository.reset();
        careerRepository.reset();
        database.reset();
    }

    void educationRecordsAreAddedSavedAndRemoved()
    {
        EducationRecord schooling;
        schooling.schoolName = QStringLiteral("Lakeside State University");
        QVERIFY(intake->addEducationRecord(schooling));
        QVERIFY(schooling.educationRecordId > 0);

        schooling.schoolName = QStringLiteral("Lakeside State College");
        QVERIFY(intake->saveEducationRecord(schooling));
        QCOMPARE(intake->loadAllEducationRecords().count(), 1);
        QCOMPARE(intake->loadAllEducationRecords().first().schoolName,
                 QStringLiteral("Lakeside State College"));
        QCOMPARE(careerRepository->loadAllEducationRecords().first().schoolName,
                 QStringLiteral("Lakeside State College"));

        QVERIFY(intake->removeEducationRecord(schooling.educationRecordId));
        QCOMPARE(intake->loadAllEducationRecords().count(), 0);
        QVERIFY(intake->lastCareerHistoryErrorText().isEmpty());
    }

    void workExperiencesAreAddedSavedAndRemoved()
    {
        WorkExperience job;
        job.employerName = QStringLiteral("Acme Robotics");
        QVERIFY(intake->addWorkExperience(job));
        QVERIFY(job.workExperienceId > 0);

        job.roleTitle = QStringLiteral("Qt Developer");
        QVERIFY(intake->saveWorkExperience(job));
        QCOMPARE(intake->loadAllWorkExperiences().first().roleTitle,
                 QStringLiteral("Qt Developer"));

        QVERIFY(intake->removeWorkExperience(job.workExperienceId));
        QCOMPARE(intake->loadAllWorkExperiences().count(), 0);
    }

    void documentRecordsAreListedReclassifiedAndForgotten()
    {
        ProfessionalDocument document;
        document.documentKind = DocumentKind::CoverLetter;
        document.displayName = QStringLiteral("Reference letter.pdf");
        document.importedTimestamp = QDateTime::currentDateTime();
        QVERIFY(documentRepository->insertProfessionalDocument(document));

        QCOMPARE(intake->loadAllProfessionalDocuments().count(), 1);
        QVERIFY(intake->setDocumentKind(document.professionalDocumentId,
                                        DocumentKind::Reference));
        QCOMPARE(intake->loadAllProfessionalDocuments().first().documentKind,
                 DocumentKind::Reference);

        QVERIFY(intake->removeProfessionalDocumentRecord(document.professionalDocumentId));
        QCOMPARE(intake->loadAllProfessionalDocuments().count(), 0);
        QVERIFY(intake->lastDocumentErrorText().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestProDocsIntakeRecords)
#include "tst_ProDocsIntakeRecords.moc"
