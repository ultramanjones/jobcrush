#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

// UrlCanonicalizer
//
// Turns a job URL into one stable form, so two links to the same job compare
// equal.
//
// The same posting reaches Job Crush by several routes, and each one adds its
// own tracking junk:
//
//   https://boards.greenhouse.io/acme/jobs/4055?gh_src=abc123
//   https://boards.greenhouse.io/acme/jobs/4055/?utm_source=linkedin&utm_medium=email
//   http://www.boards.greenhouse.io/acme/jobs/4055#app
//
// Those are one job. Without this, they are three rows on the board.
//
// What it does: lowercases the host, drops "www.", forces https, removes
// tracking parameters, drops the fragment, and removes a trailing slash. It
// keeps every other query parameter, because some boards put the job id there
// and dropping it would merge different jobs into one.
//
// No state, so it stays header-only.
class UrlCanonicalizer {
public:
    QString canonicalFormOf(const QString &rawUrl) const
    {
        const QString trimmedUrl = rawUrl.trimmed();
        if (trimmedUrl.isEmpty()) {
            return QString();
        }

        QUrl url(trimmedUrl);
        if (!url.isValid() || url.host().isEmpty()) {
            return trimmedUrl;   // not a URL we can take apart; hand it back as-is
        }

        // Every job board serves https. A stored http link would compare
        // unequal to the same job found later over https.
        url.setScheme(QStringLiteral("https"));

        const QString wwwPrefix = QStringLiteral("www.");
        QString host = url.host().toLower();
        if (host.startsWith(wwwPrefix)) {
            host.remove(0, wwwPrefix.size());
        }
        url.setHost(host);

        // The fragment is a scroll position, never part of the job's identity.
        // A user name or password in a link is never part of it either.
        url.setFragment(QString());
        url.setUserInfo(QString());

        // Rebuild the query with the tracking parameters left out. Order and
        // values of the kept ones stay as they were.
        QUrlQuery query(url);
        const QList<QPair<QString, QString>> everyParameter = query.queryItems();
        QUrlQuery keptQuery;
        for (const QPair<QString, QString> &parameter : everyParameter) {
            if (!parameterIsTracking(parameter.first)) {
                keptQuery.addQueryItem(parameter.first, parameter.second);
            }
        }
        url.setQuery(keptQuery);

        // Trailing slashes off, but a path that is only "/" stays.
        QString path = url.path();
        while (path.endsWith(QLatin1Char('/')) && path.length() > 1) {
            path.chop(1);
        }
        url.setPath(path);

        return url.toString();
    }

    // True when two URLs point at the same job. The compare ignores case,
    // so "/Acme/" and "/acme/" count as one. An empty URL matches nothing.
    bool sameJob(const QString &firstUrl, const QString &secondUrl) const
    {
        const QString first = canonicalFormOf(firstUrl);
        const QString second = canonicalFormOf(secondUrl);
        return !first.isEmpty() && first.compare(second, Qt::CaseInsensitive) == 0;
    }

private:
    // Parameters that identify the CLICK, not the job.
    static bool parameterIsTracking(const QString &parameterName)
    {
        const QString name = parameterName.toLower();

        // Anything from a campaign tracker.
        if (name.startsWith(QStringLiteral("utm_"))) {
            return true;
        }

        static const QStringList trackingNames = {
            // ATS referral tags. gh_jid and ashby_jid are NOT here. They
            // are job ids: a company career page can name its Greenhouse or
            // Ashby job with only that tag. Dropping them would make two
            // different jobs look like one.
            QStringLiteral("gh_src"),
            QStringLiteral("lever-source"), QStringLiteral("lever-origin"),
            // aggregator and social referral tags
            QStringLiteral("ref"), QStringLiteral("referrer"), QStringLiteral("refid"),
            QStringLiteral("source"), QStringLiteral("src"), QStringLiteral("origin"),
            QStringLiteral("trk"), QStringLiteral("trackingid"), QStringLiteral("trk_ref"),
            QStringLiteral("li_fat_id"), QStringLiteral("originaljobid"),
            QStringLiteral("recommendedflavor"), QStringLiteral("position"),
            QStringLiteral("pagenum"), QStringLiteral("eboriginal"),
            // email and analytics tags
            QStringLiteral("mc_cid"), QStringLiteral("mc_eid"), QStringLiteral("fbclid"),
            QStringLiteral("gclid"), QStringLiteral("msclkid"), QStringLiteral("igshid"),
        };
        return trackingNames.contains(name);
    }
};
