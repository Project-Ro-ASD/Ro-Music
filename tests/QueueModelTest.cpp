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
};

static QVector<Track> sampleTracks()
{
    return {
        {QStringLiteral("one"), QUrl::fromLocalFile(QStringLiteral("/tmp/one.flac")), QStringLiteral("One"), QStringLiteral("Artist A"), QStringLiteral("Album"), 2'000'000, {}, {}},
        {QStringLiteral("two"), QUrl::fromLocalFile(QStringLiteral("/tmp/two.mp3")), QStringLiteral("Two"), QStringLiteral("Artist B"), QStringLiteral("Album"), 3'500'000, {}, {}},
    };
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

QTEST_GUILESS_MAIN(QueueModelTest)

#include "QueueModelTest.moc"
