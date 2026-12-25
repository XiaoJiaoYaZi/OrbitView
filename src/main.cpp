#include "globe.h"
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#if defined(Q_OS_IOS) || defined(Q_OS_MACOS)
void installAppleGlass(QQuickWindow *, Globe *);
#endif
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("OrbitView");
#ifdef Q_OS_WIN
    app.setFont(QFont("Microsoft YaHei UI"));
#endif
    app.setWindowIcon(QIcon(":/assets/icons/logo.svg"));
    QQuickStyle::setStyle("Basic");
    if (!configureMapNative())
        return 5;
    registerOrbitTypes();
    auto run = [&] {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        if (engine.rootObjects().isEmpty())
            return 1;
        auto win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        auto globe = win->findChild<Globe *>();
        auto args = app.arguments();
        int test = args.indexOf("--test");
#if defined(Q_OS_IOS) || defined(Q_OS_MACOS)
        if (test < 0)
            installAppleGlass(win, globe);
#endif
        if (test >= 0 && test + 1 < args.size()) {
            globe->freeze(1798124400);
            bool starlink = args.contains("--starlink");
            if (starlink && (win->property("mask").toInt() != 32 ||
                             globe->filteredCount() != globe->starlinkCount() || !globe->starlinkCount()))
                return 7;
            globe->select(starlink ? globe->starlinkAt(0)["idx"].toInt() : 0);
            auto ready = new QTimer(win);
            QTimer::singleShot(20000, win, [] { QCoreApplication::exit(6); });
            QObject::connect(ready, &QTimer::timeout, win, [=] {
                auto api = win->rendererInterface()->graphicsApi();
                auto map = globe->earthMap();
                if (!map || !map->isLoaded() || map->renderedFrames() == 0)
                    return;
                ready->stop();
                qInfo() << "MapNative frames" << map->renderedFrames() << "RHI" << api << "fleet" << globe->count()
                        << "starlink" << globe->starlinkCount();
                const auto requested = qgetenv("QSG_RHI_BACKEND");
                if ((requested == "d3d11" && api != QSGRendererInterface::Direct3D11) ||
                    (requested == "vulkan" && api != QSGRendererInterface::Vulkan) ||
                    (requested == "opengl" && api != QSGRendererInterface::OpenGL) || !globe->verifyPick()) {
                    QCoreApplication::exit(2);
                    return;
                }
                if (starlink) {
                    QCoreApplication::exit(win->grabWindow().save(args[test + 1]) ? 0 : 3);
                    return;
                }
                globe->reset();
                auto matches = globe->search("25544");
                if (matches.empty()) {
                    QCoreApplication::exit(4);
                    return;
                }
                globe->select(matches.first().toMap()["idx"].toInt(), false);
                QTimer::singleShot(
                    500, win, [=] { QCoreApplication::exit(win->grabWindow().save(args[test + 1]) ? 0 : 3); });
            });
            ready->start(100);
        }
        return app.exec();
    };
    const int result = run();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return result;
}
