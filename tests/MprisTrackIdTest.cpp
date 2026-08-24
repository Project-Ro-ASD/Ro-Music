// SPDX-License-Identifier: GPL-3.0-or-later
#include "integrations/MprisService.h"
#include "integrations/MprisTrackId.h"

#include <QDBusObjectPath>
#include <QtTest>

using RoMusic::mprisTrackObjectPath;
using RoMusic::decideMprisRelativeSeek;
using RoMusic::decideMprisSetPosition;
using RoMusic::MprisSeekAction;
using RoMusic::MprisSetPositionEndGuardMs;

class MprisTrackIdTest final : public QObject
{
    Q_OBJECT

private slots:
    void mapsEmptyIdentityToNoTrack();
    void mapsLibraryIdentityToValidStableObjectPath();
    void setPositionIgnoresInvalidRequests();
    void setPositionKeepsTheEndpointInsideThePlayableRange();
    void relativeSeekRequestsNextAtOrBeyondTheEnd();
    void relativeSeekClampsAtTheBeginning();
};

void MprisTrackIdTest::mapsEmptyIdentityToNoTrack()
{
    QCOMPARE(mprisTrackObjectPath({}), QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
}

void MprisTrackIdTest::mapsLibraryIdentityToValidStableObjectPath()
{
    const QString first = mprisTrackObjectPath(QStringLiteral("library:42"));
    const QString repeated = mprisTrackObjectPath(QStringLiteral("library:42"));
    const QString different = mprisTrackObjectPath(QStringLiteral("library:43"));

    QCOMPARE(first, repeated);
    QVERIFY(first != different);
    QVERIFY(first.startsWith(QStringLiteral("/org/roasd/RoMusic/track/t")));
    QCOMPARE(first.size(), QStringLiteral("/org/roasd/RoMusic/track/t").size() + 64);
    QCOMPARE(QDBusObjectPath(first).path(), first);
}

void MprisTrackIdTest::setPositionIgnoresInvalidRequests()
{
    constexpr qint64 DurationMs = 302341;

    QCOMPARE(decideMprisSetPosition(false, DurationMs, 120000000).action,
             MprisSeekAction::Ignore);
    QCOMPARE(decideMprisSetPosition(true, DurationMs, -1).action,
             MprisSeekAction::Ignore);
    QCOMPARE(decideMprisSetPosition(true, DurationMs, 302341001).action,
             MprisSeekAction::Ignore);
}

void MprisTrackIdTest::setPositionKeepsTheEndpointInsideThePlayableRange()
{
    constexpr qint64 DurationMs = 302341;

    const auto middle = decideMprisSetPosition(true, DurationMs, 120000000);
    QCOMPARE(middle.action, MprisSeekAction::Seek);
    QCOMPARE(middle.targetMs, 120000);

    const auto exactEnd = decideMprisSetPosition(true, DurationMs, DurationMs * 1000);
    QCOMPARE(exactEnd.action, MprisSeekAction::Seek);
    QCOMPARE(exactEnd.targetMs, DurationMs - MprisSetPositionEndGuardMs);

    const auto nearEnd = decideMprisSetPosition(true, DurationMs, (DurationMs - 100) * 1000);
    QCOMPARE(nearEnd.action, MprisSeekAction::Seek);
    QCOMPARE(nearEnd.targetMs, DurationMs - MprisSetPositionEndGuardMs);
}

void MprisTrackIdTest::relativeSeekRequestsNextAtOrBeyondTheEnd()
{
    constexpr qint64 DurationMs = 302341;

    QCOMPARE(decideMprisRelativeSeek(300000, DurationMs, 2341000).action,
             MprisSeekAction::Next);
    QCOMPARE(decideMprisRelativeSeek(300000, DurationMs, 5000000).action,
             MprisSeekAction::Next);
}

void MprisTrackIdTest::relativeSeekClampsAtTheBeginning()
{
    constexpr qint64 DurationMs = 302341;

    const auto beforeBeginning = decideMprisRelativeSeek(1000, DurationMs, -2000000);
    QCOMPARE(beforeBeginning.action, MprisSeekAction::Seek);
    QCOMPARE(beforeBeginning.targetMs, 0);

    const auto valid = decideMprisRelativeSeek(1000, DurationMs, 2000000);
    QCOMPARE(valid.action, MprisSeekAction::Seek);
    QCOMPARE(valid.targetMs, 3000);

    QCOMPARE(decideMprisRelativeSeek(1000, DurationMs, 0).action,
             MprisSeekAction::Ignore);
}

QTEST_GUILESS_MAIN(MprisTrackIdTest)

#include "MprisTrackIdTest.moc"
