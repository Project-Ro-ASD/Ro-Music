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

class PlaybackControllerTest final : public QObject
{
    Q_OBJECT

private slots:
    void playsPausesAndAdvancesQueue();
    void reportsCorruptMediaAndRecovers();
    void rejectsUnavailableAudioSink();

private:
    static QString renderFixture(const QString &path, int frequency, const QString &encoder);
};

QString PlaybackControllerTest::renderFixture(const QString &path, int frequency, const QString &encoder)
{
    gst_init(nullptr, nullptr);
    const QString description = QStringLiteral(
        "audiotestsrc wave=sine samplesperbuffer=1024 num-buffers=40 freq=%1 "
        "! audio/x-raw,rate=44100,channels=1 ! audioconvert ! %2 ! filesink location=\"%3\"")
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
    const QString sinkFactory = qEnvironmentVariable("RO_MUSIC_TEST_AUDIO_SINK", "fakesink");
    PlaybackController player(&queue, nullptr, sinkFactory);
    if(sinkFactory != QStringLiteral("fakesink")) {
        player.setVolume(0.0);
    }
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
                                            523, QStringLiteral("flacenc"));
    QVERIFY(!validPath.isEmpty());

    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("fakesink"));
    player.addFiles({QUrl::fromLocalFile(corruptPath)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Error, 3000);
    QVERIFY(!player.errorMessage().isEmpty());

    player.addFiles({QUrl::fromLocalFile(validPath)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Stopped, 3000);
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
