// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/AppSettings.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QtTest>

using RoMusic::AppSettings;

class AppSettingsTest final : public QObject
{
    Q_OBJECT

private slots:
    void persistsPlaybackModes();
    void persistsAudioOutputDevice();
    void persistsReplayGainMode();
    void persistsEqualizerSettings();
    void persistsCrossfadeSettings();
    void trackNotificationsAreOffByDefault();
    void nonPersistentModeLeavesSettingsUntouched();
};

void AppSettingsTest::persistsPlaybackModes()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setOrganizationName(QStringLiteral("RoMusicTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SettingsPersistence"));

    {
        AppSettings settings(true);
        QVERIFY(!settings.shuffleEnabled());
        QCOMPARE(settings.repeatMode(), 0);
        settings.savePlaybackModes(true, 2);
    }

    AppSettings restored(true);
    QVERIFY(restored.shuffleEnabled());
    QCOMPARE(restored.repeatMode(), 2);
}

void AppSettingsTest::nonPersistentModeLeavesSettingsUntouched()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsNonPersistent"));

    {
        AppSettings persisted(true);
        persisted.savePlaybackModes(true, 2);
    }
    {
        AppSettings diagnostic(false);
        diagnostic.savePlaybackModes(false, 1);
        diagnostic.saveReplayGainMode(1);
        diagnostic.saveEqualizer(true, 7, {12.0, -12.0});
        diagnostic.saveCrossfade(3, 12);
        QVERIFY(!diagnostic.shuffleEnabled());
        QCOMPARE(diagnostic.repeatMode(), 1);
        QCOMPARE(diagnostic.replayGainMode(), 1);
        QVERIFY(diagnostic.equalizerEnabled());
        QCOMPARE(diagnostic.crossfadeMode(), 3);
        QCOMPARE(diagnostic.crossfadeDurationSeconds(), 12);
    }

    AppSettings restored(true);
    QVERIFY(restored.shuffleEnabled());
    QCOMPARE(restored.repeatMode(), 2);
    QCOMPARE(restored.replayGainMode(), 0);
    QVERIFY(!restored.equalizerEnabled());
    QCOMPARE(restored.crossfadeMode(), 0);
    QCOMPARE(restored.crossfadeDurationSeconds(), 5);
}

void AppSettingsTest::persistsAudioOutputDevice()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsAudioOutput"));

    const QString id = QStringLiteral("alsa_output.test.analog-stereo");
    const QString name = QStringLiteral("Test Analog Stereo");
    {
        AppSettings settings(true);
        settings.saveAudioOutputDevice(id, name);
    }

    AppSettings restored(true);
    QCOMPARE(restored.audioOutputDeviceId(), id);
    QCOMPARE(restored.audioOutputDeviceName(), name);
}

void AppSettingsTest::persistsReplayGainMode()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsReplayGain"));

    {
        AppSettings settings(true);
        QCOMPARE(settings.replayGainMode(), 0);
        settings.saveReplayGainMode(2);
    }

    AppSettings restored(true);
    QCOMPARE(restored.replayGainMode(), 2);
}

void AppSettingsTest::persistsEqualizerSettings()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsEqualizer"));

    QVariantList gains{4.0, 3.0, 2.0, 1.0, 0.0, -1.0, -2.0, -3.0, -4.0, 18.0};
    {
        AppSettings settings(true);
        settings.saveEqualizer(true, 7, gains);
    }

    AppSettings restored(true);
    QVERIFY(restored.equalizerEnabled());
    QCOMPARE(restored.equalizerPreset(), 7);
    QCOMPARE(restored.equalizerBandGains().size(), 10);
    QCOMPARE(restored.equalizerBandGains().at(0).toDouble(), 4.0);
    QCOMPARE(restored.equalizerBandGains().at(9).toDouble(), 12.0);
}

void AppSettingsTest::persistsCrossfadeSettings()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsCrossfade"));

    {
        AppSettings settings(true);
        QCOMPARE(settings.crossfadeMode(), 0);
        QCOMPARE(settings.crossfadeDurationSeconds(), 5);
        settings.saveCrossfade(3, 14);
    }

    AppSettings restored(true);
    QCOMPARE(restored.crossfadeMode(), 3);
    QCOMPARE(restored.crossfadeDurationSeconds(), 12);
}

void AppSettingsTest::trackNotificationsAreOffByDefault()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QCoreApplication::setApplicationName(QStringLiteral("SettingsNotifications"));

    {
        AppSettings settings(true);
        QCOMPARE(settings.trackNotificationsEnabled(), false);
        QSignalSpy changed(&settings, &AppSettings::trackNotificationsEnabledChanged);
        settings.setTrackNotificationsEnabled(true);
        settings.setTrackNotificationsEnabled(true);
        QCOMPARE(changed.count(), 1);
    }
    {
        AppSettings restored(true);
        QCOMPARE(restored.trackNotificationsEnabled(), true);
        restored.setTrackNotificationsEnabled(false);
    }
    AppSettings restoredOff(true);
    QCOMPARE(restoredOff.trackNotificationsEnabled(), false);
}

QTEST_GUILESS_MAIN(AppSettingsTest)

#include "AppSettingsTest.moc"
