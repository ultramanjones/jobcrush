#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

struct CareerPreset;

// ScoringProfile
//
// A copy of the parts of the search profile that scoring uses, as plain
// values. JobSearchProfile is a QObject that lives on the screen's thread.
// Scoring runs on a background thread, so it works from this copy instead
// of reaching into the profile while the user may be editing it.
struct ScoringProfile {
    QStringList targetJobTitles;
    QStringList skillKeywords;
    QStringList preferredWorkLocations;
    bool remoteRolesOnly = false;
    int minimumAcceptableSalary = 0;
};

// JobSearchProfile
//
// What the user is actually looking for: the target titles, the skills they
// bring, where they will work, and the floor they will accept. A Logic layer
// class, persisted in QSettings alongside the rest of the app's
// preferences — app-wide, no accounts, set it and forget it.
//
// This is the input to TWO things: what JobScout asks each site for, and what
// ProspectScorer ranks the results against.
//
// FUTURE (ProDocs, Phase 5): the skill list is where resumes will plug in.
// Once professional documents are loaded, the words pulled out of a resume
// join this list automatically, so the scorer gets more to match on without
// a line of scoring code changing. Typing skills here stays supported — some
// people know exactly what they want to be found for.
class JobSearchProfile : public QObject {
    Q_OBJECT
public:
    explicit JobSearchProfile(QObject *parent = nullptr);

    // Loads persisted values. Called once from the composition root.
    void loadFromSettings();

    // The roles being hunted, most wanted first: "Qt Developer",
    // "C++ Engineer". Drives both the search query and the biggest slice of
    // the prospect score.
    QStringList targetJobTitles() const;
    void setTargetJobTitles(const QStringList &jobTitles);

    // What the user brings: "Qt", "QML", "C++", "MVVM". Today typed by hand;
    // tomorrow topped up from ProDocs.
    QStringList skillKeywords() const;
    void setSkillKeywords(const QStringList &keywords);

    // The places the user would work, held as a LIST rather than one line of
    // text. That is not a detail: "Pittsburgh, PA" contains a comma, so a
    // comma-separated box could never hold it without mangling it. Each entry
    // is its own thing, matched loosely against a posting's location.
    QStringList preferredWorkLocations() const;
    void setPreferredWorkLocations(const QStringList &workLocations);
    void addPreferredWorkLocation(const QString &workLocation);
    void removePreferredWorkLocationAt(int locationIndex);

    // When true, a job not listed as remote has its score cut down by
    // ProspectScorer, so it drops far down the list. It is still shown,
    // because boards often label remote jobs wrong.
    bool remoteRolesOnly() const;
    void setRemoteRolesOnly(bool remoteOnly);

    // Yearly figure. Zero means "not a factor" — Job Crush never invents a
    // number the user did not give it.
    int minimumAcceptableSalary() const;
    void setMinimumAcceptableSalary(int yearlySalary);

    // Reads the yearly salary the user typed in the box, such as "$120,000"
    // or "120000.50". It keeps the dollars and drops the cents. A number too
    // big to store becomes the biggest number that can be stored. Text with
    // no number gives 0, which means "not a factor".
    static int yearlySalaryFromTypedText(const QString &typedSalaryText);

    // Adds the preset's job titles, and its strong and good skills, to the
    // profile. Only terms the profile does not already have are added,
    // compared without case. The user's own entries stay first and in their
    // order. Nothing is removed. titlesAdded and skillsAdded say how many
    // were added.
    void addMissingTermsFrom(const CareerPreset &preset, int &titlesAdded, int &skillsAdded);

    // True once there is enough here to rank anything at all. The Top
    // Prospects tab says so plainly rather than showing a meaningless order.
    bool hasEnoughToRankBy() const;

    // A copy of what scoring needs, safe to hand to another thread.
    ScoringProfile scoringProfile() const;

    // Everything the profile knows about what the user brings, lowercased and
    // deduplicated — titles and skills together. One place builds this so the
    // scorer and any future contributor (ProDocs) agree on the shape.
    QStringList matchableTermsLowercased() const;

signals:
    void searchProfileChanged();

private:
    void persistToSettings() const;

    QStringList storedTargetJobTitles;
    QStringList storedSkillKeywords;
    QStringList storedPreferredWorkLocations;
    bool storedRemoteRolesOnly = false;
    int storedMinimumAcceptableSalary = 0;
};
