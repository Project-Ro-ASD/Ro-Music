// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/AppSettings.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

using RoMusic::AppSettings;

class AppSettingsTest final : public QObject
{
    Q_OBJECT

private slots:
    void persistsPlaybackModes();
    void persistsAudioOutputDevice();
    void persistsReplayGainMode();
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
        QVERIFY(!diagnostic.shuffleEnabled());
        QCOMPARE(diagnostic.repeatMode(), 1);
        QCOMPARE(diagnostic.replayGainMode(), 1);
    }

    AppSettings restored(true);
    QVERIFY(restored.shuffleEnabled());
    QCOMPARE(restored.repeatMode(), 2);
    QCOMPARE(restored.replayGainMode(), 0);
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

QTEST_GUILESS_MAIN(AppSettingsTest)

#include "AppSettingsTest.moc"
