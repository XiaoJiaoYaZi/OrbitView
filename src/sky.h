#pragma once
#include "SGP4.h"
#include <QDateTime>
#include <QJsonObject>
#include <QVector3D>
#include <array>
#include <vector>

namespace sky {
constexpr double rad = 0.017453292519943295, au = 149597870.7, earth = 6371.;
enum Kind { Satellite, Sun, Moon, Comet, Asteroid };
// Each non-Starlink satellite belongs to exactly one category. Starlink has its own layer.
enum Category {
    Station,
    Weather,
    EarthObservation,
    Science,
    Beidou,
    GPS,
    Galileo,
    Glonass,
    Regional,
    Qianfan,
    Hulianwang,
    OneWeb,
    Kuiper,
    Iridium,
    Communication,
    UnknownLow,
    UnknownSync,
    UnknownOther,
    Starlink
};
constexpr int bit(Category id) {
    return 1 << id;
}
constexpr int allCategories = bit(Starlink) - 1;
constexpr int navigation = bit(Beidou) | bit(GPS) | bit(Galileo) | bit(Glonass) | bit(Regional);
constexpr int featured = bit(Station) | bit(Weather) | bit(Science) | navigation;
struct CategoryInfo {
    QString name, section, aliases, icon;
};
const CategoryInfo &categoryInfo(Category category);
struct Position {
    QVector3D direction; // Unit ECEF, X on Greenwich equator, Z north
    double km = 0, speed = 0, solarAu = 0;
    double lon() const { return atan2(direction.y(), direction.x()) / rad; }
    double lat() const { return asin(std::clamp(double(direction.z()), -1., 1.)) / rad; }
};
struct Body {
    Kind kind;
    QString name, id, group;
    double epoch = 0, a = 0, e = 0, i = 0, node = 0, w = 0, tp = 0;
    elsetrec sat{};
    QString designator;
    Category category = UnknownOther;
    QString orbitName() const;
    Position at(double utc) const;
};
// Rotate all samples into the same equatorial frame before projecting an arc.
QString illumination(const Position &satellite, const Position &sun);
double siderealAngle(double utc);
QVector3D rotateZ(QVector3D v, double angle);
constexpr int arcDays = 365, stepsPerDay = 2, halfArc = arcDays * stepsPerDay;
using Arc = std::array<Position, 2 * halfArc + 1>;
Arc equatorialArc(const Body &body, double utc);
struct Fleet {
    std::vector<Body> rows;
    double median = 0;
};
Fleet parse(const QByteArray &csv);
std::vector<Body> bodies();
QByteArray read(QString path);
} // namespace sky
