// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppDisplayName.h"
#include "audio/AudioOutputManager.h"
#include "audio/PlaybackController.h"
#include "integrations/KdeDesktopIntegration.h"
#include "integrations/MprisService.h"
#include "integrations/PowerEventMonitor.h"
#include "library/LibraryController.h"
#include "library/QueueModel.h"
#include "settings/AppSettings.h"

#include <KDBusService>

#include <QApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QFile>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include <sys/resource.h>

#include <algorithm>
#include <functional>
#include <memory>

namespace {

QList<QUrl> urlsFromArguments(const QStringList &arguments, const QString &workingDirectory = {})
{
    QList<QUrl> urls;
    for(int index = 1; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        if(argument.startsWith(QLatin1Char('-'))) {
            continue;
        }
        QUrl url = QUrl::fromUserInput(argument, workingDirectory, QUrl::AssumeLocalFile);
        if(url.isLocalFile()) {
            urls.append(url);
        }
    }
    return urls;
}

void raiseRoot(QQmlApplicationEngine &engine)
{
    if(!engine.rootObjects().isEmpty()) {
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "raiseAndActivate");
    }
}

qint64 residentMemoryKiB()
{
    QFile status(QStringLiteral("/proc/self/status"));
    if(!status.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return -1;
    }
    while(!status.atEnd()) {
        const QByteArray line = status.readLine();
        if(line.startsWith("VmRSS:")) {
            const QList<QByteArray> fields = line.simplified().split(' ');
            return fields.size() >= 2 ? fields.at(1).toLongLong() : -1;
        }
    }
    return -1;
}

double processCpuMs()
{
    rusage usage{};
    if(getrusage(RUSAGE_SELF, &usage) != 0) {
        return -1.0;
    }
    const double userMs = usage.ru_utime.tv_sec * 1000.0 + usage.ru_utime.tv_usec / 1000.0;
    const double systemMs = usage.ru_stime.tv_sec * 1000.0 + usage.ru_stime.tv_usec / 1000.0;
    return userMs + systemMs;
}

qint64 peakResidentMemoryKiB()
{
    rusage usage{};
    return getrusage(RUSAGE_SELF, &usage) == 0 ? usage.ru_maxrss : -1;
}

double percentile(const QVector<double> &sortedValues, double fraction)
{
    if(sortedValues.isEmpty()) {
        return -1.0;
    }
    const qsizetype index = std::clamp<qsizetype>(
        static_cast<qsizetype>(fraction * static_cast<double>(sortedValues.size() - 1)), 0, sortedValues.size() - 1);
    return sortedValues.at(index);
}

} // namespace

int main(int argc, char *argv[])
{
    QElapsedTimer processWallClock;
    processWallClock.start();
    const double initialCpuMs = processCpuMs();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Ro-Music"));
    // Ayar yolu ve --version için kimlik "Ro-Music" kalır; kullanıcıya görünen ad sistem
    // diline göre Müzik / Music (Ro-ASD uygulama adlandırma v1).
    app.setApplicationDisplayName(RoMusic::AppDisplayName::current());
    app.setApplicationVersion(QStringLiteral(RO_MUSIC_VERSION));
    app.setOrganizationName(QStringLiteral("Ro-ASD"));
    app.setOrganizationDomain(QStringLiteral("roasd.org"));
    app.setDesktopFileName(QStringLiteral("org.roasd.RoMusic"));
    QIcon applicationIcon = QIcon::fromTheme(QStringLiteral("org.roasd.RoMusic"));
    if(applicationIcon.isNull()) {
        applicationIcon = QIcon(QStringLiteral(
            ":/org/roasd/RoMusic/icons/packaging/org.roasd.RoMusic.svg"));
    }
    app.setWindowIcon(applicationIcon);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("KDE Plasma ve Ro-ASD için yerel müzik oynatıcı"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption diagnosticsOption(QStringLiteral("diagnostics-smoke"),
                                         QStringLiteral("UI'ı ölç, JSON raporla ve otomatik çık."));
    QCommandLineOption screenshotOption(QStringLiteral("diagnostics-screenshot"),
                                        QStringLiteral("Diagnostics ekran görüntüsünü bu yola yaz."),
                                        QStringLiteral("path"));
    QCommandLineOption animationOption(QStringLiteral("animation-mode"),
                                       QStringLiteral("Başlangıç animasyon modu: full, reduced veya off."),
                                       QStringLiteral("mode"), QStringLiteral("full"));
    QCommandLineOption diagnosticsPageOption(QStringLiteral("diagnostics-page"),
                                             QStringLiteral("Tanıda açılacak sayfa: now, library veya settings."),
                                             QStringLiteral("page"), QStringLiteral("now"));
    parser.addOption(diagnosticsOption);
    parser.addOption(screenshotOption);
    parser.addOption(animationOption);
    parser.addOption(diagnosticsPageOption);
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Çalınacak yerel ses dosyaları"), QStringLiteral("[files...]"));
    parser.process(app);

    const bool diagnosticsMode = parser.isSet(diagnosticsOption);
    const QString animationMode = parser.value(animationOption).toLower();
    const QStringList animationModes = {QStringLiteral("full"), QStringLiteral("reduced"), QStringLiteral("off")};
    const int animationModeIndex = animationModes.indexOf(animationMode);
    if(animationModeIndex < 0) {
        parser.showHelp(2);
    }
    const QString diagnosticsPage = parser.value(diagnosticsPageOption).toLower();
    if(diagnosticsPage != QStringLiteral("now") && diagnosticsPage != QStringLiteral("library")
       && diagnosticsPage != QStringLiteral("settings")) {
        parser.showHelp(2);
    }

    std::unique_ptr<KDBusService> uniqueService;
    if(!diagnosticsMode) {
        uniqueService = std::make_unique<KDBusService>(KDBusService::Unique);
    }
    RoMusic::QueueModel queue;
    RoMusic::AppSettings appSettings(!diagnosticsMode);
    RoMusic::AudioOutputManager audioOutputs(
        !diagnosticsMode, appSettings.audioOutputDeviceId(), appSettings.audioOutputDeviceName());
    RoMusic::PlaybackController player(&queue, nullptr,
                                       diagnosticsMode ? QStringLiteral("fakesink") : QString{});
    QObject::connect(&audioOutputs, &RoMusic::AudioOutputManager::effectiveDeviceChanged,
                     &player, &RoMusic::PlaybackController::setAudioOutputDevice);
    QObject::connect(&audioOutputs, &RoMusic::AudioOutputManager::selectedDeviceChanged,
                     &appSettings, [&audioOutputs, &appSettings] {
        appSettings.saveAudioOutputDevice(audioOutputs.selectedDeviceId(),
                                          audioOutputs.selectedDeviceName());
    });
    player.setAudioOutputDevice(audioOutputs.effectiveDeviceId());
    player.setShuffleEnabled(appSettings.shuffleEnabled());
    player.setRepeatMode(appSettings.repeatMode());
    player.setReplayGainMode(appSettings.replayGainMode());
    player.setEqualizerSettings(appSettings.equalizerEnabled(), appSettings.equalizerPreset(),
                                appSettings.equalizerBandGains());
    player.setCrossfadeSettings(appSettings.crossfadeMode(),
                                appSettings.crossfadeDurationSeconds());
    RoMusic::LibraryController library(&player, &queue, !diagnosticsMode);
    const auto savePlaybackModes = [&player, &appSettings] {
        appSettings.savePlaybackModes(player.shuffleEnabled(), player.repeatMode());
    };
    QObject::connect(&player, &RoMusic::PlaybackController::shuffleEnabledChanged,
                     &appSettings, savePlaybackModes);
    QObject::connect(&player, &RoMusic::PlaybackController::repeatModeChanged,
                     &appSettings, savePlaybackModes);
    QObject::connect(&player, &RoMusic::PlaybackController::replayGainModeChanged,
                     &appSettings, [&player, &appSettings] {
        appSettings.saveReplayGainMode(player.replayGainMode());
    });
    QObject::connect(&player, &RoMusic::PlaybackController::equalizerChanged,
                     &appSettings, [&player, &appSettings] {
        appSettings.saveEqualizer(player.equalizerEnabled(), player.equalizerPreset(),
                                  player.equalizerBandGains());
    });
    QObject::connect(&player, &RoMusic::PlaybackController::crossfadeSettingsChanged,
                     &appSettings, [&player, &appSettings] {
        appSettings.saveCrossfade(player.crossfadeMode(),
                                  player.crossfadeDurationSeconds());
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     &library, &RoMusic::LibraryController::savePlaybackState);
    std::unique_ptr<RoMusic::MprisService> mpris;
    if(!diagnosticsMode) {
        mpris = std::make_unique<RoMusic::MprisService>(&player);
    }

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(static_cast<QObject *>(&player))},
        {QStringLiteral("queueModel"), QVariant::fromValue(static_cast<QObject *>(&queue))},
        {QStringLiteral("libraryController"), QVariant::fromValue(static_cast<QObject *>(&library))},
        {QStringLiteral("libraryModel"), QVariant::fromValue(library.model())},
        {QStringLiteral("appSettings"), QVariant::fromValue(static_cast<QObject *>(&appSettings))},
        {QStringLiteral("audioOutputs"), QVariant::fromValue(static_cast<QObject *>(&audioOutputs))},
        {QStringLiteral("initialAnimationMode"), parser.isSet(animationOption)
                                                    ? animationModeIndex : appSettings.animationMode()},
        {QStringLiteral("initialVisualQuality"), appSettings.visualQuality()},
        {QStringLiteral("initialSidebarWidth"), appSettings.sidebarWidth()},
        {QStringLiteral("initialQueueWidth"), appSettings.queueWidth()},
        {QStringLiteral("initialSidebarCollapsed"), appSettings.sidebarCollapsed()},
        {QStringLiteral("initialPage"), diagnosticsPage == QStringLiteral("library")
                                             ? QStringLiteral("library")
                                             : (diagnosticsPage == QStringLiteral("settings")
                                                    ? QStringLiteral("settings") : QStringLiteral("nowPlaying"))},
    });
    engine.loadFromModule(QStringLiteral("org.roasd.RoMusic"), QStringLiteral("Main"));
    if(engine.rootObjects().isEmpty()) {
        return 1;
    }

    if(uniqueService) {
        QObject::connect(uniqueService.get(), &KDBusService::activateRequested, &app,
                         [&engine, &player](const QStringList &arguments, const QString &workingDirectory) {
            const QList<QUrl> urls = urlsFromArguments(arguments, workingDirectory);
            if(!urls.isEmpty()) {
                player.addFiles(urls, player.queue()->count() == 0);
            }
            raiseRoot(engine);
        });
        QObject::connect(uniqueService.get(), &KDBusService::openRequested, &app,
                         [&engine, &player](const QList<QUrl> &urls) {
            player.addFiles(urls, player.queue()->count() == 0);
            raiseRoot(engine);
        });
    }
    if(mpris) {
        QObject::connect(mpris.get(), &RoMusic::MprisService::raiseRequested, &app, [&engine] { raiseRoot(engine); });
    }
    std::unique_ptr<RoMusic::KdeDesktopIntegration> desktopIntegration;
    std::unique_ptr<RoMusic::PowerEventMonitor> powerEvents;
    if(!diagnosticsMode) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        desktopIntegration = std::make_unique<RoMusic::KdeDesktopIntegration>(&player, window, &appSettings);
        QObject::connect(desktopIntegration.get(), &RoMusic::KdeDesktopIntegration::raiseRequested,
                         &app, [&engine] { raiseRoot(engine); });
        powerEvents = std::make_unique<RoMusic::PowerEventMonitor>();
        QObject::connect(powerEvents.get(), &RoMusic::PowerEventMonitor::prepareForSleep,
                         &player, &RoMusic::PlaybackController::handleSystemSleep);
        QObject::connect(powerEvents.get(), &RoMusic::PowerEventMonitor::prepareForSleep,
                         &audioOutputs, [&audioOutputs](bool sleeping) {
            if(!sleeping) {
                QTimer::singleShot(500, &audioOutputs, &RoMusic::AudioOutputManager::refresh);
            }
        });
    }

    QList<QUrl> initialUrls;
    for(const QString &path : parser.positionalArguments()) {
        const QUrl url = QUrl::fromUserInput(path, QString{}, QUrl::AssumeLocalFile);
        if(url.isLocalFile()) {
            initialUrls.append(url);
        }
    }
    if(!initialUrls.isEmpty()) {
        player.addFiles(initialUrls, true);
    }

    if(diagnosticsMode) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        if(window == nullptr) {
            return 1;
        }

        QVector<double> frameIntervalsMs;
        qint64 firstFrameNs = -1;
        qint64 previousFrameNs = -1;
        bool reportScheduled = false;
        bool reportWritten = false;
        std::function<void()> writeReport;
        writeReport = [&] {
            if(reportWritten) {
                return;
            }
            reportWritten = true;
            std::sort(frameIntervalsMs.begin(), frameIntervalsMs.end());

            bool screenshotSaved = false;
            const QString screenshotPath = parser.value(screenshotOption);
            if(!screenshotPath.isEmpty()) {
                screenshotSaved = window->grabWindow().save(screenshotPath);
            }

            const double elapsedMs = processWallClock.nsecsElapsed() / 1'000'000.0;
            const double usedCpuMs = std::max(0.0, processCpuMs() - initialCpuMs);
            const qint64 currentRssKiB = residentMemoryKiB();
            const qint64 peakRssKiB = peakResidentMemoryKiB();
            QObject *waveShader = window->findChild<QObject *>(QStringLiteral("waveShaderEffect"));
            QObject *waveSeek = window->findChild<QObject *>(QStringLiteral("waveSeek"));
            QObject *transportGroup = window->findChild<QObject *>(QStringLiteral("transportGroup"));
            QObject *playPauseBackground = window->findChild<QObject *>(QStringLiteral("playPauseBackground"));
            QObject *libraryPage = window->findChild<QObject *>(QStringLiteral("libraryPage"));
            QObject *settingsPage = window->findChild<QObject *>(QStringLiteral("settingsPage"));
            const bool waveShaderVisible = waveSeek ? waveSeek->property("shaderVisible").toBool() : false;
            const bool continuousMotionEnabled = waveSeek ? waveSeek->property("continuousMotionEnabled").toBool() : false;
            const QString animationSemantic = waveSeek ? waveSeek->property("animationSemantic").toString()
                                                       : QStringLiteral("missing");
            const QString uiContract = QStringLiteral("%1-shader-%2-continuous-%3")
                                           .arg(animationSemantic,
                                                waveShaderVisible ? QStringLiteral("true") : QStringLiteral("false"),
                                                continuousMotionEnabled ? QStringLiteral("true") : QStringLiteral("false"));
            double transportCenterOffsetPx = -1.0;
            if(transportGroup != nullptr && transportGroup->parent() != nullptr) {
                const double groupCenter = transportGroup->property("x").toDouble()
                    + transportGroup->property("width").toDouble() / 2.0;
                const double parentCenter = transportGroup->parent()->property("width").toDouble() / 2.0;
                transportCenterOffsetPx = groupCenter - parentCenter;
            }
            const bool transportCentered = qAbs(transportCenterOffsetPx) <= 0.5;
            const double playBackgroundWidth = playPauseBackground ? playPauseBackground->property("width").toDouble() : -1.0;
            const double playBackgroundHeight = playPauseBackground ? playPauseBackground->property("height").toDouble() : -1.0;
            const double playBackgroundRadius = playPauseBackground ? playPauseBackground->property("radius").toDouble() : -1.0;
            const bool playButtonCircular = playPauseBackground != nullptr
                && qAbs(playBackgroundWidth - playBackgroundHeight) <= 0.5
                && qAbs(playBackgroundRadius - playBackgroundWidth / 2.0) <= 0.5;
            const QString verifiedUiContract = QStringLiteral("%1-centered-%2-playcircle-%3")
                                                   .arg(uiContract, transportCentered ? QStringLiteral("true")
                                                                                      : QStringLiteral("false"),
                                                        playButtonCircular ? QStringLiteral("true") : QStringLiteral("false"));
            QJsonObject report{
                {QStringLiteral("status"), QStringLiteral("ok")},
                {QStringLiteral("animationMode"), animationMode},
                {QStringLiteral("uiContract"), verifiedUiContract},
                {QStringLiteral("firstFrameMs"), firstFrameNs >= 0 ? firstFrameNs / 1'000'000.0 : -1.0},
                {QStringLiteral("sampleWallMs"), elapsedMs},
                {QStringLiteral("cpuMs"), usedCpuMs},
                {QStringLiteral("cpuPercent"), elapsedMs > 0.0 ? usedCpuMs * 100.0 / elapsedMs : -1.0},
                {QStringLiteral("rssKiB"), currentRssKiB >= 0 ? currentRssKiB : peakRssKiB},
                {QStringLiteral("peakRssKiB"), peakRssKiB},
                {QStringLiteral("frameCount"), static_cast<qint64>(frameIntervalsMs.size())},
                {QStringLiteral("frameP50Ms"), percentile(frameIntervalsMs, 0.50)},
                {QStringLiteral("frameP95Ms"), percentile(frameIntervalsMs, 0.95)},
                {QStringLiteral("frameP99Ms"), percentile(frameIntervalsMs, 0.99)},
                {QStringLiteral("devicePixelRatio"), window->devicePixelRatio()},
                {QStringLiteral("windowWidth"), window->width()},
                {QStringLiteral("windowHeight"), window->height()},
                {QStringLiteral("rendererApi"), static_cast<int>(window->rendererInterface()->graphicsApi())},
                {QStringLiteral("waveShaderStatus"), waveShader ? waveShader->property("status").toInt() : -1},
                {QStringLiteral("waveShaderLog"), waveShader ? waveShader->property("log").toString() : QStringLiteral("not-found")},
                {QStringLiteral("waveWidth"), waveSeek ? waveSeek->property("width").toDouble() : -1.0},
                {QStringLiteral("waveHeight"), waveSeek ? waveSeek->property("height").toDouble() : -1.0},
                {QStringLiteral("waveShaderWidth"), waveShader ? waveShader->property("width").toDouble() : -1.0},
                {QStringLiteral("waveShaderHeight"), waveShader ? waveShader->property("height").toDouble() : -1.0},
                {QStringLiteral("waveShaderVisible"), waveShader ? waveShader->property("visible").toBool() : false},
                {QStringLiteral("waveContinuousMotionEnabled"), continuousMotionEnabled},
                {QStringLiteral("transportCenterOffsetPx"), transportCenterOffsetPx},
                {QStringLiteral("playButtonCircular"), playButtonCircular},
                {QStringLiteral("libraryPageVisible"), libraryPage && libraryPage->property("visible").toBool()},
                {QStringLiteral("settingsPageVisible"), settingsPage && settingsPage->property("visible").toBool()},
                {QStringLiteral("waveShaderOpacity"), waveShader ? waveShader->property("opacity").toDouble() : -1.0},
                {QStringLiteral("screenshotSaved"), screenshotSaved},
            };
            QTextStream(stdout) << QJsonDocument(report).toJson(QJsonDocument::Compact) << Qt::endl;
            app.quit();
        };

        QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&] {
            const qint64 nowNs = processWallClock.nsecsElapsed();
            if(firstFrameNs < 0) {
                firstFrameNs = nowNs;
            }
            if(previousFrameNs >= 0) {
                frameIntervalsMs.append((nowNs - previousFrameNs) / 1'000'000.0);
            }
            previousFrameNs = nowNs;
            if(!reportScheduled) {
                reportScheduled = true;
                QTimer::singleShot(1500, &app, writeReport);
            }
        });
        QTimer::singleShot(3500, &app, writeReport);
        return app.exec();
    }

    return app.exec();
}
