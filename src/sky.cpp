#include "sky.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace sky {
QByteArray read(QString path) {
    QFile f(path);
    return f.open(QFile::ReadOnly) ? f.readAll() : QByteArray();
}

const CategoryInfo &categoryInfo(Category category) {
    static const CategoryInfo info[] = {{"空间站", "任务", "", "orbit"},
                                        {"气象", "任务", "天气", "sun"},
                                        {"对地观测", "任务", "遥感", "earth"},
                                        {"科学探测", "任务", "天文", "focus"},
                                        {"北斗", "导航", "BDS", "position"},
                                        {"GPS", "导航", "全球定位", "position"},
                                        {"伽利略", "导航", "Galileo", "position"},
                                        {"格洛纳斯", "导航", "GLONASS", "position"},
                                        {"区域导航", "导航", "", "position"},
                                        {"千帆", "通信", "Qianfan", "sat"},
                                        {"互联网低轨", "通信", "Hulianwang", "sat"},
                                        {"OneWeb", "通信", "一网", "sat"},
                                        {"Kuiper", "通信", "柯伊伯", "sat"},
                                        {"铱星", "通信", "Iridium", "sat"},
                                        {"其他通信", "通信", "", "sat"},
                                        {"近地轨道", "用途未明 · 按轨道", "LEO", "ellipse"},
                                        {"地球同步轨道", "用途未明 · 按轨道", "GSO", "ellipse"},
                                        {"其余轨道", "用途未明 · 按轨道", "", "ellipse"},
                                        {"星链", "通信", "Starlink", "starlink"}};
    static_assert(std::size(info) == Starlink + 1);
    return info[category];
}

QString Body::orbitName() const {
    const double low = sat.altp * sat.radiusearthkm, high = sat.alta * sat.radiusearthkm;
    const double period = 2 * M_PI / sat.no_kozai;
    return high < 2000                       ? "近地轨道"
           : std::abs(period - 1436.07) < 15 ? "地球同步轨道"
           : low > 35786                     ? "高地球轨道"
           : high < 35786 && low >= 2000     ? "中地球轨道"
                                             : "椭圆轨道";
}

// GP records have no mission field. Match known names conservatively and leave unknowns searchable.
static Category classify(const Body &body) {
    const QString n = body.name.toUpper();
    auto starts = [&](std::initializer_list<const char *> prefixes) {
        for (auto p : prefixes)
            if (n.startsWith(QLatin1StringView(p)))
                return true;
        return false;
    };
    if (n.startsWith("STARLINK"))
        return Starlink;
    if (starts({"ISS (", "CSS ("}))
        return Station;
    if (n.startsWith("BEIDOU"))
        return Beidou;
    if (n.startsWith("NAVSTAR"))
        return GPS;
    if (n.contains("GALILEO") || n.startsWith("GSAT0"))
        return Galileo;
    if (n.contains("GLONASS"))
        return Glonass;
    if (starts({"QZS", "IRNSS", "NVS-"}))
        return Regional;
    if (starts({"FENGYUN", "GOES ", "METEOSAT", "HIMAWARI", "NOAA ", "TIANMU", "METOP", "SUOMI NPP", "JPSS-"}))
        return Weather;
    if (starts({"SENTINEL", "LANDSAT", "FLOCK", "JILIN", "TERRA (", "AQUA (", "GAOFEN", "WORLDVIEW", "YAOGAN",
                "ICEYE", "SKYSAT", "PELICAN-", "CARTOSAT", "SUPERVIEW", "NUSAT-", "HAIYANG", "TIANHUI",
                "CAPELLA-"}))
        return EarthObservation;
    if (starts({"HST", "SWIFT", "CHANDRA", "TESS", "NUSTAR", "IXPE", "XMM-NEWTON", "XMM (", "XRISM", "FERMI ",
                "NICER ", "EINSTEIN PROBE"}))
        return Science;
    if (n.startsWith("QIANFAN"))
        return Qianfan;
    if (n.startsWith("HULIANWANG"))
        return Hulianwang;
    if (n.startsWith("ONEWEB"))
        return OneWeb;
    if (n.startsWith("KUIPER"))
        return Kuiper;
    if (n.startsWith("IRIDIUM"))
        return Iridium;
    if (starts({"INTELSAT", "EUTELSAT", "GLOBALSTAR", "INMARSAT", "ORBCOMM", "SES-", "O3B ", "O3B-", "ECHOSTAR",
                "ASTRA ", "JCSAT", "TDRS ", "TIANLIAN", "ZHONGXING", "CHINASAT", "TELSTAR ", "VIASAT", "APSTAR",
                "ASIASAT"}))
        return Communication;
    const auto orbit = body.orbitName();
    if (orbit == "近地轨道")
        return UnknownLow;
    if (orbit == "地球同步轨道")
        return UnknownSync;
    return UnknownOther;
}

Fleet parse(const QByteArray &csv) {
    Fleet result;
    if (csv.size() > 10000000 || !csv.startsWith("OBJECT_NAME,OBJECT_ID,EPOCH,MEAN_MOTION,"))
        return result;
    QSet<int> ids;
    std::vector<double> epochs;
    for (auto line : csv.split('\n')) {
        auto f = line.trimmed().split(',');
        if (f.size() != 17 || f[0].isEmpty() || f[0].size() > 90)
            continue;
        int id = f[11].toInt();
        if (id <= 0 || ids.contains(id))
            continue;
        auto dt = QDateTime::fromString(QString::fromLatin1(f[2]) + "Z", Qt::ISODateWithMs);
        if (!dt.isValid())
            continue;
        double v[17]{};
        bool valid = true;
        for (int j : {3, 4, 5, 6, 7, 8, 14, 15, 16}) {
            bool ok;
            v[j] = f[j].toDouble(&ok);
            valid &= ok && std::isfinite(v[j]);
        }
        if (!valid || v[3] < .69 || v[3] > 20 || v[4] < 0 || v[4] >= 1 || v[5] < 0 || v[5] > 180 ||
            std::abs(v[14]) > 100)
            continue;
        Body b{Satellite, QString::fromUtf8(f[0]), QString::number(id), {}};
        b.designator = QString::fromLatin1(f[1]);
        b.epoch = dt.toMSecsSinceEpoch() / 1000.;
        b.i = v[5];
        // Vallado's identifier field holds only five characters. It is metadata,
        // never used by propagation. Keep the complete GP identifier in Body::id.
        SGP4Funcs::sgp4init(wgs72, 'i', "00000", b.epoch / 86400. + 7306., v[14], v[15] * 180 * rad / 1036800.,
                            v[16] * 360 * rad / 2985984000., v[4], v[7] * rad, v[5] * rad, v[8] * rad,
                            v[3] * rad / 4, v[6] * rad, b.sat);
        if (b.sat.error)
            continue;
        b.category = classify(b);
        b.group = categoryInfo(b.category).name;
        ids.insert(id);
        epochs.push_back(b.epoch);
        result.rows.push_back(std::move(b));
    }
    if (!epochs.empty()) {
        auto mid = epochs.begin() + epochs.size() / 2;
        std::nth_element(epochs.begin(), mid, epochs.end());
        result.median = *mid;
    }
    return result;
}
std::vector<Body> bodies() {
    std::vector<Body> out{{Sun, "太阳", "Sun", "恒星"}, {Moon, "月亮", "Moon", "天然卫星"}};
    for (auto v : QJsonDocument::fromJson(read(":/assets/bodies.json")).array()) {
        auto r = v.toObject();
        auto kind = Kind(r["type"].toInt());
        out.push_back({kind, r["name"].toString(), r["id"].toString(), kind == Comet ? "彗星" : "小行星", 0,
                       r["a"].toDouble(), r["e"].toDouble(), r["i"].toDouble() * rad, r["node"].toDouble() * rad,
                       r["w"].toDouble() * rad, r["tp"].toDouble()});
    }
    return out;
}
QString illumination(const Position &satellite, const Position &sun) {
    // Angular discs as seen by the spacecraft. Use the actual distances, independent of display scale.
    const auto toSun = sun.direction * float(sun.km) - satellite.direction * float(satellite.km);
    const double separation =
        acos(std::clamp(-double(QVector3D::dotProduct(satellite.direction, toSun.normalized())), -1., 1.));
    const double earthAngle = asin(std::min(1., earth / satellite.km));
    const double sunAngle = asin(std::min(1., 695700. / toSun.length()));
    if (separation < earthAngle - sunAngle)
        return "地球本影";
    if (separation < earthAngle + sunAngle)
        return "地球半影";
    return "阳光照射";
}
double siderealAngle(double utc) {
    return std::remainder(280.460625 + 360.985647364 * (utc / 86400. - 10957.5), 360.) * rad;
}
QVector3D rotateZ(QVector3D v, double angle) {
    const double c = cos(angle), s = sin(angle);
    return {float(c * v.x() - s * v.y()), float(s * v.x() + c * v.y()), v.z()};
}
Arc equatorialArc(const Body &body, double utc) {
    Arc arc;
    for (int i = -halfArc; i <= halfArc; ++i) {
        const double t = utc + i * (86400. / stepsPerDay);
        auto &sample = arc[i + halfArc];
        sample = body.at(t);
        sample.direction = rotateZ(sample.direction, siderealAngle(t));
    }
    return arc;
}
// MapNative weather_astro and solar_direction series in conventional ECEF axes.
Position Body::at(double utc) const {
    const double d = utc / 86400. - 10957.5;
    const double theta = siderealAngle(utc);
    auto fixed = [](double x, double y, double z, double t, double km, double speed, double solar) {
        QVector3D axis(x * cos(t) + y * sin(t), y * cos(t) - x * sin(t), z);
        return Position{axis.normalized(), km, speed, solar};
    };
    if (kind == Satellite) {
        auto s = sat;
        double r[3], v[3];
        if (!SGP4Funcs::sgp4(s, (utc - epoch) / 60., r, v))
            return {};
        double distance = std::hypot(r[0], r[1], r[2]);
        if (!(distance > 6356 && distance < 110000))
            return {};
        return fixed(r[0], r[1], r[2], SGP4Funcs::gstime_SGP4(d + 2451545.), distance,
                     std::hypot(v[0], v[1], v[2]), 0);
    }
    const double g = (357.529 + .98560028 * d) * rad, tilt = (23.439 - .00000036 * d) * rad;
    const double sunLon = (280.459 + .98564736 * d + 1.915 * sin(g) + .020 * sin(2 * g)) * rad;
    double R = 1.00014 - .01671 * cos(g) - .00014 * cos(2 * g);
    double x = R * cos(sunLon), y = R * sin(sunLon), z = 0, solar = 0;
    if (kind == Moon) {
        double l = (218.31645 + 13.17639648 * d) * rad, m = (134.9634 + 13.06499295 * d) * rad,
               f = (93.2721 + 13.22935024 * d) * rad, D = (297.8502 + 12.19074912 * d) * rad;
        l += rad * (6.289 * sin(m) + 1.274 * sin(2 * D - m) + .658 * sin(2 * D) + .214 * sin(2 * m) -
                    .186 * sin(g) - .114 * sin(2 * f) + .059 * sin(2 * D - 2 * m) + .057 * sin(2 * D - g - m) +
                    .053 * sin(2 * D + m) + .046 * sin(2 * D - g));
        double b = rad * (5.128 * sin(f) + .280 * sin(m + f) + .277 * sin(m - f) + .173 * sin(2 * D - f) +
                          .055 * sin(2 * D + f - m) + .046 * sin(2 * D - f - m));
        double km = 385001. - 20905. * cos(m) - 3699. * cos(2 * D - m) - 2956. * cos(2 * D) - 570. * cos(2 * m);
        x = km / au * cos(b) * cos(l);
        y = km / au * cos(b) * sin(l);
        z = km / au * sin(b);
    } else if (kind == Asteroid || kind == Comet) {
        // Osculating conic in the J2000 ecliptic. Hyperbolic mean anomaly never wraps.
        const double elapsed = d + 2451545. + 69.184 / 86400. - tp;
        const double mean = .01720209895 * elapsed / pow(std::abs(a), 1.5);
        double u, v;
        if (e > 1) {
            // From sinh(H) >= H + H^3/6 for H >= 0, start outside the root.
            double H = std::cbrt(6 * mean / e);
            for (int j = 0; j < 25; ++j) {
                const double delta = (e * sinh(H) - H - mean) / (e * cosh(H) - 1);
                H -= delta;
                if (std::abs(delta) < 1e-12)
                    break;
            }
            u = -a * (e - cosh(H));
            v = -a * sqrt(e * e - 1) * sinh(H);
        } else {
            const double M = std::remainder(mean, 360 * rad);
            double E = e < .8 ? M : copysign(180 * rad, M);
            for (int j = 0; j < 25; j++) {
                double delta = (E - e * sin(E) - M) / (1 - e * cos(E));
                E -= delta;
                if (std::abs(delta) < 1e-12)
                    break;
            }
            u = a * (cos(E) - e);
            v = a * sqrt(1 - e * e) * sin(E);
        }
        solar = std::hypot(u, v);
        double A = u * cos(w) - v * sin(w), B = u * sin(w) + v * cos(w);
        double N = node + rad * .01397 * d / 365.25;
        x += A * cos(N) - B * cos(i) * sin(N);
        y += A * sin(N) + B * cos(i) * cos(N);
        z = B * sin(i);
    }
    return fixed(x, y * cos(tilt) - z * sin(tilt), y * sin(tilt) + z * cos(tilt), theta, std::hypot(x, y, z) * au,
                 0, solar);
}
} // namespace sky
