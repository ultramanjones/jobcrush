#pragma once

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>

// WorkPlaceReader
//
// Decides whether a place the user named and a job's location are the same
// place. ProspectScorer uses it for the location filter and the location
// points. The answer decides whether a job is hidden, so a few extra jobs
// shown is better than real local jobs hidden.
//
// Each place is read into two parts:
//  - the city words, such as "pittsburgh" or "san francisco", and
//  - the state code, such as "pa", when the text names a state.
//
// How a place is read, step by step:
//  1. Lowercase it and cut it into parts at commas.
//  2. In each part, keep only words of letters and numbers. Drop numbers
//     (zip codes), "us" and "usa", and words of one letter.
//  3. The state is the last part, when there is more than one part and the
//     last part is a state code or a full state name. "Pittsburgh,
//     Pennsylvania" and "Pittsburgh, PA" both give state "pa". A last part
//     such as "pittsburgh pa" that ends in a state code gives that code too.
//  4. A place that is only a state code, such as "PA", is a state with no
//     city.
//  5. A place that is only a full state name, such as "New York", could be
//     the state or the city. It keeps both: city words "new york", and a
//     state that counts only as a guess.
//  6. In the city words, "saint" counts as "st" and "fort" as "ft". Filler
//     words are dropped: greater, area, metro, city, bay, remote. If that
//     would leave no city words, the filler words are kept.
//
// Two places are the same when:
//  - every city word of the user's place is a city word of the job, and
//  - if both name a state for sure, the states are the same.
// When that fails, a user's place that is only a state, or only a full state
// name, still matches a job in that state.
//
// A job's location can list more than one place, such as "Pittsburgh, PA /
// Remote". It is cut at ";", "/", "|", new lines and " or ", and each piece
// is checked on its own.
//
// Suburbs do not match their city. "Cranberry Township, PA" is not
// "Pittsburgh". The Owner will decide that later.
//
// No state, so it stays header-only.
namespace WorkPlaceReader {

// The 50 states and Washington, D.C.: full name to two-letter code.
inline const QHash<QString, QString> &stateCodeByFullName()
{
    static const QHash<QString, QString> codes = {
        { QStringLiteral("alabama"), QStringLiteral("al") },
        { QStringLiteral("alaska"), QStringLiteral("ak") },
        { QStringLiteral("arizona"), QStringLiteral("az") },
        { QStringLiteral("arkansas"), QStringLiteral("ar") },
        { QStringLiteral("california"), QStringLiteral("ca") },
        { QStringLiteral("colorado"), QStringLiteral("co") },
        { QStringLiteral("connecticut"), QStringLiteral("ct") },
        { QStringLiteral("delaware"), QStringLiteral("de") },
        { QStringLiteral("district of columbia"), QStringLiteral("dc") },
        { QStringLiteral("florida"), QStringLiteral("fl") },
        { QStringLiteral("georgia"), QStringLiteral("ga") },
        { QStringLiteral("hawaii"), QStringLiteral("hi") },
        { QStringLiteral("idaho"), QStringLiteral("id") },
        { QStringLiteral("illinois"), QStringLiteral("il") },
        { QStringLiteral("indiana"), QStringLiteral("in") },
        { QStringLiteral("iowa"), QStringLiteral("ia") },
        { QStringLiteral("kansas"), QStringLiteral("ks") },
        { QStringLiteral("kentucky"), QStringLiteral("ky") },
        { QStringLiteral("louisiana"), QStringLiteral("la") },
        { QStringLiteral("maine"), QStringLiteral("me") },
        { QStringLiteral("maryland"), QStringLiteral("md") },
        { QStringLiteral("massachusetts"), QStringLiteral("ma") },
        { QStringLiteral("michigan"), QStringLiteral("mi") },
        { QStringLiteral("minnesota"), QStringLiteral("mn") },
        { QStringLiteral("mississippi"), QStringLiteral("ms") },
        { QStringLiteral("missouri"), QStringLiteral("mo") },
        { QStringLiteral("montana"), QStringLiteral("mt") },
        { QStringLiteral("nebraska"), QStringLiteral("ne") },
        { QStringLiteral("nevada"), QStringLiteral("nv") },
        { QStringLiteral("new hampshire"), QStringLiteral("nh") },
        { QStringLiteral("new jersey"), QStringLiteral("nj") },
        { QStringLiteral("new mexico"), QStringLiteral("nm") },
        { QStringLiteral("new york"), QStringLiteral("ny") },
        { QStringLiteral("north carolina"), QStringLiteral("nc") },
        { QStringLiteral("north dakota"), QStringLiteral("nd") },
        { QStringLiteral("ohio"), QStringLiteral("oh") },
        { QStringLiteral("oklahoma"), QStringLiteral("ok") },
        { QStringLiteral("oregon"), QStringLiteral("or") },
        { QStringLiteral("pennsylvania"), QStringLiteral("pa") },
        { QStringLiteral("rhode island"), QStringLiteral("ri") },
        { QStringLiteral("south carolina"), QStringLiteral("sc") },
        { QStringLiteral("south dakota"), QStringLiteral("sd") },
        { QStringLiteral("tennessee"), QStringLiteral("tn") },
        { QStringLiteral("texas"), QStringLiteral("tx") },
        { QStringLiteral("utah"), QStringLiteral("ut") },
        { QStringLiteral("vermont"), QStringLiteral("vt") },
        { QStringLiteral("virginia"), QStringLiteral("va") },
        { QStringLiteral("washington"), QStringLiteral("wa") },
        { QStringLiteral("west virginia"), QStringLiteral("wv") },
        { QStringLiteral("wisconsin"), QStringLiteral("wi") },
        { QStringLiteral("wyoming"), QStringLiteral("wy") },
    };
    return codes;
}

inline bool isStateCode(const QString &word)
{
    static QSet<QString> codes;
    if (codes.isEmpty()) {
        for (const QString &code : stateCodeByFullName()) {
            codes.insert(code);
        }
    }
    return codes.contains(word);
}

// One place, read into city words and a state code.
struct PlaceReading {
    QStringList cityWords;      // such as { "san", "francisco" }
    QString stateCode;          // such as "ca"; empty when none was named
    bool stateIsAGuess = false; // true when the text was only a state name
};

// Step 2: the useful words of one part. Numbers, "us", "usa" and
// one-letter words are dropped.
inline QStringList usefulWordsOf(const QString &loweredPart)
{
    static const QRegularExpression nonWordPattern(QStringLiteral("[^a-z0-9]+"));
    QStringList usefulWords;
    for (const QString &word : loweredPart.split(nonWordPattern, Qt::SkipEmptyParts)) {
        const bool isNumber = word.at(0).isDigit();
        if (isNumber || word.length() < 2
                || word == QStringLiteral("us") || word == QStringLiteral("usa")) {
            continue;
        }
        usefulWords.append(word);
    }
    return usefulWords;
}

// Step 6: "saint" becomes "st", "fort" becomes "ft", and filler words go.
inline QStringList cityWordsFrom(const QStringList &words)
{
    static const QSet<QString> fillerWords = {
        QStringLiteral("greater"), QStringLiteral("area"), QStringLiteral("metro"),
        QStringLiteral("city"), QStringLiteral("bay"), QStringLiteral("remote"),
    };
    QStringList sameSpellingWords;
    for (const QString &word : words) {
        if (word == QStringLiteral("saint")) {
            sameSpellingWords.append(QStringLiteral("st"));
        } else if (word == QStringLiteral("fort")) {
            sameSpellingWords.append(QStringLiteral("ft"));
        } else {
            sameSpellingWords.append(word);
        }
    }
    QStringList cityWords;
    for (const QString &word : sameSpellingWords) {
        if (!fillerWords.contains(word)) {
            cityWords.append(word);
        }
    }
    return cityWords.isEmpty() ? sameSpellingWords : cityWords;
}

// Steps 1 to 6 for one place.
inline PlaceReading readPlace(const QString &placeText)
{
    PlaceReading reading;

    QList<QStringList> partsWords;
    for (const QString &part : placeText.toLower().split(QLatin1Char(','))) {
        const QStringList words = usefulWordsOf(part);
        if (!words.isEmpty()) {
            partsWords.append(words);
        }
    }
    if (partsWords.isEmpty()) {
        return reading;
    }

    if (partsWords.count() == 1) {
        const QStringList onlyPart = partsWords.first();
        const QString joinedPart = onlyPart.join(QLatin1Char(' '));
        if (onlyPart.count() == 1 && isStateCode(joinedPart)) {
            reading.stateCode = joinedPart;                  // step 4
            return reading;
        }
        if (stateCodeByFullName().contains(joinedPart)) {    // step 5
            reading.stateCode = stateCodeByFullName().value(joinedPart);
            reading.stateIsAGuess = true;
            reading.cityWords = cityWordsFrom(onlyPart);
            return reading;
        }
    }

    // Step 3: is there a state at the end?
    if (partsWords.count() > 1) {
        const QString lastPart = partsWords.last().join(QLatin1Char(' '));
        if (isStateCode(lastPart)) {
            reading.stateCode = lastPart;
            partsWords.removeLast();
        } else if (stateCodeByFullName().contains(lastPart)) {
            reading.stateCode = stateCodeByFullName().value(lastPart);
            partsWords.removeLast();
        }
    }
    if (reading.stateCode.isEmpty() && partsWords.last().count() > 1
            && isStateCode(partsWords.last().last())) {
        reading.stateCode = partsWords.last().last();   // "pittsburgh pa"
        partsWords.last().removeLast();
    }

    QStringList allWords;
    for (const QStringList &words : partsWords) {
        allWords += words;
    }
    reading.cityWords = cityWordsFrom(allWords);
    return reading;
}

// True when the user's place and one place from a job are the same place.
inline bool sameReadPlace(const PlaceReading &userPlace, const PlaceReading &jobPlace)
{
    if (!userPlace.cityWords.isEmpty()) {
        bool everyCityWordFound = true;
        for (const QString &word : userPlace.cityWords) {
            if (!jobPlace.cityWords.contains(word)) {
                everyCityWordFound = false;
                break;
            }
        }
        const bool bothNameAState = !userPlace.stateCode.isEmpty()
            && !userPlace.stateIsAGuess && !jobPlace.stateCode.isEmpty()
            && !jobPlace.stateIsAGuess;
        const bool statesDiffer = bothNameAState && userPlace.stateCode != jobPlace.stateCode;
        if (everyCityWordFound && !statesDiffer) {
            return true;
        }
    }

    // A place that is only a state, or only a state's full name, matches any
    // job in that state.
    const bool userPlaceCanBeAState = userPlace.cityWords.isEmpty() || userPlace.stateIsAGuess;
    return userPlaceCanBeAState && !userPlace.stateCode.isEmpty()
        && userPlace.stateCode == jobPlace.stateCode;
}

// True when the user's place matches any of the places in the job's
// location text.
inline bool jobIsInPlace(const QString &userPlaceText, const QString &jobLocationText)
{
    const PlaceReading userPlace = readPlace(userPlaceText);
    if (userPlace.cityWords.isEmpty() && userPlace.stateCode.isEmpty()) {
        return false;
    }
    static const QRegularExpression placeSeparatorPattern(
        QStringLiteral("[;/|\\n]|\\sor\\s"), QRegularExpression::CaseInsensitiveOption);
    for (const QString &jobPlaceText : jobLocationText.split(placeSeparatorPattern,
                                                             Qt::SkipEmptyParts)) {
        if (sameReadPlace(userPlace, readPlace(jobPlaceText))) {
            return true;
        }
    }
    return false;
}

} // namespace WorkPlaceReader
