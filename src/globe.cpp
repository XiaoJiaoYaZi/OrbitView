#include "globe.h"
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtConcurrentMap>
using namespace sky;
namespace {
const QByteArray url = "https://celestrak.org/NORAD/elements/gp.php?GROUP=active&FORMAT=csv";
QString date(double t, QString format = "yyyy-MM-dd  HH:mm:ss") {
    return QDateTime::fromSecsSinceEpoch(qint64(t), QTimeZone::UTC).toString(format);
}
struct Launch {
    QString date, site, owner;
};
const QHash<int, Launch> &launches() {
    static const auto records = [] {
        QHash<int, Launch> data;
        for (auto &line : read(":/assets/launch.tsv").split('\n')) {
            const auto fields = line.trimmed().split('\t');
            if (fields.size() == 4)
                data.insert(fields[0].toInt(), Launch{QString::fromLatin1(fields[1]), QString::fromUtf8(fields[2]),
                                                      QString::fromUtf8(fields[3])});
        }
        return data;
    }();
    return records;
}
QString num(double x, int digits = 0) {
    return QLocale(QLocale::English).toString(x, 'f', digits);
}
bool recent(QString path, int seconds) {
    QFileInfo f(path);
    return f.isFile() && f.lastModified().secsTo(QDateTime::currentDateTimeUtc()) < seconds;
}
bool save(QString file, QByteArray bytes) {
    QSaveFile f(file);
    return f.open(QFile::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}
} // namespace
bool configureMapNative() {
#if defined(Q_OS_IOS) || defined(Q_OS_MACOS)
    // Quick composites the SDK's offscreen MapItem texture using Metal.
    if (!QMapNative::enableVulkanRendering())
        return false;
    auto api = QSGRendererInterface::Metal;
#else
    const auto backend = qgetenv("QSG_RHI_BACKEND").toLower();
    const bool vulkan =
        backend == "vulkan" || backend == "d3d11" || qgetenv("MAPNATIVE_RENDER_BACKEND").toLower() == "vulkan";
    if (vulkan && !QMapNative::enableVulkanRendering())
        return false;
    auto api = !vulkan               ? QSGRendererInterface::OpenGL
               : backend == "vulkan" ? QSGRendererInterface::Vulkan
                                     : QSGRendererInterface::Direct3D11;
#endif
    QQuickWindow::setGraphicsApi(api);
    QMapNativeSettings settings;
    settings.setCacheDatabasePath(":memory:");
    MapItem::setDefaultSettings(settings);
    return true;
}
void registerOrbitTypes() {
    qmlRegisterType<MapItem>("MapNative", 1, 0, "MapItem");
    qmlRegisterType<Globe>("Orbit", 1, 0, "Globe");
}
void Globe::setEarthMap(MapItem *item) {
    if (map == item)
        return;
    if (map)
        disconnect(map, nullptr, this, nullptr);
    map = item;
    styleReady = false;
    if (!map)
        return;
    auto install = [this] {
        const auto atlas =
            QMapNativeOrbitalCamera::earthAtlas(QImage(":/assets/day.jpg"), QImage(":/assets/lights-water.png"));
        map->setStyleImage("mapnative-ifs-clouds-v1", atlas);
        styleReady = true;
        lastHeader = {};
        syncEarth();
    };
    connect(map, &MapItem::styleLoaded, this, install);
    if (map->isLoaded())
        install();
}
void Globe::syncEarth() {
    if (!map || !styleReady || width() < 2 || height() < 2)
        return;
    QMapNativeOrbitalCamera camera(lat, lon, viewRect.isValid() ? viewRect.size() : size(),
                                   radiusScale() * frameSize(), actual);
    auto header = camera.frameHeader(sun());
    if (header == lastHeader)
        return;
    lastHeader = header;
    map->setStyleImage("mapnative-constellations-v1", header);
}
void Globe::geometryChange(const QRectF &geometry, const QRectF &old) {
    QQuickItem::geometryChange(geometry, old);
    if (geometry.size() != old.size())
        updateCamera();
}
Globe::Globe() : moon(":/assets/moon.jpg") {
    setFlag(ItemHasContents);
    connect(this, &Globe::framingChanged, this, &Globe::updateCamera);
    connect(this, &Globe::cardBoundsChanged, this, &Globe::update);
    offline = qgetenv("MAPNATIVE_OFFLINE") == "1" || QCoreApplication::arguments().contains("--offline");
    auto db = qEnvironmentVariable("MAPNATIVE_CACHE_DB", qEnvironmentVariable("MAPBOX_CACHE_DB"));
#ifdef Q_OS_WIN
    if (db.isEmpty())
        db = QDir::homePath() + "/AppData/LocalLow/MapboxGLNative/cache/maps.db";
#endif
    root = db.isEmpty() || db == ":memory:" ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                                            : QFileInfo(db).absolutePath() + "/gfs-025";
    cache = root + "/records/" + QCryptographicHash::hash(url + "|None|", QCryptographicHash::Sha256).toHex();
    auto fleet = parse(read(":/assets/active.csv"));
    const bool fixtures = qEnvironmentVariableIsSet("ORBITVIEW_FIXTURES");
    auto saved = fixtures ? Fleet{} : parse(read(cache + ".record"));
    if (saved.rows.size() > 1000 && saved.median >= fleet.median)
        fleet = std::move(saved);
    load(std::move(fleet));
    reset();
    loadPasses(read(":/assets/approaches.json"), "内置快照");
    if (!fixtures)
        loadPasses(read(root + "/orbit-approaches.json"),
                   recent(root + "/orbit-approaches.json", 86400) ? "缓存" : "旧缓存");
    setMessage(offline ? "离线目录" : "本地目录");
    elapsed.start();
    connect(&timer, &QTimer::timeout, this, [this] {
        double dt = elapsed.restart() / 1000.;
        if (!rate)
            return;
        offset = live && !replay ? QDateTime::currentMSecsSinceEpoch() / 1000. - start : offset + dt * rate;
        if (offset >= 3600) {
            if (live && !replay)
                now();
            else {
                offset = 3600;
                rate = 0;
                timer.stop();
            }
        }
        updateFrame();
    });
    timer.setTimerType(Qt::PreciseTimer);
    timer.start(125);
    if (!offline) {
        QTimer::singleShot(600, this, &Globe::refresh);
        QTimer::singleShot(1300, this, &Globe::fetchPasses);
        auto refreshTimer = new QTimer(this);
        connect(refreshTimer, &QTimer::timeout, this, [this] {
            refresh();
            fetchPasses();
        });
        refreshTimer->start(7200000);
    }
}
void Globe::load(Fleet fleet) {
    bool initial = objects.empty();
    auto previous = selected < 0 ? QString() : objects[selected].id;
    double oldTime = start + offset;
    objects = bodies();
    naturalCount = int(objects.size());
    median = fleet.median;
    auto current =
        qEnvironmentVariableIsSet("ORBITVIEW_FIXTURES") ? qint64(1798124400) : QDateTime::currentSecsSinceEpoch();
    replay = std::abs(current - median) > 3 * 86400;
    start = replay ? median : current;
    offset = 0;
    if (!initial && !live && std::abs(oldTime - median) < 3 * 86400)
        start = oldTime;
    for (auto &b : fleet.rows)
        if (std::abs(b.epoch - start) <= 3 * 86400 && b.at(start).km > 0)
            objects.push_back(std::move(b));
    for (auto &rows : categoryRows)
        rows.clear();
    starlinks.clear();
    for (int i = naturalCount; i < int(objects.size()); ++i)
        if (objects[i].category == Starlink)
            starlinks.push_back(i);
        else
            categoryRows[objects[i].category].push_back(i);
    positions.resize(objects.size());
    list.clear();
    for (int j = 0; j < naturalCount; ++j)
        list << row(j);
    selected = -1;
    for (int j = 0; j < int(objects.size()); ++j)
        if (objects[j].id == previous)
            selected = j;
    if (selected >= 0 && !enabled(selected))
        selected = -1;
    if (selected < 0)
        tracking = false;
    rebuildFilter();
    hits.clear();
    labelBox = {};
    captions.clear();
    updateFrame();
    emit filtersChanged();
    emit catalogChanged();
}
void Globe::refresh() {
    if (offline || lock)
        return;
    // The bundled GP snapshot was retrieved 2026-12-24 15:03 UTC. Respect its 2 h window.
    if (QDateTime::currentSecsSinceEpoch() < 1798131780 || recent(cache + ".record", 7200)) {
        setMessage("目录已缓存");
        return;
    }
    if (recent(cache + ".attempt", 7200) || recent(root + "/celestrak-http-error.txt", 900)) {
        setMessage("稍后再试 · 使用本地目录");
        return;
    }
    QDir().mkpath(root + "/records");
    lock = std::make_unique<QLockFile>(root + "/spacecraft.lock");
    if (!lock->tryLock() || !save(cache + ".attempt", {})) {
        lock.reset();
        setMessage("缓存忙 · 使用本地目录");
        return;
    }
    setMessage("正在更新目录…");
    QNetworkRequest request{QUrl(QString::fromLatin1(url))};
    request.setTransferTimeout(30000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    auto reply = network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        auto data = reply->readAll();
        auto f = parse(data);
        if (reply->error() != QNetworkReply::NoError ||
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200 || f.rows.size() < 1000 ||
            f.median < median || f.median > QDateTime::currentSecsSinceEpoch() + 86400) {
            setMessage("更新失败 · 保留本地目录");
            if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400)
                save(root + "/celestrak-http-error.txt", "GP HTTP error");
        } else {
            bool ok = save(cache + ".record", data);
            if (f.median > median)
                load(std::move(f));
            setMessage(ok ? "目录已更新" : "已更新 · 未写入缓存");
        }
        lock.reset();
    });
}
bool Globe::loadPasses(QByteArray data, QString origin) {
    auto doc = QJsonDocument::fromJson(data).object();
    auto fields = doc["fields"].toArray();
    if (doc["signature"].toObject()["version"] != "1.5" || fields.size() < 8 || fields[0] != "des" ||
        fields[2] != "jd" || fields[4] != "dist" || fields[7] != "v_rel")
        return false;
    QVariantList next;
    for (auto r : doc["data"].toArray()) {
        auto a = r.toArray();
        if (a.size() < 8)
            continue;
        // JPL CAD publishes Julian Ephemeris Days (TDB). UTC offset near 2026.
        auto t = (a[2].toString().toDouble() - 2440587.5) * 86400. - 69.184;
        double km = a[4].toString().toDouble() * au;
        if (!std::isfinite(t) || t < 0 || !(km > 0) || !std::isfinite(km))
            continue;
        next << QVariantMap{{"name", a[0].toString()},
                            {"date", date(t, "yyyy-MM-dd HH:mm")},
                            {"distance", num(km / 384400, 2) + " LD"},
                            {"speed", num(a[7].toString().toDouble(), 1) + " km/s"}};
    }
    if (next.empty() || next.size() != doc["data"].toArray().size())
        return false;
    passes = std::move(next);
    source = origin;
    emit approachesChanged();
    return true;
}
void Globe::fetchPasses() {
    QString path = root + "/orbit-approaches.json";
    if (source != "内置快照" && recent(path, 86400))
        return;
    QDir().mkpath(root);
    QNetworkRequest req(
        QUrl("https://ssd-api.jpl.nasa.gov/cad.api?date-min=now&date-max=%2B30&dist-max=0.05&sort=date"));
    req.setTransferTimeout(15000);
    auto r = network.get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, path] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            qWarning() << "JPL CAD" << r->errorString();
            return;
        }
        auto bytes = r->readAll();
        if (loadPasses(bytes, "已更新"))
            save(path, bytes);
    });
}
QVariantList Globe::categories() const {
    QVariantList result;
    for (int i = 0; i < Starlink; ++i) {
        const auto &info = categoryInfo(Category(i));
        int sectionBits = 0;
        for (int j = 0; j < Starlink; ++j)
            if (categoryInfo(Category(j)).section == info.section)
                sectionBits |= 1 << j;
        result.append(QVariantMap{{"name", info.name},
                                  {"section", info.section},
                                  {"bit", 1 << i},
                                  {"count", int(categoryRows[i].size())},
                                  {"sectionBits", sectionBits},
                                  {"icon", info.icon}});
    }
    return result;
}
QVariantMap Globe::categoryAt(int category, int index) const {
    if (category < 0 || category >= Starlink || index < 0 || index >= int(categoryRows[category].size()))
        return {};
    return row(categoryRows[category][index]);
}
QVariantMap Globe::starlinkAt(int index) const {
    return index >= 0 && index < starlinkCount() ? row(starlinks[index]) : QVariantMap{};
}
QVariantMap Globe::row(int j) const {
    auto &o = objects[j];
    return {
        {"idx", j},         {"name", o.name},
        {"code", o.id},     {"kind", o.category == Starlink ? 5 : int(o.kind)},
        {"group", o.group}, {"categoryBit", o.kind == Satellite && o.category != Starlink ? bit(o.category) : 0}};
}
QVariantList Globe::search(QString query) const {
    auto q = query.trimmed();
    QVariantList matches;
    if (q.isEmpty())
        return matches;
    for (int j = 0; j < int(objects.size()); ++j) {
        auto &o = objects[j];
        if (o.id.compare(q, Qt::CaseInsensitive) == 0 || o.name.compare(q, Qt::CaseInsensitive) == 0)
            matches.prepend(row(j));
        else if (matches.size() < 40 &&
                 (o.name.contains(q, Qt::CaseInsensitive) || o.id.contains(q, Qt::CaseInsensitive) ||
                  o.group.contains(q, Qt::CaseInsensitive) ||
                  (o.kind == Satellite && (categoryInfo(o.category).section.contains(q) ||
                                           categoryInfo(o.category).aliases.contains(q, Qt::CaseInsensitive)))))
            matches << row(j);
    }
    return matches;
}
bool Globe::enabled(int j) const {
    auto &o = objects[j];
    if (o.kind != Satellite)
        return layers & (1 << o.kind);
    if (o.category == Starlink)
        return layers & 32;
    return (layers & 1) && (categoryMask & bit(o.category));
}
void Globe::updateCamera() {
    syncEarth();
    update(); // The sky rotates even when every target is hidden.
}
void Globe::updateTrack() {
    if (selected < naturalCount)
        return;
    track[0] = positions[selected];
    for (int i = 1; i < int(track.size()); ++i)
        track[i] = objects[selected].at(start + offset + i * 30);
}
void Globe::updateFrame() {
    positions[0] = objects[0].at(start + offset);

    // Each Body::at call uses a local SGP4 record. No thread writes the same slot twice.
    auto propagate = [this, utc = start + offset](int j) {
        if (j != 0)
            positions[j] = objects[j].at(utc);
    };
    if (satelliteCount >= 2000)
        QtConcurrent::blockingMap(visibleIndices, propagate);
    else
        std::for_each(visibleIndices.cbegin(), visibleIndices.cend(), propagate);
    if (selected >= 0 && positions[selected].km <= 0) {
        selected = -1;
        tracking = false;
    }
    updateTrack();
    if (motion == Flight && flight.toSelection && selected < 0)
        changeMotion(Idle);
    if (tracking && selected >= 0 && motion != Flight)
        aimAtSelection();
    updateCamera();
    emit changed();
}
int Globe::filteredCount() const {
    return satelliteCount;
}
void Globe::rebuildFilter() {
    visibleIndices.clear();
    satelliteCount = 0;
    styles.resize(objects.size());
    const int limit = (layers & 33) ? int(objects.size()) : naturalCount;
    for (int j = limit - 1; j >= 0; --j) {
        if (!enabled(j))
            continue;
        visibleIndices.push_back(j);
        if (j < naturalCount)
            continue;
        ++satelliteCount;
        const auto category = objects[j].category;
        styles[j] = category == Station            ? 0
                    : (bit(category) & navigation) ? 1
                    : category == Weather          ? 2
                    : category == Starlink         ? 3
                                                   : 4;
    }
    hits.clear();
    labelBox = {};
    captions.clear();
    update(); // Drop the previous scene node even when every layer is now hidden.
}
void Globe::filter(int categories, int mask) {
    categoryMask = categories & sky::allCategories;
    layers = mask;
    rebuildFilter();
    emit filtersChanged();
    if (selected >= 0 && !enabled(selected)) {
        selected = -1;
        tracking = false;
    }
    updateFrame();
}
void Globe::select(int j, bool center) {
    if (j >= int(objects.size()) || j < -1 || (j >= 0 && !enabled(j)))
        return;
    changeMotion(Idle);
    selected = j;
    tracking = false;
    if (j >= 0) {
        positions[j] = objects[j].at(start + offset);
        if (center) {
            aimAtSelection();
            setZoom(j < naturalCount ? 1. : closeZoom);
        }
    }
    updateTrack();
    emit changed();
    updateCamera();
}
QPointF Globe::selectionCenter() const {
    const auto &p = positions[selected];
    // Aim across the line of sight for distant bodies so their bearing remains defined.
    const bool distant = selected < naturalCount;
    return {std::remainder(p.lon() - (distant ? 90. : 0.), 360.), distant ? 0. : p.lat()};
}
void Globe::aimAtSelection() {
    const auto center = selectionCenter();
    lon = center.x();
    lat = center.y();
}
void Globe::setZoom(double value) {
    if (zoom != value) {
        zoom = value;
        emit viewZoomChanged();
    }
}
void Globe::frameView(bool wide) {
    changeMotion(Idle);
    setZoom(wide ? 1. : closeZoom);
    if (tracking && wide != (selected < naturalCount)) {
        tracking = false;
        emit changed();
    }
    updateCamera();
}
void Globe::reset() {
    changeMotion(Idle);
    setZoom(layers && !(layers & 30) ? closeZoom : 1.);
    tracking = false;
    lon = std::remainder(positions[0].lon() + 74, 360.);
    lat = 59;
    emit changed();
    updateCamera();
}
void Globe::follow() {
    if (selected < 0)
        return;
    tracking = !tracking;
    if (tracking)
        startFlight(selectionCenter(), selected < naturalCount ? 1. : closeZoom, true);
    else
        changeMotion(Idle);
    emit changed();
}
void Globe::pan(double x, double y) {
    if (tracking) {
        tracking = false;
        emit changed();
    }
    const double speed = .26 / std::max(1., zoom / closeZoom);
    lon = std::remainder(lon - x * speed, 360.);
    lat = qBound(-90., lat + y * speed, 90.);
    updateCamera();
}
void Globe::magnify(double f) {
    setZoom(qBound(.65, zoom * f, 5. * closeZoom));
    updateCamera();
}
void Globe::pick(double x, double y) {
    if (labelBox.contains({x, y}))
        return;
    for (const auto &[area, index] : captions)
        if (area.contains({x, y})) {
            select(index, false);
            emit targetOpened();
            return;
        }
    double best = 1;
    int id = -1;
    for (auto &hit : hits) {
        double d = QLineF(hit.center, {x, y}).length() / hit.radius;
        if (d < best) {
            id = hit.index;
            best = d;
        }
    }
    select(id, false);
    if (id >= 0)
        emit targetOpened();
}
double Globe::selectedRadius() const {
    for (const auto &hit : hits)
        if (hit.index == selected)
            return QLineF(hit.center, screenCenter()).length();
    return -1;
}
bool Globe::verifyPick() {
    for (auto h : hits)
        if (h.index == selected) {
            auto was = selected;
            select(-1);
            pick(h.center.x(), h.center.y());
            return selected == was;
        }
    return false;
}
void Globe::play(int r) {
    if (offset >= 3600 && r)
        offset = 0;
    rate = r;
    if (rate == 0)
        timer.stop();
    else
        timer.start(rate > 1 ? 16 : 125);
    live = false;
    elapsed.restart();
    updateFrame();
}
void Globe::seek(double t) {
    offset = qBound(0., t, 3600.);
    play(0);
}
void Globe::now() {
    start = replay ? median : QDateTime::currentSecsSinceEpoch();
    offset = 0;
    play(1);
    live = true;
    emit changed();
}
QVariantMap Globe::clock() const {
    return {{"stamp", date(start + offset)},
            {"epoch", date(median, "MM-dd HH:mm")},
            {"offset", offset},
            {"rate", rate},
            {"live", live && !replay},
            {"replay", replay},
            {"following", tracking}};
}
QVariantMap Globe::detail() const {
    if (selected < 0)
        return {};
    auto o = row(selected);
    auto &b = objects[selected];
    auto p = positions[selected];
    QString left, right, lv, rv;
    double latitude = p.lat();
    if (b.kind == Satellite) {
        left = "轨道高度";
        right = "轨道速度";
        constexpr double a = 6378.137, e2 = .00669437999014;
        double z = p.direction.z() * p.km, r = std::hypot(p.direction.x(), p.direction.y()) * p.km;
        double phi = atan2(z, r);
        for (int i = 0; i < 6; i++)
            phi = atan2(z + e2 * a * sin(phi) / sqrt(1 - e2 * sin(phi) * sin(phi)), r);
        latitude = phi / rad;
        lv = num(r * cos(phi) + z * sin(phi) - a * sqrt(1 - e2 * sin(phi) * sin(phi)), 1) + " km";
        rv = num(p.speed, 2) + " km/s";
        const auto &sat = b.sat;
        const double period = 2 * M_PI / sat.no_kozai;
        const double low = sat.altp * sat.radiusearthkm, high = sat.alta * sat.radiusearthkm;
        const auto launch = launches().value(b.id.toInt());
        const double age = start + offset - b.epoch;
        const auto span = std::abs(age) < 3600 ? num(std::floor(std::abs(age) / 60)) + " 分钟"
                                               : num(std::abs(age) / 3600, 1) + " 小时";
        o.insert("orbit", b.orbitName());
        if (b.category >= UnknownLow && b.category < Starlink)
            o.insert("group", "用途未明");
        o.insert("designator", b.designator);
        o.insert("speedHour", num(p.speed * 3600) + " km/h");
        o.insert("light", illumination(p, positions[0]));
        o.insert("period", num(period, 1) + " 分钟");
        o.insert("apsides", num(low) + " / " + num(high) + " km");
        o.insert("inclination", num(b.i, 2) + "°");
        o.insert("eccentricity", num(sat.ecco, 6));
        o.insert("epoch", date(b.epoch, "yyyy-MM-dd HH:mm"));
        o.insert("age", std::abs(age) < 60 ? QString("此刻") : span + (age < 0 ? "后" : "前"));
        o.insert("owner", launch.owner);
        o.insert("launch", launch.date);
        o.insert("site", launch.site);
        if (b.id == "25544") {
            o.insert("title", "国际空间站");
            o.insert("agency", "NASA、Roscosmos、ESA、JAXA、CSA");
            o.insert("summary", "国际空间站是一座在轨实验室。1998 年首个舱段升空，2000 年 11 "
                                "月起持续有人驻留。这里的发射资料对应首个舱段“曙光号”。");
        } else if (b.id == "48274") {
            o.insert("title", "中国空间站 · 天和核心舱");
        } else if (b.id == "20580") {
            o.insert("title", "哈勃空间望远镜");
        }
    } else {
        left = "距地心";
        lv = p.km > 1e6 ? num(p.km / au, 4) + " AU" : num(p.km) + " km";
        if (b.kind == Moon) {
            right = "地球所见亮面";
            rv = num(50 * (1 - QVector3D::dotProduct(p.direction, positions[0].direction)), 1) + "%";
        } else if (b.kind == Sun) {
            right = "直射纬度";
            rv = num(std::abs(p.lat()), 2) + (p.lat() < 0 ? "° S" : "° N");
        } else {
            right = "距太阳";
            rv = num(p.solarAu, 4) + " AU";
        }
    }
    o.insert("left", left);
    o.insert("right", right);
    o.insert("lv", lv);
    o.insert("rv", rv);
    o.insert("location", num(std::abs(latitude), 2) + (latitude < 0 ? "° S    " : "° N    ") +
                             num(std::abs(p.lon()), 2) + (p.lon() < 0 ? "° W" : "° E"));
    return o;
}
