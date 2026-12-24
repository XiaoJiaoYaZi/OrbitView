#pragma once
#include "SGP4.h"
#include <QDateTime>
#include <QJsonObject>
#include <QVector3D>
#include <vector>

namespace sky {
constexpr double rad = 0.017453292519943295, au = 149597870.7, earth = 6371.;
enum Kind { Satellite, Sun, Moon, Comet, Asteroid };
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
    Position at(double utc) const;
};
struct Fleet {
    std::vector<Body> rows;
    double median = 0;
};
Fleet parse(const QByteArray &csv);
std::vector<Body> bodies();
QByteArray read(QString path);
} // namespace sky
