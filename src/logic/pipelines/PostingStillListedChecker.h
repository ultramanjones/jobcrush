#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include "../jobscout/AtsBoardIdentity.h"
#include "PostingGoneConfirmer.h"

class JobPipelines;
class JobPostingRepository;
struct TargetedJob;

// PostingStillListedChecker
//
// Asks each employer's own board whether the jobs on the user's board are
// still listed.
//
// A job that drops off the employer's board has usually been filled or
// pulled. The user should know that before spending an evening on a cover
// letter. Nothing is deleted: the card is flagged, it says so in plain words,
// and the user decides what to do.
//
// Each job is checked on every board link Job Crush has for it: the job's own
// link first, then any other place it was found. A job is marked gone only
// when every link that could be checked says gone, and each of those answers
// is itself two answers that agree (see PostingGoneConfirmer). If any link
// says the job is still listed, it is still listed.
//
// Only links to one job on Greenhouse, Lever, Ashby, SmartRecruiters, Workday
// or Taleo can be checked. A job with none of these is left alone, and the
// closing sentence counts those jobs by the site their link goes to, so the
// user can see which sites Job Crush cannot read yet.
//
// A job the user marked "still open, I checked" is not checked. The user's
// word wins.
//
// It runs when the user asks, never on its own. Job Crush does not sit in the
// background calling other people's servers.
//
// Cards in Closed are skipped. That search is over.
class PostingStillListedChecker : public QObject {
    Q_OBJECT
public:
    PostingStillListedChecker(JobPipelines &pipelines,
                              JobPostingRepository &postingRepository,
                              QObject *parent = nullptr);

    // Starts a check of every open card. Does nothing if one is running.
    void checkEveryOpenCard();

    bool checkIsRunning() const;

    // What is happening, in real numbers: "Checked 3 of 7 jobs…". After the
    // check, what was found. Empty before the first check.
    QString checkStatusText() const;

    // Empties checkStatusText after the user has read it. The marks on the
    // cards stay. Does nothing while a check is running.
    void clearCheckStatus();

    // True when Job Crush has at least one link for this job that it can
    // check. False when it has none. The card uses this to say so. A card
    // that cannot be checked looks exactly like a card that was checked and
    // found still listed, and the user cannot tell them apart.
    bool canCheckThisJob(const TargetedJob &targetedJob) const;

    // One sentence for the card saying why Job Crush cannot check this job,
    // naming the site its link goes to. Empty when the job can be checked.
    QString whyThisJobCannotBeChecked(const TargetedJob &targetedJob) const;

signals:
    void checkStatusChanged();

private:
    // Every board link for one card that Job Crush can check, the job's own
    // link first. The same job is never listed twice.
    QList<AtsBoardIdentity> checkableLinksFor(const TargetedJob &targetedJob) const;

    // The job's own link, or the first other place it was found when it has
    // no link of its own. Empty when Job Crush has no link for it at all.
    QString firstLinkFor(const TargetedJob &targetedJob) const;

    // The site a link goes to, as its web address names it, for example
    // "usajobs.gov". A leading "www." is left off. Empty when the text is not
    // a web address.
    static QString siteOfLink(const QString &link);

    // One or two sentences about the jobs that could not be checked: how many
    // go to each site Job Crush cannot read, and how many have no link.
    QString uncheckableJobsSentence() const;

    // One link answered for one job.
    void recordLinkAnswer(qint64 jobPostingId, ListingAnswer listingAnswer);

    // Every link for one job has answered. Decides the job's answer and
    // saves it.
    void finishOneJob(qint64 jobPostingId);

    // Builds the closing sentence once every job is done.
    void finishTheCheck();

    // What the links said so far for one job.
    struct JobBeingChecked {
        QString positionTitle;
        bool wasAlreadyGone = false;
        int linksStillToAnswer = 0;
        int linksStillListed = 0;
        int linksGone = 0;
        int linksCouldNotCheck = 0;
    };

    JobPipelines &board;
    JobPostingRepository &jobPostingRepository;
    PostingGoneConfirmer goneConfirmer;

    QHash<qint64, JobBeingChecked> jobsBeingChecked;

    bool checkRunning = false;

    // Jobs sent off to be checked, and jobs whose every link has answered.
    // "Checked 3 of 7" is checksFinished of checksStarted.
    int checksStarted = 0;
    int checksFinished = 0;

    // What the check found, one count per outcome, for the closing sentence.
    int jobsStillListed = 0;
    int jobsNewlyGone = 0;
    int jobsStillGone = 0;
    int jobsThatCouldNotBeChecked = 0;
    int jobsWithNoReadableLink = 0;

    // The jobs that could not be checked, split by why. A job with no link at
    // all is counted in jobsWithNoLinkAtAll. Every other one is counted under
    // the site its link goes to, such as "usajobs.gov".
    int jobsWithNoLinkAtAll = 0;
    QHash<QString, int> uncheckableJobsBySite;
    int jobsTheUserSaidAreOpen = 0;
    QString statusSentence;
};
