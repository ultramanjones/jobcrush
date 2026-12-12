#pragma once

#include <QString>

// Words a job site source gives when reading that site fails. The button
// that reads every site is "Scout now", so the messages name it. The text
// reaches the user as it is, after the site's name and a colon. Every one says
// what to do now. They sit in a header so a test can read them.
namespace JobSiteFailureText {

inline QString refusedRequest(const QString &siteName, int httpStatusCode)
{
    return QStringLiteral("%1 refused the request (HTTP %2). The site may be down. "
                          "Open it in your web browser to check, and press Scout now "
                          "again later.")
        .arg(siteName).arg(httpStatusCode);
}

inline QString couldNotReach(const QString &siteName, const QString &networkErrorText)
{
    return QStringLiteral("couldn't reach %1 — %2. Check your internet connection, "
                          "then press Scout now again.")
        .arg(siteName, networkErrorText);
}

// The caller adds a short diagnostic tail after this.
inline QString answeredWithWebPage(const QString &siteName)
{
    return QStringLiteral("%1 answered with a web page instead of job data. It may "
                          "be down for repair. Press Scout now again later.")
        .arg(siteName);
}

// The caller adds a short diagnostic tail after this.
inline QString sentNoJobs(const QString &siteName)
{
    return QStringLiteral("%1 sent valid data with no jobs in it. Press Scout now "
                          "again later, or look at the other tabs for now.")
        .arg(siteName);
}

} // namespace JobSiteFailureText
