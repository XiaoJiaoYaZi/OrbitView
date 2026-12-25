#pragma once
#include "sky.h"
#include <QImage>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
#include <QSGVertexColorMaterial>
#include <memory>

class QQuickWindow;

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

// The native globe is drawn first. Limit the sky to the area outside its limb.
class Galaxy final : public QSGClipNode {
    static constexpr int segments = 256, cells = 96, stride = cells + 1, faceSize = stride * stride;
    QSGGeometry ring{QSGGeometry::defaultAttributes_Point2D(), 2 * (segments + 1)};
    QSGGeometry mesh{QSGGeometry::defaultAttributes_TexturedPoint2D(), 6 * faceSize, 36 * cells *cells};
    std::unique_ptr<QSGTexture> texture;
    QSGTextureMaterial material;
    QSGGeometryNode skyNode;
    std::vector<QVector3D> directions;
    QPointF lastCenter;
    double lastRadius = 0, lastOuter = 0;

  public:
    explicit Galaxy(QQuickWindow *window);
    void project(const View &equatorial, double focal, QSizeF viewport);
};
} // namespace space
