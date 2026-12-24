#include "globe.h"
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtTest>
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
        win->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(win));
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(g->detail().isEmpty());
    }
};
QTEST_MAIN(WindowTest)
#include "window.moc"
