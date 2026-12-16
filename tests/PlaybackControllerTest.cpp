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
    void outputSinkRendersAudio();
    void repeatedSeeksPreservePlayingState();
    void pausedSeekPreservesPauseState();
    void systemSleepPreservesPlaybackIntent();
    void replayGainModesPreservePlaybackAndUseTags();
    void equalizerPresetsApplyWithoutInterruptingPlayback();
    void manualCrossfadeOverlapsAndPromotesTarget();
    void automaticCrossfadeStartsBeforeNaturalEnd();
    void combinedCrossfadeSupportsBothTriggers();
    void crossfadePauseSeekAndRepeatGuards();
    void r128TagsTakePrecedence();
    void restoresQueuePausedAtSavedPosition();
    void clearingQueueKeepsCurrentTrack();
    void shuffleAndRepeatModesPreserveNavigationContract();
    void repeatTrackRestartsAtEnd();
    void seeksOpusWhenAvailable();
    void seekCancelsPendingGaplessTransition();
    void reportsCorruptMediaAndRecovers();
    void rejectsUnavailableAudioSink();

private:
    static QString renderFixture(const QString &path, int frequency, const QString &encoder,
                                 int buffers = 40, const QString &tags = {});
};

QString PlaybackControllerTest::renderFixture(const QString &path, int frequency,
                                              const QString &encoder, int buffers,
                                              const QString &tags)
{
    gst_init(nullptr, nullptr);
    const QString tagInjection = tags.isEmpty()
        ? QString{} : QStringLiteral("! taginject tags=\"%1\" ").arg(tags);
    const QString description = QStringLiteral(
        "audiotestsrc wave=sine samplesperbuffer=1024 num-buffers=%1 freq=%2 "
        "! audio/x-raw,rate=44100,channels=1 %3! audioconvert ! %4 ! filesink location=\"%5\"")
                                    .arg(buffers)
                                    .arg(frequency)
                                    .arg(tagInjection, encoder, path);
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

void PlaybackControllerTest::outputSinkRendersAudio()
{
    // Regression: with a live crossfade router, pipewiresink(sync=true) never
    // started while the playback clock kept advancing, so position-based tests
    // passed with total silence. Require the final sink to render buffers.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("render.flac")),
                                       440, QStringLiteral("flacenc"), 260);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    player.addFiles({QUrl::fromLocalFile(path)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 1000, 4000);
    const quint64 firstCount = player.renderedOutputBufferCount();
    QVERIFY2(firstCount > 0, "output sink has not rendered any audio buffer");
    QTRY_VERIFY_WITH_TIMEOUT(player.renderedOutputBufferCount() > firstCount, 2000);

    // Paused: the output router stops too, so the stream is released while idle.
    player.pause();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
    QTest::qWait(300);
    const quint64 pausedCount = player.renderedOutputBufferCount();
    QTest::qWait(600);
    QCOMPARE(player.renderedOutputBufferCount(), pausedCount);
    player.play();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 1500);
    QTRY_VERIFY_WITH_TIMEOUT(player.renderedOutputBufferCount() > pausedCount, 2000);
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

void PlaybackControllerTest::systemSleepPreservesPlaybackIntent()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("sleep.flac")),
                                       392, QStringLiteral("flacenc"), 520);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    player.addFiles({QUrl::fromLocalFile(path)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 150, 2000);

    player.handleSystemSleep(true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
    const qint64 sleepingPosition = player.positionMs();
    QTest::qWait(300);
    QVERIFY(qAbs(player.positionMs() - sleepingPosition) <= 150);

    player.handleSystemSleep(false);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > sleepingPosition + 80, 2000);

    player.pause();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
    player.handleSystemSleep(true);
    player.handleSystemSleep(false);
    QTest::qWait(1000);
    QCOMPARE(player.state(), PlaybackController::State::Paused);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
}

void PlaybackControllerTest::replayGainModesPreservePlaybackAndUseTags()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(
        directory.filePath(QStringLiteral("replaygain.flac")), 440, QStringLiteral("flacenc"), 520,
        QStringLiteral("replaygain-track-gain=-6.0,replaygain-album-gain=-3.0"));
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    if(!player.replayGainAvailable()) {
        QSKIP("rgvolume/rglimiter GStreamer eklentileri bu sistemde yok");
    }

    player.addFiles({QUrl::fromLocalFile(path)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 180, 2000);
    const qint64 playingPosition = player.positionMs();

    QVERIFY(player.setReplayGainMode(PlaybackController::ReplayGainTrack));
    QCOMPARE(player.replayGainMode(), PlaybackController::ReplayGainTrack);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() >= playingPosition - 900, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(
        player.replayGainDescription().contains(QStringLiteral("ReplayGain/R128 parça etiketi")), 3000);
    QVERIFY(player.replayGainDescription().contains(QStringLiteral("hedef -6,0 dB"))
            || player.replayGainDescription().contains(QStringLiteral("hedef -6.0 dB")));

    player.pause();
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
    const qint64 pausedPosition = player.positionMs();
    QVERIFY(player.setReplayGainMode(PlaybackController::ReplayGainAlbum));
    QCOMPARE(player.replayGainMode(), PlaybackController::ReplayGainAlbum);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 3000);
    QVERIFY(qAbs(player.positionMs() - pausedPosition) <= 900);
    QTRY_VERIFY_WITH_TIMEOUT(
        player.replayGainDescription().contains(QStringLiteral("ReplayGain/R128 albüm etiketi")), 3000);
    QVERIFY(player.replayGainDescription().contains(QStringLiteral("hedef -3,0 dB"))
            || player.replayGainDescription().contains(QStringLiteral("hedef -3.0 dB")));

    QVERIFY(player.setReplayGainMode(PlaybackController::ReplayGainOff));
    QCOMPARE(player.replayGainMode(), PlaybackController::ReplayGainOff);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 3000);
    QVERIFY(player.replayGainDescription().startsWith(QStringLiteral("Kapalı")));
}

void PlaybackControllerTest::equalizerPresetsApplyWithoutInterruptingPlayback()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("equalizer.flac")),
                                       440, QStringLiteral("flacenc"), 360);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    if(!player.equalizerAvailable()) {
        QSKIP("GStreamer equalizer-10bands/rglimiter eklentileri bulunamadı");
    }

    QSignalSpy equalizerSpy(&player, &PlaybackController::equalizerChanged);
    QVERIFY(player.setEqualizerEnabled(true));
    for(int preset = PlaybackController::EqualizerFlat;
        preset <= PlaybackController::EqualizerClassical; ++preset) {
        QVERIFY(player.setEqualizerPreset(preset));
        QCOMPARE(player.equalizerPreset(), preset);
        QCOMPARE(player.equalizerBandGains().size(), 10);
    }
    QVERIFY(player.setEqualizerPreset(PlaybackController::EqualizerBass));
    QCOMPARE(player.equalizerPreset(), static_cast<int>(PlaybackController::EqualizerBass));
    QCOMPARE(player.equalizerBandGains().size(), 10);
    QCOMPARE(player.equalizerBandGains().at(0).toDouble(), 6.0);
    QVERIFY(player.equalizerDescription().contains(QStringLiteral("ön kazanç -6")));

    player.addFiles({QUrl::fromLocalFile(path)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 150, 2000);
    const qint64 beforeChange = player.positionMs();

    QVERIFY(player.setEqualizerPreset(PlaybackController::EqualizerVocal));
    QVERIFY(player.setEqualizerBandGain(9, 30.0));
    QCOMPARE(player.equalizerPreset(), static_cast<int>(PlaybackController::EqualizerCustom));
    QCOMPARE(player.equalizerBandGains().at(9).toDouble(), 12.0);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > beforeChange, 2000);

    for(int mode = PlaybackController::ReplayGainOff;
        mode <= PlaybackController::ReplayGainAlbum; ++mode) {
        QVERIFY(player.setReplayGainMode(mode));
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
        QVERIFY(player.equalizerEnabled());
        QCOMPARE(player.equalizerBandGains().at(9).toDouble(), 12.0);
    }
    QVERIFY(player.setEqualizerEnabled(false));
    QVERIFY(!player.equalizerEnabled());
    QVERIFY(equalizerSpy.count() >= 5);
}

void PlaybackControllerTest::manualCrossfadeOverlapsAndPromotesTarget()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("manual-first.flac")),
                                        440, QStringLiteral("flacenc"), 220);
    const QString second = renderFixture(directory.filePath(QStringLiteral("manual-second.flac")),
                                         660, QStringLiteral("flacenc"), 220);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    QueueModel queue;
    PlaybackController player(&queue, nullptr, testAudioSinkFactory());
    QVERIFY(player.crossfadeAvailable());
    player.setCrossfadeSettings(PlaybackController::CrossfadeManual, 1);
    player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.positionMs() > 120, 2000);
    player.playIndex(1);
    QVERIFY(player.crossfadeActive());
    QCOMPARE(queue.currentIndex(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 1500);
    QTRY_VERIFY_WITH_TIMEOUT(!player.crossfadeActive(), 2500);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
}

void PlaybackControllerTest::automaticCrossfadeStartsBeforeNaturalEnd()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("auto-first.flac")),
                                        392, QStringLiteral("flacenc"), 130);
    const QString second = renderFixture(directory.filePath(QStringLiteral("auto-second.flac")),
                                         784, QStringLiteral("flacenc"), 180);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    QueueModel queue;
    PlaybackController player(&queue, nullptr, testAudioSinkFactory());
    player.setCrossfadeSettings(PlaybackController::CrossfadeAutomatic, 1);
    player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(player.crossfadeActive(), 5000);
    QVERIFY(player.positionMs() < player.durationMs());
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!player.crossfadeActive(), 2500);
    QCOMPARE(player.state(), PlaybackController::State::Playing);
    QVERIFY2(player.errorMessage().isEmpty(), qPrintable(player.errorMessage()));
}

void PlaybackControllerTest::combinedCrossfadeSupportsBothTriggers()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("combined-first.flac")),
                                        300, QStringLiteral("flacenc"), 180);
    const QString second = renderFixture(directory.filePath(QStringLiteral("combined-second.flac")),
                                         500, QStringLiteral("flacenc"), 140);
    const QString third = renderFixture(directory.filePath(QStringLiteral("combined-third.flac")),
                                        700, QStringLiteral("flacenc"), 180);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());
    QVERIFY(!third.isEmpty());

    QueueModel queue;
    PlaybackController player(&queue, nullptr, testAudioSinkFactory());
    player.setCrossfadeSettings(PlaybackController::CrossfadeAutomaticAndManual, 1);
    player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second),
                     QUrl::fromLocalFile(third)}, true);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 3, 3000);

    player.playIndex(1);
    QVERIFY(player.crossfadeActive());
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!player.crossfadeActive(), 2500);
    QTRY_VERIFY_WITH_TIMEOUT(player.crossfadeActive(), 4000);
    QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 2, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!player.crossfadeActive(), 2500);
}

void PlaybackControllerTest::crossfadePauseSeekAndRepeatGuards()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString first = renderFixture(directory.filePath(QStringLiteral("guard-first.flac")),
                                        330, QStringLiteral("flacenc"), 520);
    const QString second = renderFixture(directory.filePath(QStringLiteral("guard-second.flac")),
                                         550, QStringLiteral("flacenc"), 220);
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());

    {
        QueueModel queue;
        PlaybackController player(&queue, nullptr, testAudioSinkFactory());
        player.setCrossfadeSettings(PlaybackController::CrossfadeManual, 2);
        player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(queue.count(), 2, 3000);
        player.playIndex(1);
        QVERIFY(player.crossfadeActive());
        QTest::qWait(200);
        player.pause();
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Paused, 1500);
        QTest::qWait(900);
        QVERIFY(player.crossfadeActive());
        QCOMPARE(queue.currentIndex(), 0);
        player.play();
        QTRY_COMPARE_WITH_TIMEOUT(queue.currentIndex(), 1, 2500);
        QTRY_VERIFY_WITH_TIMEOUT(!player.crossfadeActive(), 3000);
    }

    {
        QueueModel queue;
        PlaybackController player(&queue, nullptr, testAudioSinkFactory());
        player.setCrossfadeSettings(PlaybackController::CrossfadeAutomatic, 2);
        player.addFiles({QUrl::fromLocalFile(first), QUrl::fromLocalFile(second)}, true);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 10'000, 3000);
        QSignalSpy seekSpy(&player, &PlaybackController::seekFinished);
        QVERIFY(player.seekFraction(0.92));
        QTRY_COMPARE_WITH_TIMEOUT(seekSpy.count(), 1, 3000);
        QVERIFY(seekSpy.constLast().at(2).toBool());
        QTest::qWait(350);
        QVERIFY(!player.crossfadeActive());
        QCOMPARE(queue.currentIndex(), 0);
    }

    {
        QueueModel queue;
        PlaybackController player(&queue, nullptr, testAudioSinkFactory());
        player.setRepeatMode(PlaybackController::RepeatTrack);
        player.setCrossfadeSettings(PlaybackController::CrossfadeAutomatic, 1);
        player.addFiles({QUrl::fromLocalFile(second), QUrl::fromLocalFile(first)}, true);
        QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
        QTest::qWait(5500);
        QCOMPARE(queue.currentIndex(), 0);
        QVERIFY(!player.crossfadeActive());
    }
}

void PlaybackControllerTest::r128TagsTakePrecedence()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(
        directory.filePath(QStringLiteral("r128.flac")), 523, QStringLiteral("flacenc"), 220,
        QStringLiteral("replaygain-track-gain=-2.0,r128-track-gain=-8.0"));
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    PlaybackController player(&queue, nullptr, testAudioSinkFactory());
    if(!player.replayGainAvailable()) {
        QSKIP("rgvolume/rglimiter GStreamer eklentileri bu sistemde yok");
    }
    QVERIFY(player.setReplayGainMode(PlaybackController::ReplayGainTrack));
    player.addFiles({QUrl::fromLocalFile(path)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(
        player.replayGainDescription().contains(QStringLiteral("ReplayGain/R128 parça etiketi")), 3000);
    const QString description = player.replayGainDescription();
    // GStreamer converts the -23 LUFS R128 reference to ReplayGain's -18 LUFS
    // reference, so an encoded -8 dB R128 tag becomes a -3 dB target.
    QVERIFY2(description.contains(QStringLiteral("hedef -3,0 dB"))
                 || description.contains(QStringLiteral("hedef -3.0 dB")),
             qPrintable(description));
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

void PlaybackControllerTest::clearingQueueKeepsCurrentTrack()
{
    Track one;
    one.id = QStringLiteral("one");
    one.title = QStringLiteral("One");
    Track two;
    two.id = QStringLiteral("two");
    two.title = QStringLiteral("Two");
    Track three;
    three.id = QStringLiteral("three");
    three.title = QStringLiteral("Three");

    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("fakesink"));
    queue.appendTracks({one, two, three});
    queue.setCurrentIndex(1);

    player.clearQueue();

    QCOMPARE(queue.count(), 2);
    QCOMPARE(queue.currentIndex(), 1);
    QCOMPARE(queue.trackAt(1)->title, QStringLiteral("Two"));
    QCOMPARE(player.state(), PlaybackController::State::Idle);
}

void PlaybackControllerTest::shuffleAndRepeatModesPreserveNavigationContract()
{
    QVector<Track> tracks;
    for(int index = 0; index < 6; ++index) {
        Track track;
        track.id = QString::number(index);
        track.title = QStringLiteral("Track %1").arg(index);
        tracks.append(track);
    }

    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("fakesink"));
    queue.appendTracks(tracks);
    queue.setCurrentIndex(1);
    QSignalSpy shuffleSpy(&player, &PlaybackController::shuffleEnabledChanged);
    QSignalSpy repeatSpy(&player, &PlaybackController::repeatModeChanged);

    player.setShuffleEnabled(true);
    QVERIFY(player.shuffleEnabled());
    QCOMPARE(shuffleSpy.count(), 1);
    QCOMPARE(queue.currentIndex(), 1);
    QCOMPARE(queue.trackAt(0)->id, QStringLiteral("0"));
    QCOMPARE(queue.trackAt(1)->id, QStringLiteral("1"));

    queue.setCurrentIndex(queue.count() - 1);
    player.setRepeatMode(PlaybackController::RepeatQueue);
    QCOMPARE(player.repeatMode(), PlaybackController::RepeatQueue);
    QCOMPARE(repeatSpy.count(), 1);
    QVERIFY(player.canGoNext());
    player.next();
    QCOMPARE(queue.currentIndex(), 0);

    player.setRepeatMode(PlaybackController::RepeatTrack);
    QCOMPARE(player.repeatMode(), PlaybackController::RepeatTrack);
    player.cycleRepeatMode();
    QCOMPARE(player.repeatMode(), PlaybackController::RepeatQueue);
    player.cycleRepeatMode();
    QCOMPARE(player.repeatMode(), PlaybackController::RepeatOff);
}

void PlaybackControllerTest::repeatTrackRestartsAtEnd()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFixture(directory.filePath(QStringLiteral("repeat.flac")),
                                       440, QStringLiteral("flacenc"), 40);
    QVERIFY(!path.isEmpty());

    QueueModel queue;
    const QString sinkFactory = testAudioSinkFactory();
    PlaybackController player(&queue, nullptr, sinkFactory);
    muteExternalSink(player, sinkFactory);
    QSignalSpy trackSpy(&player, &PlaybackController::currentTrackChanged);
    player.setRepeatMode(PlaybackController::RepeatTrack);
    player.addFiles({QUrl::fromLocalFile(path)}, true);

    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Playing, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(trackSpy.count() >= 2, 4000);
    QCOMPARE(queue.currentIndex(), 0);
    QCOMPARE(player.state(), PlaybackController::State::Playing);

    player.setRepeatMode(PlaybackController::RepeatOff);
    QTRY_COMPARE_WITH_TIMEOUT(player.state(), PlaybackController::State::Stopped, 3000);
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
