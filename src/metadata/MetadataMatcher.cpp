// SPDX-License-Identifier: GPL-3.0-or-later
#include "MetadataMatcher.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace RoMusic {
namespace {

bool isPlaceholderArtist(const QString &artist)
{
    const QString normalized = artist.simplified().toCaseFolded();
    return normalized.isEmpty()
        || normalized == QStringLiteral("bilinmeyen sanatçı")
        || normalized == QStringLiteral("bilinmeyen sanatci")
        || normalized == QStringLiteral("unknown artist")
        || normalized == QStringLiteral("unknown");
}

QString trimmedSeparators(QString value)
{
    static const QRegularExpression leading(QStringLiteral(R"(^[\s\-–—|,:;]+)"));
    static const QRegularExpression trailing(QStringLiteral(R"([\s\-–—|,:;]+$)"));
    value.remove(leading);
    value.remove(trailing);
    return value.simplified();
}

QStringList versionHints(const QString &value)
{
    const QString folded = value.toCaseFolded();
    QStringList result;
    const auto appendIfFound = [&folded, &result](const QString &canonical,
                                                   const QStringList &aliases) {
        for(const QString &alias : aliases) {
            if(folded.contains(alias)) {
                result.append(canonical);
                return;
            }
        }
    };
    appendIfFound(QStringLiteral("live"),
                  {QStringLiteral("live"), QStringLiteral("canlı"),
                   QStringLiteral("concert"), QStringLiteral("performance")});
    appendIfFound(QStringLiteral("acoustic"),
                  {QStringLiteral("acoustic"), QStringLiteral("akustik")});
    appendIfFound(QStringLiteral("remix"), {QStringLiteral("remix")});
    appendIfFound(QStringLiteral("remaster"), {QStringLiteral("remaster")});
    appendIfFound(QStringLiteral("instrumental"),
                  {QStringLiteral("instrumental"), QStringLiteral("karaoke")});
    return result;
}

QString withoutMediaNoise(QString value)
{
    static const QRegularExpression squareBrackets(QStringLiteral(R"(\s*\[[^\]]*\])"));
    static const QRegularExpression parentheticalSuffix(QStringLiteral(R"(\s*[({].*$)"));
    static const QRegularExpression mediaSuffix(
        QStringLiteral(R"(\s+(?:official|lyrics?|video|audio|performance)\b.*$)"),
        QRegularExpression::CaseInsensitiveOption);
    value.remove(squareBrackets);
    value.remove(parentheticalSuffix);
    value.remove(mediaSuffix);
    return trimmedSeparators(value);
}

void appendUnique(QList<MetadataSearchTerms> &plan, MetadataSearchTerms terms)
{
    terms.title = trimmedSeparators(terms.title);
    terms.artist = isPlaceholderArtist(terms.artist)
        ? QString{} : trimmedSeparators(terms.artist);
    if(terms.title.isEmpty()) {
        return;
    }
    const bool duplicate = std::any_of(plan.cbegin(), plan.cend(), [&terms](const auto &existing) {
        return existing.title.compare(terms.title, Qt::CaseInsensitive) == 0
            && existing.artist.compare(terms.artist, Qt::CaseInsensitive) == 0;
    });
    if(!duplicate && plan.size() < 3) {
        plan.append(std::move(terms));
    }
}

QString foldedText(const QString &value)
{
    const QString decomposed = value.normalized(QString::NormalizationForm_D).toCaseFolded();
    QString result;
    result.reserve(decomposed.size());
    bool previousSpace = true;
    for(const QChar character : decomposed) {
        const auto category = character.category();
        if(category == QChar::Mark_NonSpacing
           || category == QChar::Mark_SpacingCombining
           || category == QChar::Mark_Enclosing) {
            continue;
        }
        if(character.isLetterOrNumber()) {
            result.append(character);
            previousSpace = false;
        } else if(!previousSpace) {
            result.append(QLatin1Char(' '));
            previousSpace = true;
        }
    }
    return result.trimmed();
}

int tokenSimilarity(const QString &left, const QString &right)
{
    const QString foldedLeft = foldedText(left);
    const QString foldedRight = foldedText(right);
    if(foldedLeft.isEmpty() || foldedRight.isEmpty()) {
        return 0;
    }
    if(foldedLeft == foldedRight) {
        return 100;
    }
    const QStringList leftParts = foldedLeft.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QStringList rightParts = foldedRight.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const QSet<QString> leftTokens(leftParts.cbegin(), leftParts.cend());
    const QSet<QString> rightTokens(rightParts.cbegin(), rightParts.cend());
    if(leftTokens.isEmpty() || rightTokens.isEmpty()) {
        return 0;
    }
    int intersection = 0;
    for(const QString &token : leftTokens) {
        intersection += rightTokens.contains(token) ? 1 : 0;
    }
    return std::clamp(qRound(200.0 * intersection
                             / static_cast<double>(leftTokens.size() + rightTokens.size())),
                      0, 100);
}

int durationSimilarity(qint64 localDurationUs, qint64 remoteDurationUs)
{
    if(localDurationUs <= 0 || remoteDurationUs <= 0) {
        return 50;
    }
    const qint64 differenceSeconds = qAbs(localDurationUs - remoteDurationUs) / 1'000'000;
    if(differenceSeconds <= 2) return 100;
    if(differenceSeconds <= 5) return 90;
    if(differenceSeconds <= 10) return 75;
    if(differenceSeconds <= 20) return 50;
    if(differenceSeconds <= 45) return 25;
    return 0;
}

int versionSimilarity(const QStringList &localHints, const MetadataCandidate &candidate)
{
    const QString remoteText = QStringList{candidate.title, candidate.album,
                                           candidate.versionInfo}.join(QLatin1Char(' '));
    const QStringList remoteHints = versionHints(remoteText);
    if(localHints.isEmpty()) {
        return remoteHints.contains(QStringLiteral("live")) ? 40 : 100;
    }
    int matches = 0;
    for(const QString &hint : localHints) {
        matches += remoteHints.contains(hint) ? 1 : 0;
    }
    return matches == localHints.size() ? 100 : (matches > 0 ? 60 : 20);
}

} // namespace

QList<MetadataSearchTerms> MetadataMatcher::queryPlan(const QString &title,
                                                      const QString &artist)
{
    const QString rawTitle = title.simplified();
    const QString rawArtist = artist.simplified();
    const QStringList hints = versionHints(rawTitle);
    QList<MetadataSearchTerms> plan;

    static const QRegularExpression embeddedArtist(
        QStringLiteral(R"(^\s*([^\-–—|]{2,48})\s*[-–—|]\s*(.+)$)"));
    const QRegularExpressionMatch match = embeddedArtist.match(rawTitle);
    const QString embeddedSuffix = match.captured(2).trimmed();
    const bool usableEmbedded = match.hasMatch()
        && !embeddedSuffix.startsWith(QLatin1Char('('))
        && !embeddedSuffix.startsWith(QLatin1Char('['))
        && !embeddedSuffix.startsWith(QLatin1Char('{'));
    const bool mediaUploadTitle = rawTitle.contains(QStringLiteral("official"), Qt::CaseInsensitive)
        || rawTitle.contains(QStringLiteral("music video"), Qt::CaseInsensitive)
        || rawTitle.contains(QStringLiteral("lyric"), Qt::CaseInsensitive);
    const bool embeddedIsPrimary = usableEmbedded
        && (isPlaceholderArtist(rawArtist)
            || match.captured(1).trimmed().compare(rawArtist, Qt::CaseInsensitive) == 0
            || mediaUploadTitle);
    if(embeddedIsPrimary) {
        appendUnique(plan, {withoutMediaNoise(embeddedSuffix),
                            match.captured(1).trimmed(), hints});
    }

    QString metadataTitle = withoutMediaNoise(rawTitle);
    if(!isPlaceholderArtist(rawArtist)) {
        const QString escapedArtist = QRegularExpression::escape(rawArtist);
        metadataTitle.remove(QRegularExpression(
            QStringLiteral(R"(^\s*%1\s*[-–—|:]\s*)").arg(escapedArtist),
            QRegularExpression::CaseInsensitiveOption));
        const qsizetype laterArtist = metadataTitle.indexOf(rawArtist, 1, Qt::CaseInsensitive);
        if(laterArtist > 0) {
            metadataTitle.truncate(laterArtist);
            metadataTitle = withoutMediaNoise(metadataTitle);
        }
    }
    appendUnique(plan, {metadataTitle, rawArtist, hints});

    if(usableEmbedded && !embeddedIsPrimary) {
        appendUnique(plan, {withoutMediaNoise(embeddedSuffix),
                            match.captured(1).trimmed(), hints});
    }
    const QString fallbackTitle = embeddedIsPrimary
        ? withoutMediaNoise(embeddedSuffix) : metadataTitle;
    appendUnique(plan, {fallbackTitle, {}, hints});
    return plan;
}

MetadataMatchAssessment MetadataMatcher::assess(const QString &localTitle,
                                                const QString &localArtist,
                                                qint64 localDurationUs,
                                                const MetadataCandidate &candidate)
{
    MetadataMatchAssessment best;
    for(const MetadataSearchTerms &terms : queryPlan(localTitle, localArtist)) {
        MetadataMatchAssessment assessment;
        assessment.titleScore = tokenSimilarity(terms.title, candidate.title);
        assessment.artistScore = terms.artist.isEmpty()
            ? 50 : tokenSimilarity(terms.artist, candidate.artist);
        assessment.durationScore = durationSimilarity(localDurationUs, candidate.durationUs);
        assessment.versionScore = versionSimilarity(terms.versionHints, candidate);
        assessment.totalScore = qRound(assessment.titleScore * 0.40
                                       + assessment.artistScore * 0.25
                                       + assessment.durationScore * 0.25
                                       + assessment.versionScore * 0.10);
        if(assessment.totalScore > best.totalScore) {
            best = assessment;
        }
    }
    best.confidenceLabel = best.totalScore >= 80
        ? QStringLiteral("Yüksek")
        : (best.totalScore >= 60 ? QStringLiteral("Orta") : QStringLiteral("Düşük"));
    return best;
}

} // namespace RoMusic
