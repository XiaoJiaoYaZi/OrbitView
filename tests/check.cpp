#include "globe.h"
#include <QtTest>
using namespace sky;
class Check : public QObject {
    Q_OBJECT
  private slots:
    void satellites() {
        auto f = parse(read(":/assets/active.csv"));
        QVERIFY(f.rows.size() > 16000);
        QMap<QString, QVector3D> expected{{"25544", {-2813.49846, -3364.71321, 5177.81391}},
                                          {"48274", {-4957.53903, -1117.84775, -4478.16276}},
                                          {"101778", {-1761.76209, -5335.26099, 3882.47007}}};
        for (auto &b : f.rows)
            if (expected.contains(b.id)) {
                auto p = b.at(1798124400);
                QVERIFY((p.direction * p.km - expected.take(b.id)).length() < .02);
            }
        QVERIFY(expected.empty());
        QVERIFY(parse("invalid").rows.empty());
    }
    void natural() {
        auto all = bodies();
        QCOMPARE(all.size(), size_t(14));
        for (auto &o : all) {
            auto p = o.at(1798124400);
            QVERIFY(std::abs(p.direction.length() - 1) < 1e-5);
            QVERIFY(p.km > 350000);
            QVERIFY((p.direction - o.at(1798128000).direction).length() > .05);
            if (o.kind == Sun)
                QVERIFY(std::abs(p.lat() + 23.4) < .2);
            if (o.kind == Moon)
                QVERIFY(p.km < 410000);
            if (o.id.startsWith("332P")) {
                QVERIFY(std::abs(p.km / 1e6 - 180) < 5);
                QVERIFY(std::abs(p.solarAu * au / 1e6 - 238) < 3);
            }
        }
    }
    void referenceEphemeris() {
        // Astronomy Engine 2.1.19, GeoVector -> EQD -> Greenwich apparent sidereal time.
        auto all = bodies();
        struct Ref {
            int index;
            int hour;
            double lon, lat, km;
        };
        for (auto ref : {Ref{0, 15, -45.09047, -23.40765, 147138470}, Ref{0, 16, -60.08531, -23.40674, 147138145},
                         Ref{1, 15, 143.96755, 26.32789, 356715}, Ref{1, 16, 129.62950, 26.22984, 356739}}) {
            auto p = all[ref.index].at(1798124400 + (ref.hour - 15) * 3600);
            qInfo() << ref.index << ref.hour << p.lon() - ref.lon << p.lat() - ref.lat << p.km - ref.km;
            QVERIFY(std::abs(p.lon() - ref.lon) < .2);
            QVERIFY(std::abs(p.lat() - ref.lat) < .2);
            QVERIFY(std::abs(p.km - ref.km) < (ref.index == 0 ? 15000 : 1500));
        }
    }
    void controls() {
        qputenv("MAPNATIVE_OFFLINE", "1");
        Globe g;
        g.freeze(1798124400);
        QCOMPARE(g.catalog().size(), 14);
        QCOMPARE(g.approaches().size(), 22);
        QCOMPARE(g.passSource(), "内置快照");
        QCOMPARE(g.approaches().first().toMap()["date"].toString(), "2026-12-24 00:21");
        QCOMPARE(g.search("101778").first().toMap()["name"].toString(), "LOXSAT");
        g.select(2);
        QCOMPARE(g.detail()["name"].toString(), "哈雷彗星");
        g.follow();
        QVERIFY(g.clock()["following"].toBool());
        g.filter(0, 1);
        QVERIFY(g.detail().isEmpty());
        g.seek(3900);
        QCOMPARE(g.clock()["offset"].toDouble(), 3600.);
        g.play(60);
        QCOMPARE(g.clock()["offset"].toDouble(), 0.);
    }
};
QTEST_MAIN(Check)
#include "check.moc"
