#include "globe.h"
#include <QtTest>
#include <map>
using namespace sky;
class Check : public QObject {
    Q_OBJECT
  private slots:
    void categories() {
        Globe g;
        const auto rows = g.categories();
        QCOMPARE(rows.size(), int(Starlink));
        QSet<int> unique;
        int defaultCount = 0;
        for (int i = 0; i < rows.size(); ++i) {
            const auto item = rows[i].toMap();
            const auto n = item["count"].toInt();
            QVERIFY((item["sectionBits"].toInt() & (1 << i)) != 0);
            QVERIFY(n > 0);
            QCOMPARE(item["bit"].toInt(), 1 << i);
            if (featured & (1 << i))
                defaultCount += n;
            g.filter(1 << i, 1);
            QCOMPARE(g.filteredCount(), n);
            for (int j = 0; j < n; ++j) {
                auto sat = g.categoryAt(i, j);
                int idx = sat["idx"].toInt();
                QVERIFY(!unique.contains(idx));
                unique.insert(idx);
                QCOMPARE(sat["kind"].toInt(), 0);
                QCOMPARE(sat["group"], item["name"]);
                QCOMPARE(sat["categoryBit"].toInt(), 1 << i);
            }
            QVERIFY(g.categoryAt(i, n).isEmpty());
        }
        QCOMPARE(unique.size() + g.starlinkCount(), g.count());
        QVERIFY(g.categoryAt(-1, 0).isEmpty());
        QVERIFY(g.categoryAt(Starlink, 0).isEmpty());
        QVERIFY(g.categoryAt(0, -1).isEmpty());
        g.filter(featured, 1);
        QCOMPARE(g.filteredCount(), defaultCount);
        for (const auto &pair : std::map<QString, Category>{{"25544", Station},
                                                            {"20580", Science},
                                                            {"北斗", Beidou},
                                                            {"gps", GPS},
                                                            {"格洛纳斯", Glonass},
                                                            {"千帆", Qianfan},
                                                            {"OneWeb", OneWeb},
                                                            {"柯伊伯", Kuiper}}) {
            const auto matches = g.search(pair.first);
            QVERIFY(!matches.empty());
            QCOMPARE(matches.first().toMap()["categoryBit"].toInt(), bit(pair.second));
        }
        g.filter(bit(GPS) | bit(Beidou), 33);
        QCOMPARE(g.filteredCount(),
                 rows[GPS].toMap()["count"].toInt() + rows[Beidou].toMap()["count"].toInt() + g.starlinkCount());
        g.select(g.categoryAt(GPS, 0)["idx"].toInt(), false);
        g.follow();
        QVERIFY(g.clock()["following"].toBool());
        g.filter(bit(Beidou), 33);
        QVERIFY(!g.clock()["following"].toBool());
        QVERIFY(g.detail().isEmpty());
    }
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
        QCOMPARE(all.size(), size_t(50));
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
    void projection() {
        QMapNativeOrbitalCamera real(0, 0, {800, 600}, 200, true), compressed(0, 0, {800, 600}, 200, false);
        QPointF pixel;
        QVERIFY(real.project({7000, 0, 0}, 629, pixel));
        QCOMPARE(pixel, QPointF(400, 300));
        QVERIFY(!real.project({-7000, 0, 0}, 629, pixel));
        QVERIFY(real.project({-4000, 7000, 0}, 1691, pixel));
        QVERIFY(pixel.x() > 600);
        QVERIFY(compressed.project({0, 42000, 0}, 35629, pixel));
        QVERIFY(pixel.x() < 800);
        const auto header = real.frameHeader({1, 0, 0});
        QCOMPARE(header.size(), QSize(54, 2));
        QCOMPARE(qAlpha(header.pixel(53, 1)), 0);
        QVERIFY(QMapNativeOrbitalCamera(0, 0, {}, 0, false).frameHeader({1, 0, 0}).isNull());
    }
    void hyperbolicComets() {
        int count = 0;
        for (const auto &body : bodies()) {
            if (body.e <= 1)
                continue;
            ++count;
            QVERIFY(body.a < 0);
            const double perihelion = (body.tp - 2440587.5) * 86400. - 69.184;
            const double q = body.a * (1 - body.e);
            QVERIFY(std::abs(body.at(perihelion).solarAu - q) < 1e-8);
            const double before = body.at(perihelion - 180 * 86400.).solarAu;
            const double after = body.at(perihelion + 180 * 86400.).solarAu;
            QVERIFY(before > q && std::abs(before - after) < 1e-8);
        }
        QCOMPARE(count, 5);
    }
    void smallBodyArcs() {
        const double epoch = 1798124400;
        int checked = 0;
        for (const auto &body : bodies()) {
            if (body.kind != Comet && body.kind != Asteroid)
                continue;
            const auto arc = equatorialArc(body, epoch);
            for (int i : {-halfArc, 0, halfArc}) {
                const auto utc = epoch + i * 86400. / stepsPerDay;
                const auto &sample = arc[halfArc + i];
                const auto actual = body.at(utc);
                QCOMPARE(sample.km, actual.km);
                QVERIFY((rotateZ(sample.direction, -siderealAngle(utc)) - actual.direction).length() < 1.e-5f);
            }
            for (const auto &s : arc) {
                QVERIFY(std::isfinite(s.km) && s.km > 0 && s.solarAu > 0);
                QVERIFY(std::abs(s.direction.length() - 1) < 1e-5);
            }
            // Half-day samples in rotating Earth coordinates would point in opposite directions.
            for (size_t i = 1; i < arc.size(); ++i)
                QVERIFY(QVector3D::dotProduct(arc[i].direction, arc[i - 1].direction) > .95f);
            ++checked;
        }
        QCOMPARE(checked, 48);
    }
    void distances() {
        Globe g;
        g.freeze(1798124400);
        QVERIFY(g.radiusScale() < .05);
        QCOMPARE(g.distanceScale(384400), .185);
        QCOMPARE(g.distanceScale(sky::au), .36);
        double previous = 0;
        for (double km = 10000; km < 50 * sky::au; km *= 1.05) {
            const double r = g.distanceScale(km);
            QVERIFY(r > previous && r < .45);
            previous = r;
        }
        g.trueScale(true);
        QCOMPARE(g.viewZoom(), 1.);
        g.frameView(false);
        QCOMPARE(g.radiusScale(), .12);
        g.select(1);
        QVERIFY(g.overview());
    }
    void satelliteFacts() {
        Globe g;
        g.freeze(1798124400);
        g.filter(sky::allCategories, 63);
        g.select(g.search("66113").first().toMap()["idx"].toInt());
        const auto sat = g.detail();
        QCOMPARE(sat["designator"], "2025-236AD");
        QCOMPARE(sat["launch"], "2025-10-19");
        QCOMPARE(sat["site"], "美国加州范登堡");
        QCOMPARE(sat["owner"], "美国");
        QCOMPARE(sat["period"], "93.8 分钟");
        QCOMPARE(sat["orbit"], "近地轨道");
        QCOMPARE(sat["inclination"], "53.16°");
        QCOMPARE(illumination({{1, 0, 0}, 7000}, {{1, 0, 0}, au}), "阳光照射");
        QCOMPARE(illumination({{-1, 0, 0}, 7000}, {{1, 0, 0}, au}), "地球本影");
        const float a = asin(earth / 7000.);
        QCOMPARE(illumination({{-cosf(a), sinf(a), 0}, 7000}, {{1, 0, 0}, au}), "地球半影");
        g.select(g.search("25544").first().toMap()["idx"].toInt());
        QCOMPARE(g.detail()["launch"], "1998-11-20");
        QCOMPARE(g.detail()["title"], "国际空间站");
    }
    void cameraMotion() {
        Globe g;
        g.freeze(1798124400);
        g.smoothZoom(1.25);
        g.smoothZoom(1.25);
        QCOMPARE(g.viewZoom(), 1.);
        g.advance(.05);
        QVERIFY(g.viewZoom() > 1 && g.viewZoom() < 1.5625);
        g.advance(1);
        QCOMPARE(g.viewZoom(), 1.5625);
        QVERIFY(!g.moving());
        g.flyTo(g.search("25544").first().toMap()["idx"].toInt());
        g.advance(.2);
        QVERIFY(g.moving());
        g.beginDrag();
        auto frozen = g.viewZoom();
        g.advance(2);
        QCOMPARE(g.viewZoom(), frozen);
        g.flyView(false);
        g.advance(2);
        QCOMPARE(g.viewZoom(), 6.5);
        g.flyHome();
        g.advance(2);
        QCOMPARE(g.viewZoom(), 1.);
        g.smoothZoom(1e6);
        g.advance(2);
        QCOMPARE(g.viewZoom(), 32.5);
    }
    void controls() {
        qputenv("MAPNATIVE_OFFLINE", "1");
        Globe g;
        g.freeze(1798124400);
        QCOMPARE(g.catalog().size(), 50);
        QCOMPARE(g.approaches().size(), 22);
        QCOMPARE(g.passSource(), "内置快照");
        QCOMPARE(g.approaches().first().toMap()["date"].toString(), "2026-12-24 00:21");
        QCOMPARE(g.search("101778").first().toMap()["name"].toString(), "LOXSAT");
        const int n = g.starlinkCount();
        QVERIFY(n > 10000);
        g.filter(sky::allCategories, 1);
        QCOMPARE(g.filteredCount(), g.count() - n);
        const auto first = g.starlinkAt(0);
        QCOMPARE(first["kind"].toInt(), 5);
        QVERIFY(g.starlinkAt(n).isEmpty());
        g.filter(sky::bit(sky::Station), 32);
        QCOMPARE(g.filteredCount(), n);
        g.select(first["idx"].toInt());
        g.follow();
        QVERIFY(g.clock()["following"].toBool());
        g.filter(sky::bit(sky::Station), 1);
        QVERIFY(g.detail().isEmpty());
        QVERIFY(!g.clock()["following"].toBool());
        g.filter(sky::allCategories, 63);
        QCOMPARE(g.filteredCount(), g.count());
        g.select(2);
        QCOMPARE(g.detail()["name"].toString(), "哈雷彗星");
        g.follow();
        QVERIFY(g.clock()["following"].toBool());
        g.filter(sky::featured, 1);
        QVERIFY(g.detail().isEmpty());
        g.seek(3900);
        QCOMPARE(g.clock()["offset"].toDouble(), 3600.);
        g.play(60);
        QCOMPARE(g.clock()["offset"].toDouble(), 0.);
    }
};
QTEST_MAIN(Check)
#include "check.moc"
