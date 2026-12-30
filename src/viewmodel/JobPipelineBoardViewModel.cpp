#include "JobPipelineBoardViewModel.h"

#include <QDebug>
#include <QDesktopServices>
#include <QLocale>
#include <QUrl>
#include <QUrlQuery>
#include <QVariantMap>

#include "../logic/pipelines/CampaignRemover.h"
#include "../logic/AppPreferences.h"
#include "../logic/activejobs/ActiveJobsFolder.h"
#include "../logic/jobscout/AtsBoardIdentity.h"
#include "../logic/jobscout/JobScout.h"
#include "../logic/jobscout/JobSourceDescriptor.h"
#include "../logic/pipelines/JobPipelines.h"
#include "../logic/pipelines/PostingStillListedChecker.h"
#include "../logic/pipelines/TypedDateReader.h"

namespace {

// The board's columns, left to right. One list, read by the view.
const PipelineStage stagesInBoardOrder[] = {
    PipelineStage::Saved,
    PipelineStage::Applied,
    PipelineStage::Interview,
    PipelineStage::Offer,
    PipelineStage::Closed,
    PipelineStage::Escaped,
};

// What each column is called on screen. Not the storage word: "saved" is how
// it is written down, "Scouted" is what it means to the person looking at it.
QString displayLabelFor(PipelineStage pipelineStage)
{
    switch (pipelineStage) {
    case PipelineStage::Saved:     return QStringLiteral("Scouted");
    case PipelineStage::Applied:   return QStringLiteral("Applied");
    case PipelineStage::Interview: return QStringLiteral("Interviewing");
    case PipelineStage::Offer:     return QStringLiteral("Offer");
    case PipelineStage::Closed:    return QStringLiteral("Closed");
    case PipelineStage::Escaped:   return QStringLiteral("Escaped");
    }
    return QString();
}

// What a column is for. Shown while it is empty — nobody should have to guess
// what belongs in a box, and "Offer" with nothing under it tells you nothing.
QString explanationFor(PipelineStage pipelineStage)
{
    switch (pipelineStage) {
    case PipelineStage::Saved:
        return QStringLiteral("Jobs you want. Nothing has been sent yet — this is the "
                              "pile you work from.");
    case PipelineStage::Applied:
        return QStringLiteral("You've sent it. Drag a card here the day you apply and "
                              "Job Crush remembers the date for you.");
    case PipelineStage::Interview:
        return QStringLiteral("Somebody wants to talk. Anything from a screening call "
                              "upwards belongs here.");
    case PipelineStage::Offer:
        return QStringLiteral("An offer is on the table. This is the column the whole "
                              "board exists to fill.");
    case PipelineStage::Closed:
        return QStringLiteral("Finished — turned down, withdrawn, or you said no. "
                              "Keeping them is how you see how far you got.");
    case PipelineStage::Escaped:
        return QStringLiteral("Jobs you never applied to, because the posting went "
                              "away first.");
    }
    return QString();
}

// The line shown when the mouse rests on a column's heading. It says exactly
// when a card belongs in that column, so every user sorts their cards the same
// way and the Stats page counts the same thing for everyone.
QString hoverLineFor(PipelineStage pipelineStage)
{
    switch (pipelineStage) {
    case PipelineStage::Saved:
        return QStringLiteral("You picked this job but have not applied yet.");
    case PipelineStage::Applied:
        return QStringLiteral("You sent the application. It waits here until they "
                              "set up an interview.");
    case PipelineStage::Interview:
        return QStringLiteral("Move the job here only once you have a scheduled "
                              "interview. It stays here through every round until "
                              "an offer or a no.");
    case PipelineStage::Offer:
        return QStringLiteral("They made you an offer.");
    case PipelineStage::Closed:
        return QStringLiteral("It is over: they said no, you withdrew, or you turned "
                              "it down.");
    case PipelineStage::Escaped:
        return QStringLiteral("You never applied, and the posting went away first.");
    }
    return QString();
}

// "3 Feb" — short, because a card is a glance, not a record.
QString shortDateTextFor(const QDateTime &timestamp)
{
    if (!timestamp.isValid()) {
        return QString();
    }
    return QLocale().toString(timestamp.date(), QStringLiteral("d MMM"));
}

} // namespace

JobPipelineBoardViewModel::JobPipelineBoardViewModel(JobPipelines &pipelines,
                                                     PostingStillListedChecker &stillListedChecker,
                                                     ActiveJobsFolder &activeJobsFolder,
                                                     JobScout &jobScout,
                                                     AppPreferences &appPreferences,
                                                     CampaignRemover &campaignRemover,
                                                     QObject *parent)
    : QObject(parent)
    , board(pipelines)
    , postingChecker(stillListedChecker)
    , activeJobs(activeJobsFolder)
    , scout(jobScout)
    , preferences(appPreferences)
    , campaignRemover(campaignRemover)
{
    // A card's folder path is part of the card. When a folder is made the
    // cards are served again so the link shows.
    connect(&activeJobs, &ActiveJobsFolder::folderStatusChanged, this, [this]() {
        ++boardChangeCounter;
        emit boardChanged();
    });

    connect(&activeJobs, &ActiveJobsFolder::cardsWaitingForAnAnswerChanged,
            this, &JobPipelineBoardViewModel::goneFoldersQuestionChanged);

    // Cards that came off because their job folders were deleted. The user
    // did not press anything, so the board says which jobs left and why.
    connect(&activeJobs, &ActiveJobsFolder::cardsTakenOffTheBoard, this,
            [this](const QStringList &cardNames) {
        setLastActionText(cardNames.count() == 1
            ? QStringLiteral("%1 is off the board, because its job folder was deleted.")
                  .arg(cardNames.first())
            : QStringLiteral("These are off the board, because their job folders were "
                             "deleted: %1.").arg(cardNames.join(QStringLiteral("; "))));
    });

    connect(&postingChecker, &PostingStillListedChecker::checkStatusChanged,
            this, &JobPipelineBoardViewModel::stillListedCheckChanged);

    connect(&board, &JobPipelines::boardChanged, this, [this]() {
        workOutWhichJobsCannotBeChecked();
        ++boardChangeCounter;
        emit boardChanged();
    });

    workOutWhichJobsCannotBeChecked();

    // Say what came of "look for this job elsewhere". Every ending gets a
    // sentence, including the endings that found nothing. Before this, three
    // of the five endings were silent and the user was left guessing.
    connect(&scout, &JobScout::lookingElsewhereFinished, this,
            [this](qint64 jobPostingId, JobScout::OtherPlaceSearchResult result,
                   const QString &boardDisplayName) {
        if (jobPostingId != jobPostingIdTheUserAskedAbout) {
            return; // this search started by itself, so it says nothing
        }
        jobPostingIdTheUserAskedAbout = 0;
        switch (result) {
        case JobScout::OtherPlaceSearchResult::FoundAnotherPlace:
            setLastActionText(boardDisplayName.isEmpty()
                ? QStringLiteral("Found another place to apply. The new link is on "
                                 "the card.")
                : QStringLiteral("Found it on %1. The new link is on the card, and "
                                 "the gone mark is off.").arg(boardDisplayName));
            return;
        case JobScout::OtherPlaceSearchResult::NothingElseFound:
            setLastActionText(QStringLiteral(
                "Job Crush could not find this job anywhere else. The card still has "
                "the only link it had."));
            return;
        case JobScout::OtherPlaceSearchResult::AlreadyOnTheEmployersOwnBoard:
            setLastActionText(boardDisplayName.isEmpty()
                ? QStringLiteral("The link on this card already points at the "
                                 "employer's own posting, so there is nowhere better "
                                 "to look.")
                : QStringLiteral("The link on this card already points at the job on "
                                 "%1, so there is nowhere better to look.")
                      .arg(boardDisplayName));
            return;
        case JobScout::OtherPlaceSearchResult::NothingToSearchWith:
            setLastActionText(QStringLiteral(
                "This card has no company name or no job title, so there was nothing "
                "to search with."));
            return;
        case JobScout::OtherPlaceSearchResult::JobIsNotInTheDatabase:
            setLastActionText(QStringLiteral(
                "Job Crush could not read this job out of its own database, so "
                "nothing was searched."));
            return;
        }
    });
}

int JobPipelineBoardViewModel::boardRevision() const
{
    return boardChangeCounter;
}

QString JobPipelineBoardViewModel::filterText() const
{
    return boardFilterText;
}

void JobPipelineBoardViewModel::setFilterText(const QString &newFilterText)
{
    const QString cleanText = newFilterText.trimmed();
    if (cleanText == boardFilterText) {
        return;
    }
    boardFilterText = cleanText;

    // The columns read boardRevision, so raising it makes them ask for their
    // cards again, now filtered.
    ++boardChangeCounter;
    emit boardChanged();
}

int JobPipelineBoardViewModel::totalCardCount() const
{
    return board.everyTargetedJob().count();
}

bool JobPipelineBoardViewModel::stillListedCheckIsRunning() const
{
    return postingChecker.checkIsRunning();
}

QString JobPipelineBoardViewModel::stillListedCheckText() const
{
    return postingChecker.checkStatusText();
}

void JobPipelineBoardViewModel::checkWhichJobsAreStillListed()
{
    postingChecker.checkEveryOpenCard();
}

void JobPipelineBoardViewModel::searchTheWebForJob(qint64 jobApplicationId) const
{
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        QUrl searchUrl(QStringLiteral("https://www.google.com/search"));
        QUrlQuery searchQuery;
        searchQuery.addQueryItem(QStringLiteral("q"),
                                 QStringLiteral("\"%1\" \"%2\" job")
                                     .arg(targetedJob.posting.companyName,
                                          targetedJob.posting.positionTitle));
        searchUrl.setQuery(searchQuery);
        if (!QDesktopServices::openUrl(searchUrl)) {
            qWarning().noquote() << QStringLiteral(
                "JobPipelineBoardViewModel::searchTheWebForJob: could not open the web "
                "search for job application %1 — the system browser refused it")
                    .arg(jobApplicationId);
        }
        return;
    }
    qWarning().noquote() << QStringLiteral(
        "JobPipelineBoardViewModel::searchTheWebForJob: job application %1 is not on "
        "the board").arg(jobApplicationId);
}

void JobPipelineBoardViewModel::userSaysJobIsStillOpen(qint64 jobApplicationId)
{
    // The board reloads when this works, and the card redraws without the
    // amber mark. A failure is logged where it happens.
    board.markStillOpenByUser(jobApplicationId);
}

void JobPipelineBoardViewModel::lookForOtherPlacesToApply(qint64 jobApplicationId)
{
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId == jobApplicationId) {
            // Remember the job and say what is starting BEFORE starting it.
            // Some endings come back at once, and they have to be free to
            // write over this line.
            jobPostingIdTheUserAskedAbout = targetedJob.posting.jobPostingId;
            setLastActionText(QStringLiteral("Looking for this job on %1's own board.")
                                  .arg(targetedJob.posting.companyName));
            scout.lookForOtherPlacesToApply(targetedJob.posting.jobPostingId);
            return;
        }
    }
    jobPostingIdTheUserAskedAbout = 0;
    setLastActionText(QStringLiteral(
        "That card is not on the board any more, so Job Crush did not search."));
    qWarning().noquote() << QStringLiteral(
        "JobPipelineBoardViewModel::lookForOtherPlacesToApply: job application %1 is "
        "not on the board").arg(jobApplicationId);
}

void JobPipelineBoardViewModel::openJobFolder(qint64 jobApplicationId) const
{
    const QString jobFolderPath = activeJobs.jobFolderPathForCard(jobApplicationId);
    if (jobFolderPath.isEmpty()) {
        return; // this card has no job folder yet, so there is nothing to open
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(jobFolderPath))) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelineBoardViewModel::openJobFolder: could not open \"%1\" for job "
            "application %2 — the system file manager refused it")
                .arg(jobFolderPath).arg(jobApplicationId);
    }
}

QString JobPipelineBoardViewModel::lastActionText() const
{
    return lastActionSentence;
}

void JobPipelineBoardViewModel::workOutWhichJobsCannotBeChecked()
{
    uncheckableJobSentences.clear();
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        const QString whyNot = postingChecker.whyThisJobCannotBeChecked(targetedJob);
        if (!whyNot.isEmpty()) {
            uncheckableJobSentences.insert(targetedJob.posting.jobPostingId, whyNot);
        }
    }
}

void JobPipelineBoardViewModel::setLastActionText(const QString &text)
{
    if (lastActionSentence == text) {
        return;
    }
    lastActionSentence = text;
    emit lastActionChanged();
}

void JobPipelineBoardViewModel::clearLastAction()
{
    setLastActionText(QString());
}

void JobPipelineBoardViewModel::clearStillListedCheck()
{
    postingChecker.clearCheckStatus();
}

QString JobPipelineBoardViewModel::goneFoldersQuestionText() const
{
    const QStringList cardNames = activeJobs.cardsWaitingForAnAnswer();
    if (cardNames.isEmpty()) {
        return QString();
    }
    const QString firstSentences = cardNames.count() == 1
        ? QStringLiteral("1 job folder was deleted from Active Jobs. Take its card off the "
                         "board?")
        : QStringLiteral("%1 job folders were deleted from Active Jobs. Take their cards off "
                         "the board?").arg(cardNames.count());
    return QStringLiteral("%1 They will be hidden in Discoveries too. %2.")
        .arg(firstSentences, cardNames.join(QStringLiteral("; ")));
}

void JobPipelineBoardViewModel::takeCardsWithNoFolderOffTheBoard()
{
    QString reasonText;
    activeJobs.takeCardsWithNoFolderOffTheBoard(reasonText);
    setLastActionText(reasonText);
}

void JobPipelineBoardViewModel::keepCardsWithNoFolder()
{
    QString reasonText;
    activeJobs.keepCardsWithNoFolder(reasonText);
    setLastActionText(reasonText);
}

QStringList JobPipelineBoardViewModel::stageNamesInBoardOrder() const
{
    QStringList stageNames;
    for (PipelineStage pipelineStage : stagesInBoardOrder) {
        stageNames.append(pipelineStageToStorageText(pipelineStage));
    }
    return stageNames;
}

QString JobPipelineBoardViewModel::displayLabelForStage(const QString &stageName) const
{
    return displayLabelFor(pipelineStageFromStorageText(stageName));
}

QString JobPipelineBoardViewModel::explanationForStage(const QString &stageName) const
{
    return explanationFor(pipelineStageFromStorageText(stageName));
}

QString JobPipelineBoardViewModel::hoverLineForStage(const QString &stageName) const
{
    return hoverLineFor(pipelineStageFromStorageText(stageName));
}

bool JobPipelineBoardViewModel::stageStartsFolded(const QString &stageName) const
{
    // Escaped is a record, not work to do. It is folded so it takes almost
    // no room on the board.
    return pipelineStageFromStorageText(stageName) == PipelineStage::Escaped;
}

// The name to show for the board a route is on. A board is either a job SITE
// Job Crush sweeps or an employer BOARD it reads. They are listed in two
// different places, so both are asked. Asking only one would put a lowercase
// storage name such as "ashby" on screen.
static QString sourceDisplayNameFor(const QString &sourceStorageName)
{
    bool descriptorFound = false;
    const JobSourceDescriptor descriptor =
        jobSourceDescriptorFor(sourceStorageName, descriptorFound);
    if (descriptorFound) {
        return descriptor.displayName;
    }
    const QString boardDisplayName = AtsBoardName::displayNameFor(sourceStorageName);
    if (!boardDisplayName.isEmpty()) {
        return boardDisplayName;
    }
    // A site Job Crush has no name for, such as one an outside AI wrote in a
    // JobQuest.txt: shown as written, with a capital.
    return sourceStorageName.left(1).toUpper() + sourceStorageName.mid(1);
}

QVariantList JobPipelineBoardViewModel::cardsInStage(const QString &stageName) const
{
    const PipelineStage wantedStage = pipelineStageFromStorageText(stageName);

    // The cards in this column, put in the order the user picked for it.
    QList<TargetedJob> cardsInThisColumn;
    // The search box hides every card whose company or title does not
    // contain the text. The column counts come from this list, so they
    // count only the cards that match.
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.pipelineStage != wantedStage) {
            continue;
        }
        if (!boardFilterText.isEmpty()
                && !targetedJob.posting.companyName.contains(boardFilterText, Qt::CaseInsensitive)
                && !targetedJob.posting.positionTitle.contains(boardFilterText, Qt::CaseInsensitive)) {
            continue;
        }
        cardsInThisColumn.append(targetedJob);
    }
    BoardColumnOrder::sortCards(cardsInThisColumn, columnOrderFor(stageName));

    QVariantList cards;
    for (const TargetedJob &targetedJob : std::as_const(cardsInThisColumn)) {
        QVariantMap card;
        card.insert(QStringLiteral("jobApplicationId"),
                    QVariant::fromValue(targetedJob.campaign.jobApplicationId));
        card.insert(QStringLiteral("positionTitle"), targetedJob.posting.positionTitle);
        card.insert(QStringLiteral("companyName"),   targetedJob.posting.companyName);
        card.insert(QStringLiteral("locationText"),  targetedJob.posting.locationText);
        card.insert(QStringLiteral("salaryText"),    targetedJob.posting.salaryText);
        card.insert(QStringLiteral("sourceName"),    targetedJob.posting.postingSource);
        card.insert(QStringLiteral("sourceUrl"),     targetedJob.posting.sourceUrl);
        card.insert(QStringLiteral("isRemoteRole"),  targetedJob.posting.isRemoteRole);
        card.insert(QStringLiteral("stageName"),     stageName);
        card.insert(QStringLiteral("notesText"),     targetedJob.campaign.notesText);
        card.insert(QStringLiteral("targetedText"),
                    shortDateTextFor(targetedJob.campaign.targetedTimestamp));
        card.insert(QStringLiteral("appliedText"),
                    shortDateTextFor(targetedJob.campaign.appliedTimestamp));

        // How far this job got, for the lettered blocks in the card's corner.
        // Each block has a letter and the stage it stands for. The view picks
        // the color from the stage. The blocks stay on the card wherever it
        // moves, so a card in Closed still shows whether it was applied to.
        QVariantList milestones;
        const auto addMilestone = [&milestones](const QDateTime &reachedTimestamp,
                                                PipelineStage reachedStage,
                                                const QString &letter) {
            if (reachedTimestamp.isValid()) {
                milestones.append(QVariantMap {
                    { QStringLiteral("letter"), letter },
                    { QStringLiteral("stageName"), pipelineStageToStorageText(reachedStage) } });
            }
        };
        addMilestone(targetedJob.campaign.appliedTimestamp, PipelineStage::Applied,
                     QStringLiteral("A"));
        addMilestone(targetedJob.campaign.interviewedTimestamp, PipelineStage::Interview,
                     QStringLiteral("I"));
        addMilestone(targetedJob.campaign.offeredTimestamp, PipelineStage::Offer,
                     QStringLiteral("O"));
        card.insert(QStringLiteral("milestones"), milestones);

        // The applied date as the open card shows it for editing: "8 Oct 2026".
        // The year is in it, unlike the short text on the shut card, because
        // somebody correcting a date needs to see the whole date.
        card.insert(QStringLiteral("appliedDateEditText"),
                    TypedDateReader::editableDateTextFor(
                        targetedJob.campaign.appliedTimestamp.date()));

        // A posting that has gone from the employer's board. The card says
        // so in plain words and offers a search. It is not removed: the job
        // may be listed somewhere else, and that is the user's call.
        const QDateTime goneSince = targetedJob.posting.postingGoneSinceTimestamp;
        card.insert(QStringLiteral("postingSeemsGone"), goneSince.isValid());
        card.insert(QStringLiteral("postingGoneText"),
                    goneSince.isValid()
                        ? QStringLiteral("The company's own board stopped listing this job "
                                         "on %1. Check whether it's still listed somewhere "
                                         "else.")
                              .arg(shortDateTextFor(goneSince))
                        : QString());

        // A card still in Scouted whose posting is gone was never applied
        // to, and now it cannot be. It gets a "Move to Escaped" button.
        card.insert(QStringLiteral("canMoveToEscaped"),
                    wantedStage == PipelineStage::Saved && goneSince.isValid());

        // Job Crush can only ask a job board it can read. A card whose only
        // links go to LinkedIn, to Indeed, to the company's own careers page,
        // or to a whole job board instead of one job cannot be checked at
        // all. Say so on the card. Without this line that card looks exactly
        // like a card that was checked and found still listed.
        const QString whyNot =
            uncheckableJobSentences.value(targetedJob.posting.jobPostingId);
        card.insert(QStringLiteral("cannotBeChecked"), !whyNot.isEmpty());
        card.insert(QStringLiteral("cannotBeCheckedText"), whyNot);

        // The user checked the job themselves and said it is still open.
        const QDateTime userSaysOpenSince = targetedJob.posting.userSaysStillOpenTimestamp;
        card.insert(QStringLiteral("userSaysStillOpen"), userSaysOpenSince.isValid());
        card.insert(QStringLiteral("userSaysStillOpenText"),
                    userSaysOpenSince.isValid()
                        ? QStringLiteral("You checked this job on %1: still open. Job Crush "
                                         "won't mark it gone.")
                              .arg(shortDateTextFor(userSaysOpenSince))
                        : QString());

        // The date can be set on any card that has left Scouted, and on any
        // card that already has a date. A card in Scouted or Escaped with no
        // date has not been sent, and a date box there would invite a
        // mistake.
        card.insert(QStringLiteral("appliedDateIsEditable"),
                    (wantedStage != PipelineStage::Saved
                     && wantedStage != PipelineStage::Escaped)
                        || targetedJob.campaign.appliedTimestamp.isValid());

        // Every way of reaching this job, ready for the card to list. The
        // board name is put in front of the user already spelled properly —
        // a link reading "see this one on ashby" looks like a bug.
        QVariantList routes;
        for (const PostingSource &route :
                 board.routesToJobPosting(targetedJob.posting.jobPostingId)) {
            QVariantMap routeEntry;
            routeEntry.insert(QStringLiteral("boardDisplayName"),
                              sourceDisplayNameFor(route.boardName));
            routeEntry.insert(QStringLiteral("postingUrl"), route.postingUrl);
            routes.append(routeEntry);
        }
        card.insert(QStringLiteral("postingRoutes"), routes);

        // The job's own folder, where its JobQuest.txt, resume and cover
        // letter live. Empty when it has none yet.
        card.insert(QStringLiteral("jobFolderPath"),
                    activeJobs.jobFolderPathForCard(targetedJob.campaign.jobApplicationId));

        cards.append(card);
    }
    return cards;
}

BoardColumnOrder::ColumnOrder JobPipelineBoardViewModel::columnOrderFor(
    const QString &stageName) const
{
    return BoardColumnOrder::columnOrderFromStorageText(
        preferences.boardColumnOrderText(stageName));
}

QStringList JobPipelineBoardViewModel::sortChoiceNames() const
{
    return BoardColumnOrder::sortFieldNames();
}

bool JobPipelineBoardViewModel::sortChoiceIsInUse(const QString &stageName,
                                                  const QString &sortChoiceName) const
{
    BoardColumnOrder::SortField sortField;
    if (!BoardColumnOrder::sortFieldFromName(sortChoiceName, sortField)) {
        return false;
    }
    return columnOrderFor(stageName).sortField == sortField;
}

QString JobPipelineBoardViewModel::sortButtonText(const QString &stageName,
                                                  const QString &sortChoiceName) const
{
    using BoardColumnOrder::SortDirection;
    using BoardColumnOrder::SortField;

    SortField sortField;
    if (!BoardColumnOrder::sortFieldFromName(sortChoiceName, sortField)) {
        return QString();
    }
    const BoardColumnOrder::ColumnOrder columnOrder = columnOrderFor(stageName);
    const bool inUse = columnOrder.sortField == sortField;
    const bool ascending = columnOrder.sortDirection == SortDirection::Ascending;
    const bool appliedColumn =
        pipelineStageFromStorageText(stageName) == PipelineStage::Applied;

    // A button not in use names what it sorts by. The button in use says
    // which way the column is sorted right now.
    switch (sortField) {
    case SortField::Date:
        if (!inUse) {
            return appliedColumn ? QStringLiteral("Date applied")
                                 : QStringLiteral("Date added");
        }
        return ascending ? QStringLiteral("Oldest first") : QStringLiteral("Newest first");
    case SortField::JobTitle:
        if (!inUse) {
            return QStringLiteral("Title");
        }
        return ascending ? QStringLiteral("Title A-Z") : QStringLiteral("Title Z-A");
    case SortField::CompanyName:
        if (!inUse) {
            return QStringLiteral("Company");
        }
        return ascending ? QStringLiteral("Company A-Z") : QStringLiteral("Company Z-A");
    }
    return QString();
}

QString JobPipelineBoardViewModel::sortButtonHoverText(const QString &stageName,
                                                       const QString &sortChoiceName) const
{
    using BoardColumnOrder::SortField;

    SortField sortField;
    if (!BoardColumnOrder::sortFieldFromName(sortChoiceName, sortField)) {
        return QString();
    }
    const bool inUse = columnOrderFor(stageName).sortField == sortField;
    const bool appliedColumn =
        pipelineStageFromStorageText(stageName) == PipelineStage::Applied;

    QString whatItSortsBy;
    switch (sortField) {
    case SortField::Date:
        whatItSortsBy = appliedColumn
            ? QStringLiteral("Sort by the date you applied.")
            : QStringLiteral("Sort by the date the job went on the board.");
        break;
    case SortField::JobTitle:
        whatItSortsBy = QStringLiteral("Sort by job title.");
        break;
    case SortField::CompanyName:
        whatItSortsBy = QStringLiteral("Sort by company name.");
        break;
    }
    return inUse ? whatItSortsBy + QStringLiteral(" Click again to flip the order.")
                 : whatItSortsBy;
}

void JobPipelineBoardViewModel::chooseSortFor(const QString &stageName,
                                              const QString &sortChoiceName)
{
    BoardColumnOrder::SortField clickedField;
    if (!BoardColumnOrder::sortFieldFromName(sortChoiceName, clickedField)) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelineBoardViewModel::chooseSortFor: \"%1\" is not a sort choice")
                .arg(sortChoiceName);
        return;
    }
    const BoardColumnOrder::ColumnOrder newOrder =
        BoardColumnOrder::orderAfterClicking(columnOrderFor(stageName), clickedField);
    preferences.setBoardColumnOrderText(stageName, BoardColumnOrder::storageTextFor(newOrder));

    // The columns read boardRevision, so raising it makes them ask for their
    // cards again, now in the new order.
    ++boardChangeCounter;
    emit boardChanged();
}

int JobPipelineBoardViewModel::countInStage(const QString &stageName) const
{
    return board.countInStage(pipelineStageFromStorageText(stageName));
}

void JobPipelineBoardViewModel::moveCardToStage(qint64 jobApplicationId,
                                                const QString &stageName)
{
    const PipelineStage newStage = pipelineStageFromStorageText(stageName);

    // Find the card first, so the sentence afterwards can name the job rather
    // than saying "moved" and leaving the user to work out which one.
    QString positionTitle;
    bool alreadyInThatStage = false;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        positionTitle = targetedJob.posting.positionTitle;
        alreadyInThatStage = targetedJob.campaign.pipelineStage == newStage;
        break;
    }

    if (alreadyInThatStage) {
        return; // dropped back where it started; nothing happened, say nothing
    }

    if (!board.moveToStage(jobApplicationId, newStage)) {
        setLastActionText(QStringLiteral(
            "That card wouldn't move. It's still where it was — try dragging it "
            "again, and if it keeps refusing, restarting Job Crush clears it."));
        return;
    }

    if (newStage == PipelineStage::Applied) {
        setLastActionText(QStringLiteral("%1 moved to Applied with today's date. "
                                         "If you sent it on another day, open the card "
                                         "and change it.")
                              .arg(positionTitle));
        return;
    }
    setLastActionText(QStringLiteral("%1 moved to %2.")
                          .arg(positionTitle, displayLabelFor(newStage)));
}

void JobPipelineBoardViewModel::setNotesFor(qint64 jobApplicationId, const QString &notesText)
{
    board.setNotesText(jobApplicationId, notesText);
}

bool JobPipelineBoardViewModel::setAppliedDateFor(qint64 jobApplicationId,
                                                  const QString &typedDateText)
{
    QString positionTitle;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId == jobApplicationId) {
            positionTitle = targetedJob.posting.positionTitle;
            break;
        }
    }

    QString reasonText;

    // An empty box means "there is no applied date". That is the way back
    // for a card dragged to Applied by mistake.
    if (typedDateText.trimmed().isEmpty()) {
        if (!board.setAppliedDate(jobApplicationId, QDate(), reasonText)) {
            setLastActionText(reasonText);
            return false;
        }
        setLastActionText(QStringLiteral("%1 has no applied date now.").arg(positionTitle));
        return true;
    }

    QDate appliedDate;
    if (!TypedDateReader::readTypedDate(typedDateText, QDate::currentDate(), QLocale(),
                                        appliedDate)) {
        setLastActionText(QStringLiteral(
            "Job Crush couldn't read \"%1\" as a date, so the old one stays. "
            "Try 10/8, 8 Oct, yesterday, or 3 days ago.").arg(typedDateText.trimmed()));
        return false;
    }

    if (!board.setAppliedDate(jobApplicationId, appliedDate, reasonText)) {
        setLastActionText(reasonText);
        return false;
    }
    setLastActionText(QStringLiteral("%1: applied on %2.")
                          .arg(positionTitle,
                               TypedDateReader::editableDateTextFor(appliedDate)));
    return true;
}

void JobPipelineBoardViewModel::removeCardFromBoard(qint64 jobApplicationId)
{
    QString positionTitle;
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId == jobApplicationId) {
            positionTitle = targetedJob.posting.positionTitle;
            break;
        }
    }

    // The card comes off. Its documents are kept. See CampaignRemover.
    if (!campaignRemover.removeCampaign(jobApplicationId)) {
        setLastActionText(QStringLiteral("That card wouldn't come off the board. "
                                         "Nothing has changed."));
        return;
    }
    setLastActionText(QStringLiteral(
        "%1 is off the board. The job itself is still on Discoveries if you want it back.")
            .arg(positionTitle));
}

void JobPipelineBoardViewModel::openPostingInBrowser(qint64 jobApplicationId) const
{
    for (const TargetedJob &targetedJob : board.everyTargetedJob()) {
        if (targetedJob.campaign.jobApplicationId != jobApplicationId) {
            continue;
        }
        if (targetedJob.posting.sourceUrl.isEmpty()) {
            return; // a hand-added job with no link has nothing to open
        }
        // Only http and https, for the same reason as in
        // openPostingRouteInBrowser below.
        const QUrl postingUrl(targetedJob.posting.sourceUrl);
        if (!postingUrl.isValid()
                || (postingUrl.scheme() != QStringLiteral("http")
                    && postingUrl.scheme() != QStringLiteral("https"))) {
            qWarning().noquote() << QStringLiteral(
                "JobPipelineBoardViewModel::openPostingInBrowser: refused to open \"%1\" "
                "for job application %2, because it is not a web link")
                    .arg(targetedJob.posting.sourceUrl).arg(jobApplicationId);
            return;
        }
        if (!QDesktopServices::openUrl(postingUrl)) {
            qWarning().noquote() << QStringLiteral(
                "JobPipelineBoardViewModel::openPostingInBrowser: could not open \"%1\" "
                "for job application %2 — the system browser refused it")
                    .arg(targetedJob.posting.sourceUrl).arg(jobApplicationId);
        }
        return;
    }
    qWarning().noquote() << QStringLiteral(
        "JobPipelineBoardViewModel::openPostingInBrowser: job application %1 is not on "
        "the board").arg(jobApplicationId);
}

void JobPipelineBoardViewModel::openPostingRouteInBrowser(const QString &postingUrl) const
{
    const QUrl routeUrl(postingUrl);
    // Only http and https. The link comes from the database, not from the
    // user. A link like file:// or a program's own scheme could make the
    // computer do something other than show a web page.
    if (!routeUrl.isValid()
            || (routeUrl.scheme() != QStringLiteral("http")
                && routeUrl.scheme() != QStringLiteral("https"))) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelineBoardViewModel::openPostingRouteInBrowser: refused to open "
            "\"%1\", because it is not a web link").arg(postingUrl);
        return;
    }
    if (!QDesktopServices::openUrl(routeUrl)) {
        qWarning().noquote() << QStringLiteral(
            "JobPipelineBoardViewModel::openPostingRouteInBrowser: could not open \"%1\" "
            "— the system browser refused it").arg(postingUrl);
    }
}
