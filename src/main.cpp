// SPDX-License-Identifier: AGPL-3.0-only
#include <sailfishapp.h>
#include <QGuiApplication>
#include <QQuickView>
#include <QQmlContext>
#include <QtQml/qqml.h>
#include <QDBusConnection>
#include <QDebug>
#include "linkbridge.h"
#include "linkrouting.h"
#include <QScopedPointer>
#include <sys/stat.h>
#include <cstdio>
#include "relaunch.h"
#include "engine.h"
#include "mpris.h"
#include "player.h"
#include "audiofocus.h"
#include "sailplaybridge.h"

static int runApplication(int argc, char *argv[], bool &restart)
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.opendeezer.sailfish"));
    app->setApplicationName(QStringLiteral("OpenDeezer"));
    app->setApplicationVersion(QStringLiteral("1.1.23"));
    app->setApplicationDisplayName(QStringLiteral("DeejayFish"));
    qmlRegisterType<Player>("OpenDeezer.Diagnostics", 1, 0, "DiagnosticPlayer");

    LinkBridge links;
    QString launchUrl;
    for (const QString &argument : app->arguments().mid(1)) {
        const QUrl url = DeejayLinks::musicUrl(argument);
        if (url.isValid()) {
            launchUrl = url.toString(QUrl::FullyEncoded);
            break;
        }
        if (DeejayLinks::serviceWeb(DeejayLinks::webUrl(argument))) {
            QObject::connect(&links, &LinkBridge::browserOpened, app.data(), [&app](bool ok) {
                app->exit(ok ? 0 : 3);
            });
            return links.openBrowser(argument) ? app->exec() : 3;
        }
    }

    const QString linkService = LinkBridge::serviceName();
    const QString linkPath = LinkBridge::objectPath();
    QDBusConnection bus = QDBusConnection::sessionBus();
    const bool linkRegistered = bus.registerObject(linkPath, &links,
        QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportAdaptors)
        && bus.registerService(linkService);

    // Deliver to the already running process before constructing a second Engine.
    if (!linkRegistered && !launchUrl.isEmpty())
        return LinkBridge::forward(launchUrl) ? 0 : 3;
    if (!linkRegistered)
        qWarning("DeejayFish: could not register the link receiver");

    Engine engine;
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    const auto raiseWindow = [&view] {
        view->showFullScreen();
        view->raise();
        view->requestActivate();
    };
    engine.setRaiseHandler(raiseWindow);

    new MprisRoot(&engine);
    MprisPlayer *player = new MprisPlayer(&engine);
    const QString service = QStringLiteral("org.mpris.MediaPlayer2.harbour_deejayfish");
    bool mediaRegistered = bus.registerService(service);
    if (mediaRegistered && !bus.registerObject("/org/mpris/MediaPlayer2", &engine, QDBusConnection::ExportAdaptors)) {
        bus.unregisterService(service);
        mediaRegistered = false;
    }
    engine.setMprisAvailable(mediaRegistered);
    AudioFocus audioFocus(&engine);

    // Car screen with Sailplay (see sailplaybridge.h). Only the instance that
    // owns the application's D-Bus name exports the SDK objects. Requests that
    // arrived since the name was acquired are dispatched by the event loop,
    // after this point.
    SailplayBridge sailplay;
    if (linkRegistered && sailplay.start())
        sailplay.setEngine(&engine);
    QObject::connect(&sailplay, &SailplayBridge::lyricsChanged, player,
        [player](const QString &trackId, const QString &text) { player->setLyrics(trackId, text); });
    view->rootContext()->setContextProperty(QStringLiteral("engine"), &engine);
    view->rootContext()->setContextProperty(QStringLiteral("linkBridge"), &links);
    view->rootContext()->setContextProperty(QStringLiteral("sailplay"), &sailplay);
    view->rootContext()->setContextProperty(QStringLiteral("appDisplayName"), app->applicationDisplayName());
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), app->applicationVersion());
    QObject::connect(&links, &LinkBridge::received, view.data(), [&view, raiseWindow] {
        if (view->rootObject())
            raiseWindow();
    });
    if (!launchUrl.isEmpty())
        links.openUrl(launchUrl);
    view->setSource(SailfishApp::pathToMainQml());
    if (view->status() == QQuickView::Error)
        return 1;
    view->showFullScreen();
    const int result = app->exec();
    restart = engine.restartRequested();
    if (mediaRegistered) {
        bus.unregisterObject("/org/mpris/MediaPlayer2");
        bus.unregisterService(service);
    }
    if (linkRegistered) {
        bus.unregisterObject(linkPath);
        bus.unregisterService(linkService);
    }
    return result;
}

int main(int argc, char *argv[])
{
    umask(0077);
    // Retired generic chooser launchers must not open the music UI if a
    // stale desktop cache invokes them during an update.
    if (argc > 1) {
        const QByteArray argument(argv[1]);
        if (argument == "--route-web-link" || argument == "--route-shared-web-link")
            return 2;
    }
    bool restart = false;
    const int result = runApplication(argc, argv, restart);
    // The view, Engine (including its workers and profile lock), and Qt
    // application have all been destroyed before replacing this process image.
    if (restart) {
        DeejayFishLifecycle::replaceImage("/usr/bin/harbour-deejayfish");
        // If this platform disallows re-exec, exit safely; the saved selection
        // (or signed-out state) is recovered by opening the normal launcher.
        std::fputs("DeejayFish: automatic relaunch unavailable; reopen from the launcher.\n",stderr);
        return 1;
    }
    return result;
}
