// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/PlaybackController.h"
#include "library/QueueModel.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <gst/gst.h>

using RoMusic::PlaybackController;
using RoMusic::QueueModel;
using RoMusic::Track;

namespace {

QString testAudioSinkFactory()
{
    return qEnvironmentVariable("RO_MUSIC_TEST_AUDIO_SINK", "fakesink");
}

void muteExternalSink(PlaybackController &player, const QString &sinkFactory)
{
    if(sinkFactory != QStringLiteral("fakesink")) {
        player.setVolume(0.0);
    }
}

} // namespace

class PlaybackControllerTest final : public QObject
{
    Q_OBJECT

private slots:
    void playsPausesAndAdvancesQueue();
    void repeatedSeeksPreservePlayingState();
    void pausedSeekPreservesPauseState();
    void restoresQueuePausedAtSavedPosition();
    void seeksOpusWhenAvailable();
    void seekCancelsPendingGaplessTransition();
    void reportsCorruptMediaAndRecovers();
    void rejectsUnavailableAudioSink();

private:
    static QString renderFixture(const QString &path, int frequency, const QString &encoder, int buffers = 40);
};

QString PlaybackControllerTest::renderFixture(const QString &path, int frequency, const QString &encoder, int buffers)
{
    gst_init(nullptr, nullptr);
    const QString description = QStringLiteral(
        "audiotestsrc wave=sine samplesperbuffer=1024 num-buffers=%1 freq=%2 "
        "! audio/x-raw,rate=44100,channels=1 ! audioconvert ! %3 ! filesink location=\"%4\"")
                                    .arg(buffers)
                                    .arg(frequency)
                                    .arg(encoder, path);
    GError *error = nullptr;
    GstElement *pipeline = gst_parse_launch(description.toUtf8().constData(), &error);
    if(pipeline == nullptr || error != nullptr) {
        g_clear_error(&error);
        if(pipeline != nullptr) {
            gst_object_unref(pipeline);
        }
        return {};
    }

    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstBus *bus = gst_element_get_bus(pipeline);
    GstMessage *message = gst_bus_timed_pop_filtered(
        bus, 5 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    const bool succeeded = message != nullptr && GST_MESSAGE_TYPE(message) == GST_MESSAGE_EOS;
    if(message != nullptr) {
        gst_message_unref(message);
    }
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(pipeline);
    return succeeded ? path : QString{};
}

void PlaybackControllerTest::playsPausesAndAdvancesQueue()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("first.flac")), 440, QStringLiteral("flacenc"));
    const QString second = renderFixture(directory.filePath(QStringLiteral("second.mp3")), 660, QStringLiteral("lamemp3enc ! id3v2mux"));
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 80, 2000);

    player.pause();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
    player.play();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 1500);

    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Stopped, 3000);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
}

void PlaybackControllerTest::repeatedSeeksPreservePlayingState()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("seek.flac")),
                                       440, QStringLiteral("flacenc"), 520);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    player.addFiles({QUrl::fromLocalFile(path)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 10000, 3000);

    const QList<double> targets = {
        0.10, 0.50, 0.90, 0.20, 0.72, 0.33, 0.81, 0.12, 0.64, 0.41,
        0.88, 0.24, 0.57, 0.16, 0.76, 0.36, 0.68, 0.28, 0.84, 0.45,
    };
    for(const double fraction : targets) {
        const int previousCount = seekSpy.count();
        const qint64 requestedMs = static_cast<qint64>(fraction * player.durationMs());
        QVERIFY(player.seekFraction(fraction));
        QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), previousCount + 1, 3000);
        const QList<QVariant> result = seekSpy.constLast();
        QVERIFY2(result.at(2).toBool(), qPrintable(player.seekErrorMessage()));
        QVERIFY(qAbs(player.positionMs() - requestedMs) <= 900);
        QCOMPARE(player.state(), PlaybackController::State::Playing);
    }

    const int burstStartCount = seekSpy.count();
    for(int index = 0; index < 20; ++index) {
        QVERIFY(player.seekFraction(0.15 + index * 0.025));
    }
    QTRY_VERIFY_WITH_TIMEOUT(!player.seekInProgress(), 4000);
    QCOMPARE(seekSpy.count(), burstStartCount + 2);
    QVERIFY(seekSpy.constLast().at(2).toBool());
    QVERIFY(qAbs(player.positionMs() - static_cast<qint64>(0.625 * player.durationMs())) <= 900);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
}

void PlaybackControllerTest::pausedSeekPreservesPauseState()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("paused.mp3")),
                                       523, QStringLiteral("lamemp3enc ! id3v2mux"), 400);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    player.addFiles({QUrl::fromLocalFile(path)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 7000, 3000);
    player.pause();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);

    QVERIFY(player.seekFraction(0.5));
    QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), 1, 3000);
    QVERIFY2(seekSpy.constLast().at(2).toBool(), qPrintable(player.seekErrorMessage()));
    QCOMPARE(player.state(), PlaybackController::State::Paused);
    const qint64 pausedPosition = player.positionMs();
    QTest::qWait(300);
    QCOMPARE(player.state(), PlaybackController::State::Paused);
    QVERIFY(qAbs(player.positionMs() - pausedPosition) <= 120);

    player.play();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 1500);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > pausedPosition + 80, 1500);
}

void PlaybackControllerTest::restoresQueuePausedAtSavedPosition()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("restore.flac")),
                                       494, QStringLiteral("flacenc"), 520);
    QVERIFY(!path.isEmpty());

    Track track;
    track.id = QStringLiteral("library:42");
    track.url = QUrl::fromLocalFile(path);
    track.title = QStringLiteral("Kaldığım parça");
    track.artist = QStringLiteral("Sanatçı");
    track.durationUs = 12'000'000;

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    player.restoreQueue({track}, 0, 5'000, 0.47);

    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 0, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), 1, 3000);
    QVERIFY2(seekSpy.constLast().at(2).toBool(), qPrintable(player.seekErrorMessage()));
    QVERIFY(qAbs(player.positionMs() - 5'000) <= 900);
    QCOMPARE(player.volume(), 0.47);
    QTest::qWait(250);
    QCOMPARE(player.state(), PlaybackController::State::Paused);
}

void PlaybackControllerTest::seeksOpusWhenAvailable()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("seek.opus")), 587,
                                       QStringLiteral("audioresample ! audio/x-raw,rate=48000 ! opusenc ! oggmux"), 360);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    player.addFiles({QUrl::fromLocalFile(path)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 7000, 3000);
    QVERIFY(player.seekFraction(0.6));
    QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), 1, 3000);
    QVERIFY2(seekSpy.constLast().at(2).toBool(), qPrintable(player.seekErrorMessage()));
    QVERIFY(qAbs(player.positionMs() - static_cast<qint64>(0.6 * player.durationMs())) <= 900);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
}

void PlaybackControllerTest::seekCancelsPendingGaplessTransition()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("gapless-first.flac")),
                                        440, QStringLiteral("flacenc"), 440);
    const QString second = renderFixture(directory.filePath(QStringLiteral("gapless-second.flac")),
                                         660, QStringLiteral("flacenc"), 440);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    bool cancellationRequested = false;
    connect(&player, &PlaybackController::gaplessPendingChanged, &player,
            [&player, &cancellationRequested](bool pending) {
        if(pending && !cancellationRequested) {
            cancellationRequested = true;
            player.seekFraction(0.25);
        }
    });

    player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 9000, 3000);
    QVERIFY(player.seekMs(player.durationMs() - 2500));

    QTRY_VERIFY_WITH_TIMEOUT(cancellationRequested, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(seekSpy.count() >= 2, 5000);
    QVERIFY2(seekSpy.constLast().at(2).toBool(), qPrintable(player.seekErrorMessage()));
    QCOMPARE(queue.currentIndex(), 0);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QVERIFY(!player.gaplessPending());
    QVERIFY(qAbs(player.positionMs() - player.durationMs() / 4) <= 1000);
    QTest::qWait(800);
    QCOMPARE(queue.currentIndex(), 0);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
}

void PlaybackControllerTest::reportsCorruptMediaAndRecovers()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString corruptPath = directory.filePath(QStringLiteral("corrupt.mp3"));
    QFile corruptFile(corruptPath);
    QVERIFY(corruptFile.open(QIODevice::WriteOnly));
    QCOMPARE(corruptFile.write("this is not an audio stream"), 27);
    corruptFile.close();

    const QString validPath = renderFixture(directory.filePath(QStringLiteral("recovery.flac")),
                                            523, QStringLiteral("flacenc"), 300);
    QVERIFY(!validPath.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    player.addFiles({QUrl::fromLocalFile(corruptPath)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Error, 3000);
    QVERIFY(!player.errorMessage().isEmpty());

    player.addFiles({QUrl::fromLocalFile(validPath)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
    QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
    QVERIFY(player.seekFraction(0.5));
    QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), 1, 3000);
    QVERIFY2(seekSpy.constLast().at(2).toBool(), qPrintable(player.seekErrorMessage()));
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Stopped, 5000);
}

void PlaybackControllerTest::rejectsUnavailableAudioSink()
{
    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("ro-music-missing-sink"));

    QCOMPARE(player.state(), PlaybackController::State::Error);
    QVERIFY(player.errorMessage().contains(QStringLiteral("ro-music-missing-sink")));
    player.play();
    QCOMPARE(player.state(), PlaybackController::State::Error);
}

QTEST_GUILESS_MAIN(PlaybackControllerTest)

#include "PlaybackControllerTest.moc"
