#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class ActiveJobsFolder;

// ActiveJobsFolderViewModel
//
// Serves the Active Jobs folder and AI Buddy Mode to the Settings page: where
// the folder is, what the last look found, which job folders need a fix, and
// the instructions to copy into an outside AI.
class ActiveJobsFolderViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString folderPath READ folderPath NOTIFY folderPathChanged)
    Q_PROPERTY(int jobFolderCount READ jobFolderCount NOTIFY folderStatusChanged)
    Q_PROPERTY(QString lastLookText READ lastLookText NOTIFY folderStatusChanged)
    Q_PROPERTY(QStringList folderProblemSentences READ folderProblemSentences
                   NOTIFY folderStatusChanged)

    // What the last button press did, in one or two sentences. Empty until
    // something is pressed.
    Q_PROPERTY(QString lastActionText READ lastActionText NOTIFY lastActionChanged)

    // The text the user pastes into an outside AI.
    Q_PROPERTY(QString aiBuddyInstructions READ aiBuddyInstructions NOTIFY folderPathChanged)

    // True while Job Crush is copying, reading or writing job folders. The
    // buttons that start more folder work are off while this is true.
    Q_PROPERTY(bool isWorkingOnFolders READ isWorkingOnFolders NOTIFY folderWorkChanged)

    // What the folder work is doing, for example
    // "Reading job folders: 120 of 270." Empty when it is not working.
    Q_PROPERTY(QString folderWorkText READ folderWorkText NOTIFY folderWorkChanged)

    // How far along the folder work is, from 0 to 1. -1 when the step does
    // not know its count yet, so the bar shows that it is busy without a
    // number.
    Q_PROPERTY(double folderWorkFraction READ folderWorkFraction NOTIFY folderWorkChanged)

public:
    explicit ActiveJobsFolderViewModel(ActiveJobsFolder &activeJobsFolder,
                                       QObject *parent = nullptr);

    QString folderPath() const;
    int jobFolderCount() const;
    QString lastLookText() const;
    QStringList folderProblemSentences() const;
    QString lastActionText() const;
    QString aiBuddyInstructions() const;
    bool isWorkingOnFolders() const;
    QString folderWorkText() const;
    double folderWorkFraction() const;

    // Opens the Active Jobs folder in the file manager.
    Q_INVOKABLE void openFolder() const;

    // The folder dialog hands back a file:// address. These take it as text.
    Q_INVOKABLE void useFolder(const QString &chosenFolderUrl);
    Q_INVOKABLE void importJobFoldersFrom(const QString &chosenFolderUrl);

    // Puts the AI Buddy Mode instructions on the clipboard.
    Q_INVOKABLE void copyAiBuddyInstructions();

signals:
    void folderPathChanged();
    void folderStatusChanged();
    void lastActionChanged();
    void folderWorkChanged();

private:
    void setLastActionText(const QString &text);

    ActiveJobsFolder &activeJobs;
    QString lastActionSentence;
};
