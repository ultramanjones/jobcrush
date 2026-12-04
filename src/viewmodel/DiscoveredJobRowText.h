#pragma once

#include <QString>

#include "../logic/jobscout/AtsBoardIdentity.h"
#include "../logic/jobscout/JobSourceDescriptor.h"
#include "../model/JobPosting.h"

// Words a Discoveries row shows about where a job came from. They are
// header-only so a test can use them without the whole app.

// Returns the name to show for the place a posting came from. That place is
// either a job SITE that Job Crush sweeps, such as Remotive, or an employer's
// job BOARD that it reads, such as Ashby. Sites and boards are listed in two
// different places. This function checks the site list first, then the
// board list. An earlier version checked only the site list. Then "ashby"
// showed on screen in lowercase, because Ashby is a board, not a site.
inline QString sourceDisplayNameFor(const QString &sourceStorageName)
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

    // Neither list knows this name. Show the stored name as it is. A blank
    // space would look like a bug to the user.
    return sourceStorageName;
}

// Who brought the job in. "You" when the user added it. "Job Crush" when a
// sweep found it.
inline QString whoBroughtItInTextFor(const JobPosting &jobPosting)
{
    return ScoutSourceText::displayNameFor(jobPosting.scoutSource);
}

// The board or site the posting was read from, such as "Ashby". Empty when
// Job Crush read the posting from nowhere.
inline QString boardOrSiteTextFor(const JobPosting &jobPosting)
{
    return jobPosting.postingSource.trimmed().isEmpty()
        ? QString()
        : sourceDisplayNameFor(jobPosting.postingSource);
}
