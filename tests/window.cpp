#include "globe.h"
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>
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
    void wheel(QPoint point, int delta) {
        QWheelEvent event(point, win->mapToGlobal(point), {}, QPoint(0, delta), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(win, &event);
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
    void initTestCase() {
        QVERIFY(configureMapNative());
        registerOrbitTypes();
    }
    void panBenchmark() {
        if (!qEnvironmentVariableIsSet("ORBITVIEW_BENCH"))
            QSKIP("Set ORBITVIEW_BENCH to measure frame swaps during a continuous pan");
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
        QVERIFY(g->earthMap());
        QTRY_VERIFY_WITH_TIMEOUT(g->earthMap()->isLoaded() && g->earthMap()->renderedFrames() > 0, 15000);
        qInfo() << win->rendererInterface()->graphicsApi() << win->size() << win->devicePixelRatio();
        if (qEnvironmentVariableIsSet("ORBITVIEW_TRAIL_DAYS"))
            g->setTrailDays(qEnvironmentVariableIntValue("ORBITVIEW_TRAIL_DAYS"));
        qInfo() << "trail days each side" << g->trailDays();
        const int samples = qMax(30, qEnvironmentVariableIntValue("ORBITVIEW_BENCH"));
        struct Scene {
            int group, mask, zoom;
        };
        for (Scene scene : {Scene{0, 30, 1}, {0, 30, 3}, {0, 0, 1}, {0, 31, 1}, {0, 32, 1}, {1, 63, 1}}) {
            g->freeze(1798124400);
            g->filter(scene.group ? sky::allCategories : sky::featured, scene.mask);
            if (scene.mask & 1)
                g->select(g->search("25544").first().toMap()["idx"].toInt(), false);
            g->frameView(scene.mask != 32 && scene.group != 1);
            g->magnify(scene.zoom);
            if (qEnvironmentVariableIsSet("ORBITVIEW_PLAY"))
                g->play(qMax(1, qEnvironmentVariableIntValue("ORBITVIEW_PLAY")));
            QTest::qWait(180);
            const int startFrames = g->earthMap()->renderedFrames();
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
            const int frames = g->earthMap()->renderedFrames() - startFrames;
            QVERIFY(frames > samples * 0.8);
            qInfo() << "mapFrames" << frames << "mask" << scene.mask << "satellites" << g->filteredCount()
                    << "zoom" << scene.zoom << "ms p50/p95" << ms[samples / 2] << ms[samples * 95 / 100] << "fps"
                    << samples * 1000. / std::accumulate(ms.begin(), ms.end(), 0.);
        }
    }
    void categories() {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        win->resize(1360, 850);
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        QVERIFY(g && g->earthMap());
        QTRY_VERIFY_WITH_TIMEOUT(g->earthMap()->renderedFrames() > 0, 15000);
        g->freeze(1798124400);
        const auto items = g->categories();
        auto count = [&](sky::Category id) { return items[id].toMap()["count"].toInt(); };
        const int initial = g->filteredCount();
        auto capture = [&](QString name) {
            QTest::qWait(220);
            QVERIFY(win->grabWindow().save(name + ".png"));
        };
        capture("layers");
#ifdef Q_OS_DARWIN
        click("privacyPolicy");
        auto policyVisible = [&] {
            for (auto *item : win->findChildren<QQuickItem *>())
                if (item->isVisible() && item->property("text").toString() == "OrbitView 隐私政策")
                    return true;
            return false;
        };
        QTRY_VERIFY(policyVisible());
        capture("privacy");
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(!policyVisible());
#endif
        click("layer0", .3);
        QVERIFY(g->detail().isEmpty());
        capture("categories");
        click("clearCategories");
        QCOMPARE(g->filteredCount(), 0);
        click("section导航" + QString::number(sky::Beidou));
        QCOMPARE(win->property("activeBits").toInt(), sky::navigation);
        click("section导航" + QString::number(sky::Beidou));
        QCOMPARE(g->filteredCount(), 0);
        click("toggle北斗");
        click("toggleGPS");
        const int nav = count(sky::Beidou) + count(sky::GPS);
        QCOMPARE(g->filteredCount(), nav);
        click("browse北斗");
        QCOMPARE(find(win->contentItem(), "categoryMembers")->property("count").toInt(), count(sky::Beidou));
        click("onlyCategory");
        QCOMPARE(g->filteredCount(), count(sky::Beidou));
        click("member0");
        QTRY_VERIFY(!g->moving());
        QCOMPARE(g->detail()["group"].toString(), QString("北斗"));
        click("showCatalog");
        capture("beidou");
        click("currentSwitch");
        QVERIFY(g->detail().isEmpty());
        click("backCategories");
        click("featuredCategories");
        QCOMPARE(g->filteredCount(), initial);
        click("backCategories");
        click("toggle5");
        click("layer0", .3);
        click("clearCategories");
        QCOMPARE(g->filteredCount(), g->starlinkCount());
        click("toggle空间站");
        QCOMPARE(g->filteredCount(), g->starlinkCount() + count(sky::Station));
        click("browse空间站");
        click("onlyCategory");
        QCOMPARE(g->filteredCount(), count(sky::Station));
        click("backCategories");
        win->resize(507, 768);
        QTRY_VERIFY(!win->property("catalogShown").toBool());
        click("showCatalog");
        auto scroll = find(win->contentItem(), "categoryList");
        QVERIFY(scroll && scroll->isVisible());
        auto viewport = scroll->mapRectToScene(scroll->boundingRect());
        auto link = find(win->contentItem(), "toggle千帆");
        QVERIFY(link);
        for (int i = 0; i < 15 && !viewport.contains(link->mapRectToScene(link->boundingRect())); ++i) {
            wheel(viewport.center().toPoint(), -120);
            QTest::qWait(140);
        }
        QTest::qWait(300);
        QVERIFY(scroll->property("contentY").toReal() > 0);
        QVERIFY(viewport.contains(link->mapRectToScene(link->boundingRect())));
        click("toggle千帆");
        QCOMPARE(g->filteredCount(), count(sky::Station) + count(sky::Qianfan));
        capture("communications");
        click("browse千帆");
        click("member0");
        QTRY_VERIFY(!g->moving());
        QCOMPARE(g->detail()["group"].toString(), QString("千帆"));
        click("showCatalog");
        win->requestActivate();
        QTRY_VERIFY(win->isActive());
        click("search");
        QTRY_VERIFY(find(win->contentItem(), "search")->hasActiveFocus());
        for (auto key : {Qt::Key_G, Qt::Key_P, Qt::Key_S, Qt::Key_Return})
            QTest::keyClick(win, key);
        QTRY_COMPARE(g->detail()["group"].toString(), QString("GPS"));
        QCOMPARE(g->filteredCount(), count(sky::Station) + count(sky::Qianfan) + count(sky::GPS));
    }
    void adaptive() {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        QVERIFY(g && g->earthMap());
        QTRY_VERIFY_WITH_TIMEOUT(g->earthMap()->renderedFrames() > 0, 15000);
        g->freeze(1798124400);
        auto rect = [&](QString id) {
            auto item = find(win->contentItem(), id);
            return item && item->isVisible() ? item->mapRectToScene(item->boundingRect()) : QRectF();
        };
        for (auto size : {QSize(1360, 850), QSize(1180, 820), QSize(834, 1194), QSize(660, 800), QSize(507, 768),
                          QSize(360, 580)}) {
#ifdef Q_OS_MACOS
            // AppKit constrains a decorated window to the available display.
            const auto available = win->screen()->availableGeometry().size();
            size = size.boundedTo(available - QSize(0, win->frameMargins().top()));
#endif
            win->resize(size);
            QTRY_COMPARE(win->size(), size);
            QTest::qWait(300);
            const auto bounds = QRectF(QPointF(), size);
            const auto modes = rect("viewModes"), dock = rect("timeDock"), sidebar = rect("catalogPanel");
            QVERIFY(bounds.contains(modes) && bounds.contains(dock));
            QCOMPARE(!sidebar.isEmpty(), size.width() >= 1080);
            QVERIFY(!sidebar.intersects(dock) && !sidebar.intersects(modes));
            QVERIFY(!rect("openCatalog").intersects(modes) && !rect("showLegend").intersects(modes));
            QVERIFY(!rect("cameraTools").intersects(dock));
            const auto frame = win->grabWindow();
            QVERIFY(frame.save(QString("layout-%1.png").arg(size.width())));
            // After a compact catalog open/close the glass can still be present
            // even if the foreground texture failed to come back. Check both icons.
            for (auto name : {"overview", "closeup"}) {
                const auto button = rect(name);
                const auto center = QPointF(button.center().x(), button.top() + 14);
                const auto dpr = win->devicePixelRatio();
                const auto icon = frame.copy(QRectF((center - QPointF(10, 10)) * dpr, QSizeF(20, 20) * dpr).toRect());
                int lit = 0;
                for (int y = 0; y < icon.height(); ++y)
                    for (int x = 0; x < icon.width(); ++x)
                        lit += qBlue(icon.pixel(x, y)) > 200;
                QVERIFY2(lit > icon.width() * icon.height() / 10, name);
            }
            if (size.width() >= 1080)
                continue;
            if (size.width() < 660) {
                click("showLegend");
                QVERIFY(bounds.contains(rect("legendPanel")));
                QVERIFY(rect("legendPanel").contains(rect("cameraButtons")));
                QVERIFY(!rect("legendPanel").intersects(dock));
                click("showLegend");
            }
            click("showCatalog");
            QVERIFY(bounds.contains(rect("catalogPanel")));
            click("search");
            for (auto key : {Qt::Key_2, Qt::Key_5, Qt::Key_5, Qt::Key_4, Qt::Key_4, Qt::Key_Return})
                QTest::keyClick(win, key);
            QTRY_COMPARE(g->detail()["code"].toString(), QString("25544"));
            QTRY_VERIFY(!g->moving());
            QVERIFY(rect("catalogPanel").isEmpty());
            QVERIFY(bounds.contains(rect("satelliteCard")));
            QVERIFY(!rect("satelliteCard").intersects(dock));
            QVERIFY(win->grabWindow().save(QString("detail-%1.png").arg(size.width())));
            click("moreFacts");
            QVERIFY(bounds.contains(rect("satelliteFacts")));
            QVERIFY(!rect("satelliteCard").intersects(modes));
            g->select(-1);
            g->reset();
        }
        win->resize(834, 1194);
        QTest::qWait(150);
        auto device = QTest::createTouchDevice();
        auto gesture = QTest::touchEvent(win, device, false);
        const auto before = g->viewZoom();
        gesture.press(0, {360, 550}, win).press(1, {460, 550}, win).commit();
        for (int i = 1; i <= 6; ++i) {
            gesture.move(0, {360 - i * 14, 550}, win).move(1, {460 + i * 14, 550}, win).commit();
            QTest::qWait(20);
        }
        gesture.release(0, {276, 550}, win).release(1, {544, 550}, win).commit();
        QTRY_VERIFY(g->viewZoom() > before * 1.25);
        QVERIFY(g->detail().isEmpty());
    }
    void liquidControls() {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        win->resize(1360, 850);
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        auto toggle = find(win->contentItem(), "toggle2");
        auto line = find(win->contentItem(), "timeline");
        auto play = find(win->contentItem(), "play");
        QVERIFY(g && toggle && line && play);
        g->freeze(1798124400);
        auto point = [](QQuickItem *item, double fraction) {
            return item->mapToScene({fraction * item->width(), item->height() / 2}).toPoint();
        };
        // A vertical list row also has its own action. A horizontal switch drag
        // must toggle only the requested layer and never activate its row.
        const int initial = win->property("mask").toInt();
        auto knob = find(toggle, "thumbLens");
        QVERIFY(knob && toggle->property("checked").toBool());
        const auto restWidth = knob->property("thumbWidth").toReal();
        const auto restHeight = knob->property("thumbHeight").toReal();
        QVERIFY(restWidth > restHeight && restHeight < knob->height());
        QTest::mousePress(win, Qt::LeftButton, {}, point(toggle, .7));
        QTRY_COMPARE(knob->property("pressure").toReal(), 1.0);
        QVERIFY(knob->property("thumbWidth").toReal() > restWidth * 1.5);
        QVERIFY(knob->property("thumbHeight").toReal() > restHeight * 1.5);
        // Reverse twice without releasing. Each rail color must catch up
        // with the preview, but none of the previews may change the model.
        for (bool right : {false, true, false}) {
            for (double f : {.55, .4, .25, .12})
                QTest::mouseMove(win, point(toggle, right ? 1 - f : f), 10);
            QTRY_COMPARE(knob->property("travel").toReal(), right ? 1.0 : 0.0);
            QTRY_COMPARE(knob->property("fill").toReal(), right ? 1.0 : 0.0);
            QCOMPARE(knob->property("pressure").toReal(), 1.0);
            QCOMPARE(win->property("mask").toInt(), initial);
        }
        QTest::mouseRelease(win, Qt::LeftButton, {}, point(toggle, .12));
        QTRY_COMPARE(win->property("mask").toInt(), initial ^ 4);
        QTRY_COMPARE(knob->property("pressure").toReal(), 0.0);
        QCOMPARE(knob->property("thumbWidth").toReal(), restWidth);
        QCOMPARE(knob->property("thumbHeight").toReal(), restHeight);
        QVERIFY(g->detail().isEmpty());
        click("toggle2");
        QCOMPARE(win->property("mask").toInt(), initial);

        auto button = play->property("background").value<QQuickItem *>();
        auto thumb = find(line, "timeThumb");
        QVERIFY(button && thumb);
        auto lens = find(thumb, "thumbLens");
        QVERIFY(lens);
        QTest::mouseMove(win, point(play, .5));
        QTRY_COMPARE(button->property("glint").toReal(), 1.0);
        const auto restingSize = lens->size();
        QTest::mouseMove(win, point(thumb, .5));
        QTRY_COMPARE(lens->property("glint").toReal(), 1.0);
        QTest::mousePress(win, Qt::LeftButton, {}, point(thumb, .5));
        QTRY_COMPARE(lens->property("pressure").toReal(), 1.0);
        QVERIFY(lens->width() > restingSize.width() * 1.3);
        QVERIFY(lens->height() > restingSize.height() * 1.3);
        for (double f : {.25, .75, .5}) {
            QTest::mouseMove(win, point(line, f), 15);
            QTRY_VERIFY(qAbs(g->clock()["offset"].toDouble() - f * 3600) < 150);
            const auto cap = point(thumb, .5);
            QVERIFY(qAbs(cap.x() - point(line, f).x()) < 3);
            // Sample the actual rendered strip, not the QML geometry. Its
            // round tip must stop at the handle even away from the midpoint.
            const auto image = win->grabWindow();
            auto filled = [&](int dx) {
                auto color = image.pixelColor((cap + QPoint(dx, 0)) * win->devicePixelRatio());
                return color.green() > 200 && color.green() - color.red() > 55;
            };
            QVERIFY(filled(-3));
            QVERIFY(!filled(3));
        }
        QTest::mouseRelease(win, Qt::LeftButton, {}, point(line, .5));
        QTRY_COMPARE(lens->property("pressure").toReal(), 0.0);
        QTest::mouseMove(win, point(line, .5) - QPoint(0, 70));
        QTRY_COMPARE(lens->size(), restingSize);
        QTRY_COMPARE(button->property("glint").toReal(), 0.0);
        QCOMPARE(g->clock()["rate"].toInt(), 0);
    }
    void dragModes() {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        auto modes = find(win->contentItem(), "viewModes");
        QVERIFY(g && modes && modes->isVisible());
        g->freeze(1798124400);
        QVERIFY(g->overview());
        auto from = modes->mapToScene({modes->width() * .25, modes->height() / 2}).toPoint();
        auto to = modes->mapToScene({modes->width() * .75, modes->height() / 2}).toPoint();
        // Sample clear glass beside each icon, not its opaque artwork. The light
        // should follow the pointer across both segments without moving the camera.
        const auto outside = from + QPoint(0, 80);
        const auto left = from - QPoint(23, 0);
        const auto right = to + QPoint(23, 0);
        auto brightness = [&](QPoint pos) {
            const auto image = win->grabWindow();
            const auto center = pos * win->devicePixelRatio();
            int sum = 0;
            for (int y = -2; y <= 2; ++y)
                for (int x = -2; x <= 2; ++x)
                    sum += qGray(image.pixel(center + QPoint(x, y)));
            return sum / 25;
        };
        QTest::mouseMove(win, outside);
        QTest::qWait(250);
        const int idleLeft = brightness(left), idleRight = brightness(right);
        QTest::mouseMove(win, left);
        QTRY_VERIFY(brightness(left) > idleLeft + 12);
        QTest::mouseMove(win, right);
        QTRY_VERIFY(brightness(right) > idleRight + 12);
        QTRY_VERIFY(brightness(left) < idleLeft + 6);
        QTest::mouseMove(win, outside);
        QTRY_VERIFY(brightness(right) < idleRight + 6);
        QVERIFY(g->overview() && !g->moving());

        auto overview = find(modes, "overview");
        auto lens = find(modes, "viewLens");
        QVERIFY(overview && overview->parentItem() && lens);
        const auto lag = [&] { return lens->property("lag").toReal(); };
        const auto slide = [&] { return overview->parentItem()->property("slide").toReal(); };
        // Scrub both ways in one grab, then stop short of the destination.
        // Only release commits a view; the lens must settle from either side.
        for (bool wide : {false, true}) {
            QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, from);
            QTRY_COMPARE(lens->property("pressure").toReal(), 1.0);
            for (int i : {1, 2, 4, 6, 8, 6, 4, 2, 0, 3, 4, 5, 6}) {
                QTest::mouseMove(win, from + (to - from) * (i / 8.), 10);
                if (i == 4)
                    QVERIFY(qAbs(slide() - .5) < .04);
                if (i == 8 || i == 0) {
                    // Pause at each end, with the pointer still down. The tail
                    // must reverse with the gesture and relax without release.
                    const bool movingRight = (i == 8) != wide;
                    QVERIFY(movingRight ? lag() > 0 : lag() < 0);
                    QVERIFY(qAbs(lag()) <= 12.0);
                    QTRY_COMPARE(lag(), 0.0);
                }
                QVERIFY(!g->moving());
                QCOMPARE(g->overview(), !wide);
            }
            QVERIFY(qAbs(slide() - (wide ? .25 : .75)) < .04);
            QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, from + (to - from) * .75);
            QTRY_COMPARE(slide(), wide ? 0.0 : 1.0);
            QTRY_COMPARE(lens->property("pressure").toReal(), 0.0);
            QCOMPARE(lag(), 0.0);
            QTRY_COMPARE(g->overview(), wide);
            QTRY_VERIFY(!g->moving());
            std::swap(from, to);
        }
    }
    void interactions() {
        QQmlApplicationEngine engine;
        engine.load(QUrl("qrc:/src/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(win));
        auto g = win->findChild<Globe *>();
        QVERIFY(g);
        QVERIFY(g->earthMap());
        QTRY_VERIFY_WITH_TIMEOUT(g->earthMap()->isLoaded() && g->earthMap()->renderedFrames() > 0, 15000);
        g->freeze(1798124400);
        QTest::qWait(200);
        const double shortEdge = g->frameSize();
        QTRY_VERIFY(!g->moving());
        QVERIFY(g->overview());
        QVERIFY(g->trails());
        const auto mapArea = g->mapRectToScene(g->boundingRect()).toRect();
        // Exclude the sidebar and its animated glass from the sky comparison.
        auto skyPatch = [&] {
            const auto dpr = win->devicePixelRatio();
            return win->grabWindow().copy(QRect((mapArea.topLeft() + QPoint(355, 120)) * dpr,
                                                QSize(mapArea.width() - 435, mapArea.height() - 210) * dpr));
        };
        if (qEnvironmentVariableIsSet("ORBITVIEW_CAPTURE_FLIGHT")) {
            QVERIFY(QDir().mkpath("flight"));
            // Drive the real camera in fixed increments for a reproducible 30 fps clip.
            auto driver = win->findChild<QObject *>("cameraFrames");
            QVERIFY(driver);
            driver->setProperty("running", false);
            win->setProperty("mask", 63);
            g->filter(sky::featured, 63);
            g->flyTo(g->search("66113").first().toMap()["idx"].toInt());
            for (int i = 0; i < 139; ++i) {
                if (i == 47)
                    g->smoothZoom(1.55);
                if (i == 72)
                    g->flyTo(g->search("25544").first().toMap()["idx"].toInt());
                driver->setProperty("running", false);
                g->advance(1. / 30);
                QVERIFY(win->grabWindow().save(QString("flight/%1.png").arg(i, 3, 10, QChar('0'))));
            }
            return;
        }
        if (qEnvironmentVariableIsSet("ORBITVIEW_CAPTURE_PAN")) {
            g->select(-1);
            QVERIFY(QDir().mkpath("turn"));
            QTest::mouseMove(win, mapArea.center());
            for (int i = 0; i < 120; ++i) {
                if (i)
                    g->pan(3. / .26, 0);
                QTest::qWait(24);
                const auto dpr = win->devicePixelRatio();
                const auto image = win->grabWindow().copy(QRect(mapArea.topLeft() * dpr, mapArea.size() * dpr));
                QVERIFY(image.save(QString("turn/%1.png").arg(i, 3, 10, QChar('0'))));
            }
            return;
        }
        QVERIFY(g->detail().isEmpty());
        QVERIFY(win->grabWindow().save("glass.png"));
        g->select(g->search("25544").first().toMap()["idx"].toInt(), false);
        QTest::qWait(150);
        click("moreFacts");
        QVERIFY(find(win->contentItem(), "satelliteFacts")->isVisible());
        QVERIFY(win->grabWindow().save("station.png"));
        auto facts = find(win->contentItem(), "satelliteFacts");
        wheel(facts->mapToScene(facts->boundingRect().center()).toPoint(), -480);
        QTRY_VERIFY(facts->property("contentY").toReal() > 0);
        QCOMPARE(g->viewZoom(), 1.);
        click("moreFacts");
        click("focusTarget");
        QVERIFY(g->moving());
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, mapArea.center());
        QVERIFY(!g->moving());
        QTest::mouseMove(win, mapArea.center() + QPoint(24, 0), 15);
        QTest::qWait(100);
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, mapArea.center() + QPoint(24, 0));
        QVERIFY(!g->moving());
        g->reset();
        click("moreFacts");
        const auto paths = skyPatch();
        QCOMPARE(g->trailDays(), 180);
        for (int days : {365, 60, 180}) {
            click("trailDays");
            QCOMPARE(g->trailDays(), days);
            if (days == 365)
                QVERIFY(win->grabWindow().save("year.png"));
            QTest::mouseMove(win, mapArea.center());
            QTRY_COMPARE(paths == skyPatch(), days == 180);
        }
        click("trails");
        QVERIFY(!g->trails());
        QVERIFY(paths != skyPatch());
        click("trails");
        QVERIFY(g->trails());
        QTest::mouseMove(win, mapArea.center());
        QTRY_VERIFY(paths == skyPatch());
        // Side-on framing preserves the full compressed distance. Panning toward the
        // body must shorten it, and the Earth must hide it on the opposite side.
        const auto catalog = sky::bodies();
        for (auto kind : {sky::Comet, sky::Asteroid})
            QCOMPARE(std::count_if(catalog.begin(), catalog.end(), [&](const auto &b) { return b.kind == kind; }),
                     24);
        for (int index = 0; index < int(catalog.size()); ++index) {
            const auto p = catalog[index].at(1798124400);
            g->select(index);
            if (catalog[index].id == "C/2026 A2") {
                QTest::qWait(100);
                QVERIFY(win->grabWindow().save("long-comet.png"));
            }
            QVERIFY(!win->grabWindow().isNull());
            QVERIFY(std::abs(g->selectedRadius() - g->distanceScale(p.km) * shortEdge) < .1);
        }
        for (int index : {0, 1}) {
            g->select(index);
            const auto p = catalog[index].at(1798124400);
            QTest::qWait(70);
            const auto frame = win->grabWindow();
            QVERIFY(frame.save(index == 0 ? "sun.png" : "moon.png"));
            const auto pos =
                g->mapToScene(g->screenCenter() +
                              QPointF(cos(p.lat() * sky::rad), -sin(p.lat() * sky::rad)) * g->selectedRadius());
            const auto dpr = win->devicePixelRatio();
            auto luminance = [&](int dx) { return qGray(frame.pixel(((pos + QPointF(dx, 0)) * dpr).toPoint())); };
            if (index == 1)
                QVERIFY(luminance(-9) > luminance(9) + 40);
            else
                QVERIFY(luminance(0) > luminance(21) + 10);
            g->pan(-90 / .26, p.lat() / .26);
            QTRY_VERIFY(g->selectedRadius() >= 0 && g->selectedRadius() < .1);
            g->pan(180 / .26, -2 * p.lat() / .26);
            QTRY_VERIFY(g->selectedRadius() < 0);
        }
        g->select(1);
        g->pan(105, 95);
        g->magnify(1.6);
        QTest::qWait(120);
        QVERIFY(win->grabWindow().save("moon-turned.png"));
        g->reset();
        g->select(-1);
        click("closeup");
        QVERIFY(g->moving());
        QTRY_VERIFY(g->viewZoom() > 1 && g->viewZoom() < 6.5);
        QTRY_VERIFY(!g->moving());
        QVERIFY(!g->overview());
        QCOMPARE(g->radiusScale(), .302);
        click("overview");
        QTRY_VERIFY(!g->moving());
        QVERIFY(g->overview());
        // With the target layers off, both the Earth and the background must repaint.
        click("toggle0");
        QCOMPARE(g->filteredCount(), 0);
        QVERIFY(g->detail().isEmpty());
        for (int k = 1; k <= 4; ++k)
            click("toggle" + QString::number(k));
        QCOMPARE(win->property("mask").toInt(), 0);
        click("collapseCatalog");
        const auto center = g->mapToScene(g->screenCenter()).toPoint();
        auto patch = [&] {
            auto image = win->grabWindow();
            auto point = center * win->devicePixelRatio();
            return image.copy(point.x() - 60, point.y() - 60, 120, 120);
        };
        const auto before = patch();
        auto starPatch = [&] {
            const auto dpr = win->devicePixelRatio();
            return win->grabWindow().copy(
                QRect((mapArea.topLeft() + QPoint(40, 200)) * dpr, QSize(150, 150) * dpr));
        };
        const auto stars = starPatch();
        QVERIFY(win->grabWindow().save("galaxy.png"));
        // A diffuse background must remain visible with every object layer disabled.
        // Check the bright band and dark sky at the same frozen time, away from the globe.
        auto brightness = [&](double x, double y) {
            const auto image = win->grabWindow();
            const auto point =
                (mapArea.topLeft() + QPointF(x * mapArea.width(), y * mapArea.height())) * win->devicePixelRatio();
            int total = 0;
            const int half = qRound(20 * win->devicePixelRatio());
            for (int i = -half; i < half; ++i)
                for (int j = -half; j < half; ++j)
                    total += qGray(image.pixel(point.toPoint() + QPoint(i, j)));
            return total / (4 * half * half);
        };
        QVERIFY(brightness(.22, .68) > brightness(.22, .22) + 15);
        QSignalSpy changed(g, &Globe::changed);
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(win, center + QPoint(180, 20), 20);
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, center + QPoint(180, 20));
        QTRY_VERIFY(patch() != before);
        QVERIFY(stars != starPatch());
        QVERIFY(g->moving());
        const auto released = patch();
        QTest::qWait(90);
        QVERIFY(released != patch());
        QTRY_VERIFY(!g->moving());
        wheel(center, 120);
        wheel(center, 120);
        QVERIFY(g->moving());
        QTRY_VERIFY(g->viewZoom() > 1 && g->viewZoom() < 1.12 * 1.12);
        QTRY_VERIFY(!g->moving());
        QCOMPARE(g->viewZoom(), 1.12 * 1.12);
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(win, center + QPoint(60, 5), 15);
        QTest::qWait(130);
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, center + QPoint(60, 5));
        QVERIFY(!g->moving());
        const auto turned = patch();
        g->magnify(3);
        QTRY_VERIFY(patch() != turned);
        QCOMPARE(changed.count(), 0);
        g->reset();
        QTRY_VERIFY(patch() == before);
        QTRY_VERIFY(starPatch() == stars);
        click("showCatalog");
        for (int k = 0; k <= 4; ++k)
            click("toggle" + QString::number(k));
        QCOMPARE(win->property("mask").toInt(), 31);
        QVERIFY(g->filteredCount() > 0);
        const int basic = g->filteredCount();
        QVERIFY(g->starlinkCount() > 10000);
        click("layer5", .3);
        QCOMPARE(g->detail()["kind"].toInt(), 5);
        QCOMPARE(g->filteredCount(), basic + g->starlinkCount());
        QCOMPARE(find(win->contentItem(), "objects")->property("count").toInt(), g->starlinkCount());
        click("showCatalog");
        click("link1");
        QCOMPARE(g->detail()["code"], g->starlinkAt(1)["code"]);
        click("showCatalog");
        click("toggle5");
        QCOMPARE(g->filteredCount(), basic);
        QVERIFY(g->detail().isEmpty());
        click("overview");
        click("soloStarlink");
        QCOMPARE(win->property("mask").toInt(), 32);
        QCOMPARE(g->filteredCount(), g->starlinkCount());
        QTRY_VERIFY(!g->moving());
        QVERIFY(!g->overview());
        click("link0");
        QTRY_VERIFY(!g->moving());
        click("showCatalog");
        click("search");
        for (auto key : {Qt::Key_6, Qt::Key_6, Qt::Key_1, Qt::Key_1, Qt::Key_3, Qt::Key_Return})
            QTest::keyClick(win, key);
        QTRY_COMPARE(g->detail()["code"].toString(), QString("66113"));
        QVERIFY(g->moving());
        QTRY_VERIFY(!g->moving());
        QTest::qWait(220);
        QVERIFY(g->selectedRadius() < .5 && g->selectedRadius() >= 0);
        QVERIFY(win->grabWindow().save("starlink.png"));
        // Ensure there is something to scroll even if all rows fit at the current DPI.
        const QSize previousSize = win->size();
        win->resize(win->width(), win->minimumHeight());
        QTRY_VERIFY(facts->property("contentHeight").toDouble() > facts->height());
        for (int i = 0; i < 12 && !facts->property("atYEnd").toBool(); ++i) {
            wheel(facts->mapToScene(facts->boundingRect().center()).toPoint(), -120);
            QTest::qWait(105);
        }
        qInfo() << "launch panel scroll" << facts->property("contentY") << facts->height()
                << facts->property("contentHeight") << facts->isVisible();
        QTRY_VERIFY_WITH_TIMEOUT(facts->property("atYEnd").toBool(), 1500);
        QVERIFY(facts->property("contentY").toDouble() > 0);
        QCOMPARE(g->viewZoom(), 6.5);
        QVERIFY(win->grabWindow().save("launch.png"));
        win->resize(previousSize);
        QTRY_COMPARE(g->frameSize(), shortEdge);
        click("showCatalog");
        click("soloStarlink");
        QTRY_VERIFY(!g->moving());
        QVERIFY(g->overview());
        QCOMPARE(g->filteredCount(), basic);
        QCOMPARE(win->property("mask").toInt(), 31);
        click("search");
        for (auto key : {Qt::Key_4, Qt::Key_4, Qt::Key_7, Qt::Key_1, Qt::Key_4, Qt::Key_Return})
            QTest::keyClick(win, key);
        QTRY_COMPARE(g->detail()["code"].toString(), QString("44714"));
        QTRY_VERIFY(!g->moving());
        QVERIFY(!g->overview());
        QCOMPARE(win->property("categoriesOn").toInt(), sky::featured);
        QCOMPARE(win->property("mask").toInt(), 63);
        click("showCatalog");
        click("allLayers");
        QCOMPARE(g->filteredCount(), 0);
        click("allLayers");
        click("toggle5");
        QCOMPARE(g->filteredCount(), basic);
        for (int k = 1; k <= 4; k++) {
            click("layer" + QString::number(k), .3);
            QCOMPARE(g->detail()["kind"].toInt(), k);
            if (k >= 3)
                QTRY_COMPARE(find(win->contentItem(), "objects")->property("count").toInt(), 24);
            QTRY_VERIFY(!g->moving());
            QVERIFY(g->overview());
            QTRY_VERIFY(g->selectedRadius() > shortEdge * (k == 2 ? .16 : .30));
            QVERIFY(g->verifyPick());
            click("showCatalog");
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
        QTRY_VERIFY(!g->moving());
        QVERIFY(win->grabWindow().save("comet.png"));
        QVERIFY(g->selectedRadius() > .41 * shortEdge);
        g->pan(160, 30);
        QVERIFY(!win->grabWindow().isNull());
        // A 41.6 degree longitude turn plus 7.8 degrees latitude shortens the projection.
        QVERIFY(g->selectedRadius() > .30 * shortEdge && g->selectedRadius() < .36 * shortEdge);
        click("showCatalog");
        click("search");
        for (auto key : {Qt::Key_1, Qt::Key_0, Qt::Key_1, Qt::Key_7, Qt::Key_7, Qt::Key_8, Qt::Key_Return})
            QTest::keyClick(win, key);
        QTRY_COMPARE(g->detail()["code"].toString(), QString("101778"));
        QTRY_VERIFY(!g->moving());
        click("showCatalog");
        click("layer0", .3);
        click("allCategories");
        click("backCategories");
        QTRY_COMPARE(g->filteredCount(), g->count() - g->starlinkCount());
        click("toggle5");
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
        g->filter(sky::featured, 0);
        QVERIFY(!win->grabWindow().isNull());
        g->filter(sky::allCategories, 63);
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
