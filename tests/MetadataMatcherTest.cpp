// SPDX-License-Identifier: GPL-3.0-or-later
#include "metadata/MetadataMatcher.h"

#include <QtTest>

using RoMusic::MetadataCandidate;
using RoMusic::MetadataMatcher;

class MetadataMatcherTest final : public QObject
{
    Q_OBJECT

private slots:
    void buildsGeneralQueryPlan_data();
    void buildsGeneralQueryPlan();
    void ranksTitleArtistDurationAndVersion();
    void foldsDiacriticsForLocalScoring();
};

void MetadataMatcherTest::buildsGeneralQueryPlan_data()
{
    QTest::addColumn<QString>("inputTitle");
    QTest::addColumn<QString>("inputArtist");
    QTest::addColumn<QString>("expectedTitle");
    QTest::addColumn<QString>("expectedArtist");
    QTest::addColumn<QString>("expectedHint");

    QTest::newRow("simple")
        << "Song" << "Artist" << "Song" << "Artist" << "";
    QTest::newRow("dua-lipa-video")
        << "Dua Lipa - Training Season (Live from the Royal Albert Hall) [Official Performance Video]"
        << "Dua Lipa" << "Training Season" << "Dua Lipa" << "live";
    QTest::newRow("wrong-channel-artist")
        << "Oğuzhan Koç - Yüzük (Official Music Video)" << "Esen Music"
        << "Yüzük" << "Oğuzhan Koç" << "";
    QTest::newRow("placeholder-artist")
        << "manifest - Intro & Daha İyi (Live Performance) Ülker Arena"
        << "Bilinmeyen sanatçı" << "Intro & Daha İyi" << "manifest" << "live";
    QTest::newRow("version-before-artist")
        << "Zamansızdık - (Akustik) Zeynep Bastık, @m6nifestgirls"
        << "Zeynep Bastık" << "Zamansızdık" << "Zeynep Bastık" << "acoustic";
    QTest::newRow("slash-artist")
        << "AC/DC - Thunderstruck" << "AC/DC" << "Thunderstruck" << "AC/DC" << "";
    QTest::newRow("en-dash-live")
        << "Metallica – Harvester of Sorrow (Live Copenhagen)" << "Metallica"
        << "Harvester of Sorrow" << "Metallica" << "live";
    QTest::newRow("em-dash-audio")
        << "Artist — Song [Official Audio]" << "Artist" << "Song" << "Artist" << "";
    QTest::newRow("pipe-lyric")
        << "Band | Track (Lyric Video)" << "Band" << "Track" << "Band" << "";
    QTest::newRow("remaster")
        << "Song Title (Remastered 2020)" << "Artist" << "Song Title" << "Artist" << "remaster";
    QTest::newRow("square-noise")
        << "Song Title [HD 1080p]" << "Artist" << "Song Title" << "Artist" << "";
    QTest::newRow("acoustic")
        << "Song Title (Akustik)" << "Artist" << "Song Title" << "Artist" << "acoustic";
    QTest::newRow("turkish-live")
        << "Song Title (Canlı)" << "Artist" << "Song Title" << "Artist" << "live";
    QTest::newRow("remix")
        << "Song Title (Club Remix)" << "Artist" << "Song Title" << "Artist" << "remix";
    QTest::newRow("unknown-english")
        << "Plain Song" << "Unknown Artist" << "Plain Song" << "" << "";
    QTest::newRow("unknown-turkish-ascii")
        << "Plain Song" << "Bilinmeyen sanatci" << "Plain Song" << "" << "";
    QTest::newRow("the-weeknd")
        << "The Weeknd - Blinding Lights (Official Video)" << "The Weeknd"
        << "Blinding Lights" << "The Weeknd" << "";
    QTest::newRow("maneskin")
        << "Måneskin - ZITTI E BUONI" << "Måneskin"
        << "ZITTI E BUONI" << "Måneskin" << "";
    QTest::newRow("beyonce")
        << "Beyoncé - Halo" << "Beyoncé" << "Halo" << "Beyoncé" << "";
    QTest::newRow("sezen")
        << "Sezen Aksu - Gülümse" << "Sezen Aksu" << "Gülümse" << "Sezen Aksu" << "";
    QTest::newRow("legitimate-dash-title")
        << "Love - Hate" << "The Band" << "Love - Hate" << "The Band" << "";
    QTest::newRow("right-side-parenthesis")
        << "Title - (Acoustic) Guest Artist" << "Main Artist"
        << "Title" << "Main Artist" << "acoustic";
    QTest::newRow("multi-artist-upload")
        << "manifest & Motive & Pango – pVg (Manifest Live Remix) | Official Music Video"
        << "manifest, Motive" << "pVg" << "manifest & Motive & Pango" << "live";
    QTest::newRow("complex-credit")
        << "Katioucha" << "Les Chœurs de l'Armée Rouge, Boris Alexandrov"
        << "Katioucha" << "Les Chœurs de l'Armée Rouge, Boris Alexandrov" << "";
    QTest::newRow("instrumental")
        << "Theme (Instrumental)" << "Composer" << "Theme" << "Composer" << "instrumental";
}

void MetadataMatcherTest::buildsGeneralQueryPlan()
{
    QFETCH(QString, inputTitle);
    QFETCH(QString, inputArtist);
    QFETCH(QString, expectedTitle);
    QFETCH(QString, expectedArtist);
    QFETCH(QString, expectedHint);

    const auto plan = MetadataMatcher::queryPlan(inputTitle, inputArtist);
    QVERIFY(!plan.isEmpty());
    QVERIFY(plan.size() <= 3);
    QCOMPARE(plan.constFirst().title, expectedTitle);
    QCOMPARE(plan.constFirst().artist, expectedArtist);
    if(!expectedHint.isEmpty()) {
        QVERIFY(plan.constFirst().versionHints.contains(expectedHint));
    }
    for(qsizetype index = 0; index < plan.size(); ++index) {
        for(qsizetype other = index + 1; other < plan.size(); ++other) {
            QVERIFY(!(plan.at(index).title.compare(plan.at(other).title, Qt::CaseInsensitive) == 0
                      && plan.at(index).artist.compare(plan.at(other).artist,
                                                      Qt::CaseInsensitive) == 0));
        }
    }
}

void MetadataMatcherTest::ranksTitleArtistDurationAndVersion()
{
    MetadataCandidate studio;
    studio.title = QStringLiteral("Training Season");
    studio.artist = QStringLiteral("Dua Lipa");
    studio.album = QStringLiteral("Training Season");
    studio.durationUs = 210'000'000;

    MetadataCandidate live = studio;
    live.durationUs = 219'000'000;
    live.versionInfo = QStringLiteral("live, 2024, London");

    const auto studioAssessment = MetadataMatcher::assess(
        QStringLiteral("Dua Lipa - Training Season (Live Performance)"),
        QStringLiteral("Dua Lipa"), 213'000'000, studio);
    const auto liveAssessment = MetadataMatcher::assess(
        QStringLiteral("Dua Lipa - Training Season (Live Performance)"),
        QStringLiteral("Dua Lipa"), 213'000'000, live);
    QVERIFY(liveAssessment.totalScore > studioAssessment.totalScore);
    QCOMPARE(liveAssessment.confidenceLabel, QStringLiteral("Yüksek"));

    MetadataCandidate wrong = studio;
    wrong.title = QStringLiteral("New Rules");
    wrong.artist = QStringLiteral("Other Artist");
    wrong.durationUs = 350'000'000;
    const auto wrongAssessment = MetadataMatcher::assess(
        QStringLiteral("Training Season"), QStringLiteral("Dua Lipa"),
        210'000'000, wrong);
    QVERIFY(studioAssessment.totalScore > wrongAssessment.totalScore);
    QCOMPARE(wrongAssessment.confidenceLabel, QStringLiteral("Düşük"));
}

void MetadataMatcherTest::foldsDiacriticsForLocalScoring()
{
    MetadataCandidate candidate;
    candidate.title = QStringLiteral("Yuzuk");
    candidate.artist = QStringLiteral("Oguzhan Koc");
    candidate.durationUs = 258'000'000;
    const auto assessment = MetadataMatcher::assess(
        QStringLiteral("Yüzük"), QStringLiteral("Oğuzhan Koç"),
        258'000'000, candidate);
    QCOMPARE(assessment.titleScore, 100);
    QCOMPARE(assessment.artistScore, 100);
    QCOMPARE(assessment.confidenceLabel, QStringLiteral("Yüksek"));
}

QTEST_GUILESS_MAIN(MetadataMatcherTest)

#include "MetadataMatcherTest.moc"
