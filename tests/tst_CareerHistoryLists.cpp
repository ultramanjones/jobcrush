#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include "IsolatedTestSettings.h"
#include "logic/prodocs/ProDocsIntake.h"
#include "model/CareerHistoryRepository.h"
#include "model/JobCrushDatabase.h"
#include "model/ProfessionalDocumentRepository.h"
#include "viewmodel/EducationListViewModel.h"
#include "viewmodel/WorkExperienceListViewModel.h"

// Tests for the two career history lists on the ProDocs page: schooling and
// work. Uses a database in a temporary folder, never the real one.
class TestCareerHistoryLists : public QObject {
    Q_OBJECT

private:
    QTemporaryDir workFolder;
    std::unique_ptr<JobCrushDatabase> database;
    std::unique_ptr<CareerHistoryRepository> careerRepository;
    std::unique_ptr<ProfessionalDocumentRepository> documentRepository;
    std::unique_ptr<ProDocsIntake> intake;

    // Makes every update to the table fail, the way a full disk or a locked
    // database would.
    void makeEveryUpdateFail(const QString &tableName)
    {
        QSqlQuery triggerQuery(database->connection());
        QVERIFY2(triggerQuery.exec(QStringLiteral(
                     "CREATE TRIGGER refuseUpdate BEFORE UPDATE ON %1 "
                     "BEGIN SELECT RAISE(ABORT, 'refused by the test'); END")
                     .arg(tableName)),
                 qPrintable(triggerQuery.lastError().text()));
    }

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

    void aSchoolEditThatFailsToSaveIsNotShownAsSaved()
    {
        EducationRecord schooling;
        schooling.schoolName = QStringLiteral("Lakeside State University");
        QVERIFY(careerRepository->insertEducationRecord(schooling));

        EducationListViewModel educationList(*careerRepository, *intake);
        QCOMPARE(educationList.rowCount(), 1);

        makeEveryUpdateFail(QStringLiteral("educationRecord"));
        educationList.setSchoolNameAt(0, QStringLiteral("Typed But Not Saved"));

        // The screen must show what is really saved.
        QCOMPARE(educationList.data(educationList.index(0),
                                    EducationListViewModel::SchoolNameRole).toString(),
                 QStringLiteral("Lakeside State University"));
    }

    void aWorkEditThatFailsToSaveIsNotShownAsSaved()
    {
        WorkExperience job;
        job.employerName = QStringLiteral("Acme Robotics");
        QVERIFY(careerRepository->insertWorkExperience(job));

        WorkExperienceListViewModel workList(*careerRepository, *intake);
        QCOMPARE(workList.rowCount(), 1);

        makeEveryUpdateFail(QStringLiteral("workExperience"));
        workList.setEmployerNameAt(0, QStringLiteral("Typed But Not Saved"));

        QCOMPARE(workList.data(workList.index(0),
                               WorkExperienceListViewModel::EmployerNameRole).toString(),
                 QStringLiteral("Acme Robotics"));
    }

    void anEditThatSavesIsShown()
    {
        EducationRecord schooling;
        schooling.schoolName = QStringLiteral("Lakeside State University");
        QVERIFY(careerRepository->insertEducationRecord(schooling));

        EducationListViewModel educationList(*careerRepository, *intake);
        educationList.setSchoolNameAt(0, QStringLiteral("Lakeside State College"));

        QCOMPARE(educationList.data(educationList.index(0),
                                    EducationListViewModel::SchoolNameRole).toString(),
                 QStringLiteral("Lakeside State College"));
        QCOMPARE(careerRepository->loadAllEducationRecords().first().schoolName,
                 QStringLiteral("Lakeside State College"));
    }
};

QTEST_GUILESS_MAIN(TestCareerHistoryLists)
#include "tst_CareerHistoryLists.moc"
