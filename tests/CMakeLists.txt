# Job Crush tests.
#
# The README says the core works without a window. These tests check that.
# Each one builds the Logic classes it needs straight from src/, links QtCore
# and QtTest, and runs with no window. No QML and no live network.
# Two tests, Active Jobs folder and DiscoveryWorker, also link QtSql. They
# use a database file in a temporary folder, never the real one.
#
# Run them with:  ctest --test-dir build --output-on-failure

find_package(Qt6 REQUIRED COMPONENTS Core Network Test)

# One test program per test class, the way QtTest expects. The first
# argument names the program. The rest are its source files.
function(add_job_crush_test testName)
    qt_add_executable(${testName} ${ARGN})
    target_include_directories(${testName} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(${testName} PRIVATE Qt6::Core Qt6::Network Qt6::Test)
    add_test(NAME ${testName} COMMAND ${testName})
endfunction()

# The scoring behind Top Prospects, and the clearance check beside it.
add_job_crush_test(tst_ProspectScorer
    tst_ProspectScorer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/ProspectScorer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.cpp
)

# What the user is looking for: how it is cleaned up, saved and loaded.
add_job_crush_test(tst_JobSearchProfile
    tst_JobSearchProfile.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.cpp
)

# Reading the dates people type into the "Applied on" box.
add_job_crush_test(tst_TypedDateReader
    tst_TypedDateReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/TypedDateReader.cpp
)

# Reading Workday links and answers. Uses saved answers, not the network.
add_job_crush_test(tst_WorkdayBoardSource
    tst_WorkdayBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobScoutReply.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/WorkdayBoardSource.cpp
)

# The order of the cards in one board column: by date, title or company.
add_job_crush_test(tst_BoardColumnOrder
    tst_BoardColumnOrder.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/BoardColumnOrder.cpp
)

# Reading and writing the JobQuest.txt file in each job folder.
add_job_crush_test(tst_JobQuestFile
    tst_JobQuestFile.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/JobQuestFile.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/TypedDateReader.cpp
)

# The Active Jobs folder and the AI app actions need the board and the
# database to test against. The test uses a temporary folder with its own
# database file, so it writes nothing to the real user's files.
add_job_crush_test(tst_ActiveJobsFolder
    tst_ActiveJobsFolder.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobPostingRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobApplicationRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/PostingSourceRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/ActiveJobFolderRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/JobPipelines.h
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/JobPipelines.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/TypedDateReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/JobQuestFile.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/OlderJobFolderReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/JobFolderReader.h
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/JobFolderReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/ActiveJobsFolder.h
    ${CMAKE_SOURCE_DIR}/src/logic/activejobs/ActiveJobsFolder.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/aiapps/AiAppRequests.cpp
)
find_package(Qt6 REQUIRED COMPONENTS Sql)
target_link_libraries(tst_ActiveJobsFolder PRIVATE Qt6::Sql)

# Reading SmartRecruiters answers. Uses saved answers, not the network.
add_job_crush_test(tst_SmartRecruitersBoardSource
    tst_SmartRecruitersBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobScoutReply.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/SmartRecruitersBoardSource.cpp
)

# Reads the shipped data files, so a typo in one fails here.
add_job_crush_test(tst_CompanyList
    tst_CompanyList.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/CompanyList.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/CareerPreset.cpp
)
target_compile_definitions(tst_CompanyList PRIVATE JOBCRUSH_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# The background worker behind Discoveries: saving found jobs, and preparing
# the rows for a tab. Uses its own database in a temporary folder.
add_job_crush_test(tst_DiscoveryWorker
    tst_DiscoveryWorker.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobPostingRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/DiscoveryWorker.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/DiscoveryWorker.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/ProspectScorer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobSearchProfile.cpp
)
target_link_libraries(tst_DiscoveryWorker PRIVATE Qt6::Sql)

# A job is called gone only when two answers from the company's board agree.
# A fake board stands in for the network.
add_job_crush_test(tst_PostingGoneConfirmer
    tst_PostingGoneConfirmer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobScoutReply.h
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/PostingGoneConfirmer.h
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/PostingGoneConfirmer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/GreenhouseBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/LeverBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/AshbyBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/SmartRecruitersBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/WorkdayBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/TaleoBoardSource.cpp
)

# Reading Taleo's answers: the portal number, a search row, a job page, and
# Taleo links. Uses answers shaped like the live ones checked 2026-10-23.
add_job_crush_test(tst_TaleoBoardSource
    tst_TaleoBoardSource.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/JobScoutReply.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/TaleoBoardSource.cpp
)

# The file size text on the Professional Documents list.
add_job_crush_test(tst_DocumentFileSizeText
    tst_DocumentFileSizeText.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DocumentFileSizeText.h
)

# Reading jobs, schooling and skills out of resume text.
add_job_crush_test(tst_ResumeInsightParser
    tst_ResumeInsightParser.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ResumeInsightParser.cpp
)

# Guessing what kind of document a dropped file is.
add_job_crush_test(tst_DroppedFileClassifier
    tst_DroppedFileClassifier.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DroppedFileClassifier.cpp
)

# Reading the school and the first and last term out of a transcript.
add_job_crush_test(tst_AcademicTranscriptReader
    tst_AcademicTranscriptReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/AcademicTranscriptReader.cpp
)

# Turning job links into one stable form, so two links to one job match.
add_job_crush_test(tst_UrlCanonicalizer
    tst_UrlCanonicalizer.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/UrlCanonicalizer.h
)

# The companies the user is watching. No network; settings go to a temporary
# file.
add_job_crush_test(tst_FollowedEmployerRoster
    tst_FollowedEmployerRoster.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/FollowedEmployerRoster.h
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/FollowedEmployerRoster.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/CompanyList.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/jobscout/CareerPreset.cpp
)

# Pulling the text out of a Word file's XML.
add_job_crush_test(tst_WordDocumentReader
    tst_WordDocumentReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/WordDocumentReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ZipArchiveReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DeflateDecompressor.cpp
)

# Writing markdown out as a PDF or a Word file. Needs QtGui for the PDF.
add_job_crush_test(tst_FormattedDocumentWriter
    tst_FormattedDocumentWriter.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/exporting/FormattedDocumentWriter.cpp
)
find_package(Qt6 REQUIRED COMPONENTS Gui)
target_link_libraries(tst_FormattedDocumentWriter PRIVATE Qt6::Gui)
set_tests_properties(tst_FormattedDocumentWriter PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The text sent to the AI for one task. No network and no AI.
add_job_crush_test(tst_TaskInstructionWriter
    tst_TaskInstructionWriter.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/tasks/TaskInstructionWriter.cpp
)

# Saving and removing the user's campaigns. Uses its own database in a
# temporary folder.
add_job_crush_test(tst_JobApplicationRepository
    tst_JobApplicationRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobPostingRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobApplicationRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/StagedDocumentRepository.cpp
)
target_link_libraries(tst_JobApplicationRepository PRIVATE Qt6::Sql)

# The schooling and work lists on the ProDocs page. Uses its own database in a
# temporary folder.
add_job_crush_test(tst_CareerHistoryLists
    tst_CareerHistoryLists.cpp
    ${CMAKE_SOURCE_DIR}/src/viewmodel/EducationListViewModel.h
    ${CMAKE_SOURCE_DIR}/src/viewmodel/EducationListViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/viewmodel/WorkExperienceListViewModel.h
    ${CMAKE_SOURCE_DIR}/src/viewmodel/WorkExperienceListViewModel.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ProDocsIntake.h
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ProDocsIntake.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DocumentTextExtractor.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DroppedFileClassifier.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/AcademicTranscriptReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ResumeInsightParser.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/WordDocumentReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ZipArchiveReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DeflateDecompressor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/CareerHistoryRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/ProfessionalDocumentRepository.cpp
)
find_package(Qt6 REQUIRED COMPONENTS Pdf)
target_link_libraries(tst_CareerHistoryLists PRIVATE Qt6::Sql Qt6::Pdf)

# Which AI provider a pasted key looks like it belongs to.
add_job_crush_test(tst_AiKeyShape
    tst_AiKeyShape.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/aibrain/AiKeyShape.h
)

# Where an exported packet goes, and its file name.
add_job_crush_test(tst_ExportFolder
    tst_ExportFolder.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/exporting/ExportFolder.h
    ${CMAKE_SOURCE_DIR}/src/logic/AppPreferences.h
    ${CMAKE_SOURCE_DIR}/src/logic/AppPreferences.cpp
)

# The AI provider list and the "a" or "an" rule Settings uses.
add_job_crush_test(tst_ProviderNamesAndArticles
    tst_ProviderNamesAndArticles.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/PlainEnglish.h
    ${CMAKE_SOURCE_DIR}/src/logic/aibrain/AiCredential.h
)

# The order a document's kind moves through when the user clicks it.
add_job_crush_test(tst_DocumentKind
    tst_DocumentKind.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DocumentKind.h
)

# The Logic door the Staging screens use for saved packets. Uses its own
# database in a temporary folder.
add_job_crush_test(tst_ApplicationPacketKeeper
    tst_ApplicationPacketKeeper.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/tasks/ApplicationPacketKeeper.h
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/StagedDocumentRepository.cpp
)
target_link_libraries(tst_ApplicationPacketKeeper PRIVATE Qt6::Sql)

# The record methods the ProDocs lists use on ProDocsIntake. Uses its own
# database in a temporary folder.
add_job_crush_test(tst_ProDocsIntakeRecords
    tst_ProDocsIntakeRecords.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ProDocsIntake.h
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ProDocsIntake.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DocumentTextExtractor.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DroppedFileClassifier.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/AcademicTranscriptReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ResumeInsightParser.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/WordDocumentReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ZipArchiveReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DeflateDecompressor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/CareerHistoryRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/ProfessionalDocumentRepository.cpp
)
target_link_libraries(tst_ProDocsIntakeRecords PRIVATE Qt6::Sql Qt6::Pdf)

# The saved choices behind the Settings page.
add_job_crush_test(tst_AppPreferences
    tst_AppPreferences.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/AppPreferences.cpp
)

# The words a Discoveries row shows about where a job came from.
# It builds the real view model, so it uses every app source except main.cpp.
get_target_property(allAppSources jobcrush SOURCES)
list(FILTER allAppSources INCLUDE REGEX "^src/.*\\.(cpp|h)$")
list(FILTER allAppSources EXCLUDE REGEX "^src/main\\.cpp$")
list(TRANSFORM allAppSources PREPEND "${CMAKE_SOURCE_DIR}/")
add_job_crush_test(tst_DiscoveredJobRowText
    tst_DiscoveredJobRowText.cpp
    ${allAppSources}
)
find_package(Qt6 REQUIRED COMPONENTS Gui Sql Pdf)
target_link_libraries(tst_DiscoveredJobRowText PRIVATE Qt6::Gui Qt6::Sql Qt6::Pdf)

# Failure messages must tell the user what to do now. These read the words.
add_job_crush_test(tst_NextStepMessages
    tst_NextStepMessages.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/tasks/TaskReplyReader.cpp
)

# The same check for document intake and text reading. Uses a database in a
# temporary folder.
add_job_crush_test(tst_ProDocsMessages
    tst_ProDocsMessages.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/ProfessionalDocumentRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/CareerHistoryRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ProDocsIntake.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DocumentTextExtractor.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/WordDocumentReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ZipArchiveReader.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DeflateDecompressor.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/DroppedFileClassifier.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/ResumeInsightParser.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/prodocs/AcademicTranscriptReader.cpp
)
find_package(Qt6 REQUIRED COMPONENTS Sql Pdf)
target_link_libraries(tst_ProDocsMessages PRIVATE Qt6::Sql Qt6::Pdf)

# Taking a campaign off the board together with its packet. Uses its own
# database in a temporary folder.
add_job_crush_test(tst_CampaignRemover
    tst_CampaignRemover.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/CampaignRemover.h
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/JobPipelines.h
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/JobPipelines.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/pipelines/TypedDateReader.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobCrushDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobPostingRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/JobApplicationRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/PostingSourceRepository.cpp
    ${CMAKE_SOURCE_DIR}/src/model/StagedDocumentRepository.cpp
)
target_link_libraries(tst_CampaignRemover PRIVATE Qt6::Sql)

# The Moonlight chat. It uses the real brain code with a fake Ollama on this
# computer, so no live AI and no internet. It uses every app source except
# main.cpp.
add_job_crush_test(tst_BrainChatSession
    tst_BrainChatSession.cpp
    ${allAppSources}
)
target_link_libraries(tst_BrainChatSession PRIVATE Qt6::Gui Qt6::Sql Qt6::Pdf)
