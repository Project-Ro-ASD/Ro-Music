// SPDX-License-Identifier: GPL-3.0-or-later
#include "library/QueueModel.h"

#include <QSignalSpy>
#include <QtTest>

using RoMusic::QueueModel;
using RoMusic::Track;

class QueueModelTest final : public QObject
{
    Q_OBJECT

private slots:
    void appendsAndExposesTracks();
    void movesCurrentMarker();
    void clearsQueue();
    void clearsOnlyUpcomingTracks();
    void removesAndReordersTracks();
    void shufflesOnlyUpcomingTracks();
};

static QVector<Track> sampleTracks()
{
    Track one;
    one.id = QStringLiteral("one");
    one.url = QUrl::fromLocalFile(QStringLiteral("/tmp/one.flac"));
    one.title = QStringLiteral("One");
    one.artist = QStringLiteral("Artist A");
    one.album = QStringLiteral("Album");
    one.durationUs = 2'000'000;

    Track two;
    two.id = QStringLiteral("two");
    two.url = QUrl::fromLocalFile(QStringLiteral("/tmp/two.mp3"));
    two.title = QStringLiteral("Two");
    two.artist = QStringLiteral("Artist B");
    two.album = QStringLiteral("Album");
    two.durationUs = 3'500'000;
    return {one, two};
}

void QueueModelTest::appendsAndExposesTracks()
{
    QueueModel model;
    QSignalSpy countSpy(&model, &QueueModel::countChanged);
    model.appendTracks(sampleTracks());

    QCOMPARE(model.count(), 2);
    QCOMPARE(countSpy.count(), 1);
    QCOMPARE(model.data(model.index(0), QueueModel::TitleRole).toString(), QStringLiteral("One"));
    QCOMPARE(model.data(model.index(1), QueueModel::DurationRole).toLongLong(), 3500);
    QVERIFY(model.roleNames().values().contains("isCurrent"));
}

void QueueModelTest::movesCurrentMarker()
{
    QueueModel model;
    model.appendTracks(sampleTracks());
    QSignalSpy currentSpy(&model, &QueueModel::currentIndexChanged);

    model.setCurrentIndex(0);
    QVERIFY(model.data(model.index(0), QueueModel::IsCurrentRole).toBool());
    model.setCurrentIndex(1);

    QCOMPARE(model.currentIndex(), 1);
    QCOMPARE(currentSpy.count(), 2);
    QVERIFY(!model.data(model.index(0), QueueModel::IsCurrentRole).toBool());
    QVERIFY(model.data(model.index(1), QueueModel::IsCurrentRole).toBool());
}

void QueueModelTest::clearsQueue()
{
    QueueModel model;
    model.appendTracks(sampleTracks());
    model.setCurrentIndex(1);
    model.clear();

    QCOMPARE(model.count(), 0);
    QCOMPARE(model.currentIndex(), -1);
    QVERIFY(model.trackAt(0) == nullptr);
}

void QueueModelTest::clearsOnlyUpcomingTracks()
{
    QueueModel model;
    QVector<Track> tracks = sampleTracks();
    Track three = tracks.constFirst();
    three.id = QStringLiteral("three");
    three.title = QStringLiteral("Three");
    tracks.append(three);
    model.appendTracks(tracks);
    model.setCurrentIndex(1);

    QVERIFY(model.clearAfterCurrent());
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.currentIndex(), 1);
    QCOMPARE(model.trackAt(1)->title, QStringLiteral("Two"));
    QVERIFY(!model.clearAfterCurrent());

    QueueModel idleModel;
    idleModel.appendTracks(sampleTracks());
    QVERIFY(idleModel.clearAfterCurrent());
    QCOMPARE(idleModel.count(), 0);
    QCOMPARE(idleModel.currentIndex(), -1);
}

void QueueModelTest::removesAndReordersTracks()
{
    QueueModel model;
    model.appendTracks(sampleTracks());
    model.setCurrentIndex(1);

    QVERIFY(model.moveTrack(1, 0));
    QCOMPARE(model.currentIndex(), 0);
    QCOMPARE(model.data(model.index(0), QueueModel::TitleRole).toString(), QStringLiteral("Two"));

    QVERIFY(model.removeTrack(0));
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.currentIndex(), 0);
    QCOMPARE(model.data(model.index(0), QueueModel::TitleRole).toString(), QStringLiteral("One"));
    QVERIFY(!model.removeTrack(5));
}

void QueueModelTest::shufflesOnlyUpcomingTracks()
{
    QVector<Track> tracks;
    for(int index = 0; index < 6; ++index) {
        Track track;
        track.id = QString::number(index);
        track.title = QStringLiteral("Track %1").arg(index);
        tracks.append(track);
    }

    QueueModel model;
    model.appendTracks(tracks);
    model.setCurrentIndex(1);
    QSignalSpy orderSpy(&model, &QueueModel::orderChanged);

    QVERIFY(model.shuffleAfterCurrent(42));
    QCOMPARE(model.currentIndex(), 1);
    QCOMPARE(model.trackAt(0)->id, QStringLiteral("0"));
    QCOMPARE(model.trackAt(1)->id, QStringLiteral("1"));
    QCOMPARE(orderSpy.count(), 1);

    QStringList shuffledIds;
    for(int index = 2; index < model.count(); ++index) {
        shuffledIds.append(model.trackAt(index)->id);
    }
    shuffledIds.sort();
    QCOMPARE(shuffledIds, QStringList({QStringLiteral("2"), QStringLiteral("3"),
                                      QStringLiteral("4"), QStringLiteral("5")}));
}

QTEST_GUILESS_MAIN(QueueModelTest)

#include "QueueModelTest.moc"
