#pragma once
#include "sky.h"
#include <QImage>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

namespace space {
struct View {
    QVector3D east, north, eye;
    QPointF center;
    double earthRadius;
    QPointF offset(QVector3D direction) const {
        return {QVector3D::dotProduct(direction, east), -QVector3D::dotProduct(direction, north)};
    }
    double depth(QVector3D direction) const { return QVector3D::dotProduct(direction, eye); }
    bool blocked(QPointF delta, double z) const {
        return z < 0 && QPointF::dotProduct(delta, delta) < earthRadius * earthRadius;
    }
};
// A textured sphere in world space. Project the visible triangles into the same
// orthographic basis as MapNative, using Qt Quick's built-in colour material.
class Sphere final : public QSGGeometryNode {
    struct Sample {
        QVector3D normal;
        float albedo;
    };
    static constexpr int columns = 192, rows = 96;
    std::vector<Sample> samples;
    QSGGeometry mesh{QSGGeometry::defaultAttributes_ColoredPoint2D(), columns *(rows + 1), 6 * columns *rows};
    QSGVertexColorMaterial colors;
    bool lunar;

  public:
    explicit Sphere(const QImage &surface);
    void project(const View &view, QPointF center, double radius, double depth, QVector3D light,
                 QVector3D direction, double utc);
};
struct Star {
    QVector3D direction;
    int style;
};
const std::vector<Star> &starField();
} // namespace space
