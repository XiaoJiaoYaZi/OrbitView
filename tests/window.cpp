#include "globe.h"
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtTest>
#include <numeric>
class WindowTest : public QObject {
    Q_OBJECT
    QQuickWindow *win = nullptr;
    QQuickItem *find(QQuickItem *item, const QString &name) {
        if (item->objectName() == name)
            return item;
        for (auto child : item->childItems())
            if (auto q = find(child, name))
                return q;
        return nullptr;
    }
    void click(QString name, double fraction = .5) {
        auto item = find(win->contentItem(), name);
        QVERIFY2(item, qPrintable(name));
        QVERIFY(item->isVisible());
        auto point = item->mapToScene({item->width() * fraction, item->height() / 2}).toPoint();
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, point);
        QTest::qWait(50);
    }
  private slots:
    void panBenchmark() {
        if (!qEnvironmentVariableIsSet("ORBITVIEW_BENCH"))
            QSKIP("Set ORBITVIEW_BENCH to measure frame swaps during a continuous pan");
        qmlRegisterType<Globe>("Orbit", 1, 0, "Globe");
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(win));
        if (qEnvironmentVariableIsSet("ORBITVIEW_MAXIMIZE"))
            win->showMaximized();
        else
            win->resize(1360, 850);
        QTest::qWait(150);
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        QVERIFY(g);
        qInfo() << win->rendererInterface()->graphicsApi() << win->size() << win->devicePixelRatio();
        const int samples = qMax(30, qEnvironmentVariableIntValue("ORBITVIEW_BENCH"));
        struct Scene {
            int group, mask, zoom;
        };
        for (Scene scene : {Scene{0, 30, 1}, {0, 30, 3}, {0, 0, 1}, {0, 31, 1}, {1, 31, 1}}) {
            g->freeze(1798124400);
            g->filter(scene.group, scene.mask);
            if (scene.mask & 1)
                g->select(g->search("25544").first().toMap()["idx"].toInt(), false);
            g->magnify(scene.zoom);
            if (qEnvironmentVariableIsSet("ORBITVIEW_PLAY"))
                g->play(qMax(1, qEnvironmentVariableIntValue("ORBITVIEW_PLAY")));
            QTest::qWait(180);
            QElapsedTimer clock;
            QEventLoop loop;
            QVector<double> ms;
            int warmup = 6;
            auto connection = connect(
                win, &QQuickWindow::frameSwapped, &loop,
                [&] {
                    if (warmup-- <= 0)
                        ms.append(clock.nsecsElapsed() / 1.e6);
                    clock.restart();
                    if (ms.size() >= samples) {
                        loop.quit();
                        return;
                    }
                    g->pan(5, 0);
                },
                Qt::QueuedConnection);
            QTimer::singleShot(45000, &loop, &QEventLoop::quit);
            g->pan(5, 0);
            loop.exec();
            disconnect(connection);
            QCOMPARE(ms.size(), samples);
            std::sort(ms.begin(), ms.end());
            qInfo() << "mask" << scene.mask << "satellites" << g->filteredCount() << "zoom" << scene.zoom
                    << "ms p50/p95" << ms[samples / 2] << ms[samples * 95 / 100] << "fps"
                    << samples * 1000. / std::accumulate(ms.begin(), ms.end(), 0.);
        }
    }
    void interactions() {
        qmlRegisterType<Globe>("Orbit", 1, 0, "Globe");
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        QVERIFY(g);
        g->freeze(1798124400);
        QTest::qWait(200);
        // A moving shader must still repaint when there is no overlay node.
        click("toggle0");
        QCOMPARE(g->filteredCount(), 0);
        QVERIFY(g->detail().isEmpty());
        for (int k = 1; k <= 4; ++k)
            click("toggle" + QString::number(k));
        QCOMPARE(win->property("mask").toInt(), 0);
        const auto center = g->mapToScene(g->boundingRect().center()).toPoint();
        auto patch = [&] {
            auto image = win->grabWindow();
            auto point = center * win->devicePixelRatio();
            return image.copy(point.x() - 60, point.y() - 60, 120, 120);
        };
        const auto before = patch();
        QSignalSpy changed(g, &Globe::changed);
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(win, center + QPoint(180, 20), 20);
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, center + QPoint(180, 20));
        QTRY_VERIFY(patch() != before);
        const auto turned = patch();
        g->magnify(3);
        QTRY_VERIFY(patch() != turned);
        QCOMPARE(changed.count(), 0);
        g->reset();
        QTRY_VERIFY(patch() == before);
        for (int k = 0; k <= 4; ++k)
            click("toggle" + QString::number(k));
        QCOMPARE(win->property("mask").toInt(), 31);
        QVERIFY(g->filteredCount() > 0);
        for (int k = 1; k <= 4; k++) {
            click("layer" + QString::number(k), .3);
            QCOMPARE(g->detail()["kind"].toInt(), k);
            click("toggle" + QString::number(k));
            QTRY_VERIFY(g->detail().isEmpty());
            click("toggle" + QString::number(k));
        }
        click("layer3", .3);
        click("follow");
        QVERIFY(g->clock()["following"].toBool());
        click("timeline", .52);
        QVERIFY(g->clock()["offset"].toDouble() > 1700);
        QVERIFY(g->clock()["offset"].toDouble() < 2050);
        click("play");
        QCOMPARE(g->clock()["rate"].toInt(), 1);
        click("play");
        QCOMPARE(g->clock()["rate"].toInt(), 0);
        QTest::qWait(100);
        QVERIFY(win->grabWindow().save("comet.png"));
        click("search");
        for (auto key : {Qt::Key_1, Qt::Key_0, Qt::Key_1, Qt::Key_7, Qt::Key_7, Qt::Key_8, Qt::Key_Return})
            QTest::keyClick(win, key);
        QTRY_COMPARE(g->detail()["code"].toString(), QString("101778"));
        click("filter");
        QTest::keyClick(win, Qt::Key_Home);
        QTest::keyClick(win, Qt::Key_Down);
        QTest::keyClick(win, Qt::Key_Return);
        QTRY_COMPARE(g->filteredCount(), g->count());
        click("flybys");
        QVERIFY(win->property("flybys").toBool());
        win->resize(970, 670);
        QTest::qWait(200);
        QVERIFY(win->grabWindow().save("fleet.png"));
        // Change the atlas with more than 65535 vertices, then remove and rebuild all batches.
        for (int i = 0; i < 8; ++i) {
            g->select(i, false);
            g->pan(110, 0);
            QVERIFY(!win->grabWindow().isNull());
        }
        g->filter(0, 0);
        QVERIFY(!win->grabWindow().isNull());
        g->filter(1, 31);
        g->select(2);
        QVERIFY(!win->grabWindow().isNull());
        QVERIFY(g->verifyPick());
        win->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(win));
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(g->detail().isEmpty());
    }
};
QTEST_MAIN(WindowTest)
#include "window.moc"
