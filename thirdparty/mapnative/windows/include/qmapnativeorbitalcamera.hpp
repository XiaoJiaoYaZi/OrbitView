#pragma once

#include <QMapNativeTypes>
#include <QImage>
#include <QPointF>
#include <QSizeF>
#include <QVector3D>
#include <memory>

// Qt facade over the engine's Earth-fixed orbital projection. All sizes are logical pixels.
class Q_MAPNATIVE_EXPORT QMapNativeOrbitalCamera {
public:
    QMapNativeOrbitalCamera(double latitude, double longitude, QSizeF viewport, double radius, bool trueRadius);
    // Returns false for invalid or occluded anchors. Offscreen endpoints remain usable for clipping.
    bool project(QVector3D ecefKm, double heightKm, QPointF &pixel) const;
    QVector3D east() const;
    QVector3D north() const;
    QImage frameHeader(QVector3D sunEcef) const;
    static QImage earthAtlas(const QImage &day, const QImage &lightsWater);

private:
    struct Data;
    std::shared_ptr<const Data> data;
};
