#include "WorkExperienceListViewModel.h"

#include <QDebug>

#include "../model/CareerHistoryRepository.h"
#include "../logic/prodocs/ProDocsIntake.h"

WorkExperienceListViewModel::WorkExperienceListViewModel(
    CareerHistoryRepository &careerRepository, ProDocsIntake &intake, QObject *parent)
    : QAbstractListModel(parent)
    , repository(careerRepository)
{
    connect(&intake, &ProDocsIntake::careerHistoryChanged, this, [this]() { reload(); });
    reload();
}

void WorkExperienceListViewModel::reload()
{
    beginResetModel();
    loadedWorkExperiences = repository.loadAllWorkExperiences();
    endResetModel();
    emit workExperiencesChanged();
}

int WorkExperienceListViewModel::rowCount(const QModelIndex &parentIndex) const
{
    if (parentIndex.isValid()) {
        return 0;
    }
    return loadedWorkExperiences.count();
}

QVariant WorkExperienceListViewModel::data(const QModelIndex &modelIndex, int role) const
{
    if (!modelIndex.isValid() || modelIndex.row() >= loadedWorkExperiences.count()) {
        return QVariant();
    }
    const WorkExperience &workExperience = loadedWorkExperiences.at(modelIndex.row());
    switch (role) {
    case EmployerNameRole:      return workExperience.employerName;
    case RoleTitleRole:         return workExperience.roleTitle;
    case StartDateTextRole:     return workExperience.startDateText;
    case EndDateTextRole:       return workExperience.endDateText;
    case SummaryTextRole:       return workExperience.summaryText;
    case SourceLineTextRole:    return workExperience.sourceLineText;
    case IsConfirmedByUserRole: return workExperience.isConfirmedByUser;
    }
    return QVariant();
}

QHash<int, QByteArray> WorkExperienceListViewModel::roleNames() const
{
    return {
        { EmployerNameRole,      QByteArrayLiteral("employerName") },
        { RoleTitleRole,         QByteArrayLiteral("roleTitle") },
        { StartDateTextRole,     QByteArrayLiteral("startDateText") },
        { EndDateTextRole,       QByteArrayLiteral("endDateText") },
        { SummaryTextRole,       QByteArrayLiteral("summaryText") },
        { SourceLineTextRole,    QByteArrayLiteral("sourceLineText") },
        { IsConfirmedByUserRole, QByteArrayLiteral("isConfirmedByUser") },
    };
}

int WorkExperienceListViewModel::rowCountForProperty() const
{
    return loadedWorkExperiences.count();
}

int WorkExperienceListViewModel::unconfirmedCount() const
{
    int unconfirmedRowCount = 0;
    for (const WorkExperience &workExperience : loadedWorkExperiences) {
        if (!workExperience.isConfirmedByUser) {
            ++unconfirmedRowCount;
        }
    }
    return unconfirmedRowCount;
}

bool WorkExperienceListViewModel::saveRow(int rowIndex, const WorkExperience &editedRow)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()) {
        return false;
    }
    const QModelIndex changedIndex = index(rowIndex, 0);

    // The list on screen changes only after the save works. If the save
    // fails, the row keeps the values that are really saved, and the screen
    // is told to show them again. Otherwise a failed edit stays on screen and
    // looks saved when it is not.
    if (!repository.updateWorkExperience(editedRow)) {
        qWarning().noquote() << QStringLiteral(
            "WorkExperienceListViewModel::saveRow: could not save work experience %1 — %2")
                .arg(editedRow.workExperienceId)
                .arg(repository.lastErrorText());
        emit dataChanged(changedIndex, changedIndex);
        return false;
    }
    loadedWorkExperiences[rowIndex] = editedRow;
    emit dataChanged(changedIndex, changedIndex);
    emit workExperiencesChanged();
    return true;
}

// Saving a value the USER typed, as opposed to one Job Crush read.
//
// The difference is not cosmetic. When the reader improves and re-reads every
// document, it is allowed to throw away and redo its own output — and it must
// not touch a word somebody wrote. This is where a row stops being a reading
// and becomes the user's.
bool WorkExperienceListViewModel::saveRowTheUserTypedInto(int rowIndex, WorkExperience editedRow)
{
    editedRow.wasEditedByUser = true;
    return saveRow(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setEmployerNameAt(int rowIndex, const QString &employerName)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()
            || loadedWorkExperiences.at(rowIndex).employerName == employerName) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.employerName = employerName;
    saveRowTheUserTypedInto(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setRoleTitleAt(int rowIndex, const QString &roleTitle)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()
            || loadedWorkExperiences.at(rowIndex).roleTitle == roleTitle) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.roleTitle = roleTitle;
    saveRowTheUserTypedInto(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setStartDateTextAt(int rowIndex, const QString &startDateText)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()
            || loadedWorkExperiences.at(rowIndex).startDateText == startDateText) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.startDateText = startDateText;
    saveRowTheUserTypedInto(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setEndDateTextAt(int rowIndex, const QString &endDateText)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()
            || loadedWorkExperiences.at(rowIndex).endDateText == endDateText) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.endDateText = endDateText;
    saveRowTheUserTypedInto(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setSummaryTextAt(int rowIndex, const QString &summaryText)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()
            || loadedWorkExperiences.at(rowIndex).summaryText == summaryText) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.summaryText = summaryText;
    saveRowTheUserTypedInto(rowIndex, editedRow);
}

void WorkExperienceListViewModel::setConfirmedAt(int rowIndex, bool isConfirmed)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()) {
        return;
    }
    WorkExperience editedRow = loadedWorkExperiences.at(rowIndex);
    editedRow.isConfirmedByUser = isConfirmed;
    saveRow(rowIndex, editedRow);
}

void WorkExperienceListViewModel::addEmptyWorkExperience()
{
    WorkExperience workExperience;
    // Typed by hand, so it is the user's own from the first keystroke and
    // survives every re-read of their documents.
    workExperience.isConfirmedByUser = true;
    workExperience.wasEditedByUser = true;
    if (!repository.insertWorkExperience(workExperience)) {
        qWarning().noquote() << QStringLiteral(
            "WorkExperienceListViewModel::addEmptyWorkExperience: could not add an empty "
            "work experience — %1")
                .arg(repository.lastErrorText());
        return;
    }
    reload();
}

void WorkExperienceListViewModel::removeWorkExperienceAt(int rowIndex)
{
    if (rowIndex < 0 || rowIndex >= loadedWorkExperiences.count()) {
        return;
    }
    const qint64 workExperienceIdToRemove = loadedWorkExperiences.at(rowIndex).workExperienceId;
    if (!repository.removeWorkExperience(workExperienceIdToRemove)) {
        qWarning().noquote() << QStringLiteral(
            "WorkExperienceListViewModel::removeWorkExperienceAt: could not remove work "
            "experience %1 — %2")
                .arg(workExperienceIdToRemove).arg(repository.lastErrorText());
        return;
    }
    reload();
}
