// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/PlaybackController.h"
#include "integrations/MprisService.h"
#include "library/QueueModel.h"

#include <KDBusService>

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>
#include <QVariant>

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

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Ro-Music"));
    app.setApplicationDisplayName(QStringLiteral("Ro-Music"));
    app.setApplicationVersion(QStringLiteral("0.0.1-prototype"));
    app.setOrganizationName(QStringLiteral("Ro-ASD"));
    app.setOrganizationDomain(QStringLiteral("roasd.org"));
    app.setDesktopFileName(QStringLiteral("org.roasd.RoMusic"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("KDE Plasma için local-first müzik oynatıcı prototipi"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Çalınacak yerel ses dosyaları"), QStringLiteral("[files...]"));
    parser.process(app);

    KDBusService uniqueService(KDBusService::Unique);
    RoMusic::QueueModel queue;
    RoMusic::PlaybackController player(&queue);
    RoMusic::MprisService mpris(&player);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(static_cast<QObject *>(&player))},
        {QStringLiteral("queueModel"), QVariant::fromValue(static_cast<QObject *>(&queue))},
    });
    engine.loadFromModule(QStringLiteral("org.roasd.RoMusic"), QStringLiteral("Main"));
    if(engine.rootObjects().isEmpty()) {
        return 1;
    }

    QObject::connect(&uniqueService, &KDBusService::activateRequested, &app,
                     [&engine, &player](const QStringList &arguments, const QString &workingDirectory) {
        const QList<QUrl> urls = urlsFromArguments(arguments, workingDirectory);
        if(!urls.isEmpty()) {
            player.addFiles(urls, player.queue()->count() == 0);
        }
        raiseRoot(engine);
    });
    QObject::connect(&uniqueService, &KDBusService::openRequested, &app,
                     [&engine, &player](const QList<QUrl> &urls) {
        player.addFiles(urls, player.queue()->count() == 0);
        raiseRoot(engine);
    });
    QObject::connect(&mpris, &RoMusic::MprisService::raiseRequested, &app, [&engine] { raiseRoot(engine); });

    const QList<QUrl> initialUrls = urlsFromArguments(app.arguments());
    if(!initialUrls.isEmpty()) {
        player.addFiles(initialUrls, true);
    }

    return app.exec();
}
