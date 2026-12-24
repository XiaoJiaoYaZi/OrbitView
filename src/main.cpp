#include "globe.h"
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("OrbitView");
    app.setFont(QFont("Microsoft YaHei UI"));
    app.setWindowIcon(QIcon(":/assets/icons/logo.svg"));
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<Globe>("Orbit", 1, 0, "Globe");
    QQmlApplicationEngine engine;
    engine.load(QUrl("qrc:/src/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    auto globe = win->findChild<Globe *>();
    auto args = app.arguments();
    int test = args.indexOf("--test");
    if (test >= 0 && test + 1 < args.size()) {
        globe->freeze(1798124400);
        globe->select(0);
        QTimer::singleShot(800, win, [=] {
            auto api = win->rendererInterface()->graphicsApi();
            qInfo() << "RHI" << api << "fleet" << globe->count();
            const auto requested = qgetenv("QSG_RHI_BACKEND");
            if ((requested == "vulkan" && api != QSGRendererInterface::Vulkan) ||
                (requested == "opengl" && api != QSGRendererInterface::OpenGL) || !globe->verifyPick()) {
                QCoreApplication::exit(2);
                return;
            }
            globe->reset();
            auto matches = globe->search("25544");
            if (matches.empty()) {
                QCoreApplication::exit(4);
                return;
            }
            globe->select(matches.first().toMap()["idx"].toInt(), false);
            QTimer::singleShot(500, win,
                               [=] { QCoreApplication::exit(win->grabWindow().save(args[test + 1]) ? 0 : 3); });
        });
    }
    return app.exec();
}
