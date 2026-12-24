#include "space.h"
#include <random>
using namespace sky;
namespace space {
const std::vector<Star> &starField() {
    // Synthetic sky, seeded once. Mix a uniform sphere with a faint inclined band.
    static const auto stars = [] {
        std::mt19937 random(72419);
        auto unit = [&] { return random() / 4294967296.; };
        std::vector<Star> result;
        for (int i = 0; i < 13500; ++i) {
            const auto az = unit() * 360 * rad;
            double z = unit() * 2 - 1;
            if (i >= 9500)
                z = (unit() + unit() + unit() - 1.5) * .28;
            const auto l = sqrt(1 - z * z);
            QVector3D d(l * cos(az), l * sin(az), z);
            if (i >= 9500)
                d = QVector3D(d.x(), .5 * d.y() - .8660254 * d.z(), .8660254 * d.y() + .5 * d.z());
            const double m = unit();
            result.push_back({d, i >= 9500 ? 0 : m < .56 ? 0 : m < .85 ? 1 : m < .98 ? 2 : m < .995 ? 3 : 4});
        }
        return result;
    }();
    return stars;
}
Sphere::Sphere(const QImage &surface) : lunar(!surface.isNull()) {
    setFlag(OwnedByParent, false);
    mesh.setDrawingMode(QSGGeometry::DrawTriangles);
    mesh.setVertexDataPattern(QSGGeometry::StreamPattern);
    mesh.setIndexDataPattern(QSGGeometry::StreamPattern);
    setGeometry(&mesh);
    setMaterial(&colors);
    std::mt19937 noise(77);
    const auto texture =
        lunar ? surface.scaled(columns, rows + 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation) : QImage();
    samples.reserve(columns * (rows + 1));
    for (int y = 0; y <= rows; y++) {
        const double b = (.5 - double(y) / rows) * 180 * rad;
        for (int x = 0; x < columns; x++) {
            const double l = (double(x) / columns - .5) * 360 * rad;
            QVector3D n(cos(b) * cos(l), cos(b) * sin(l), sin(b));
            // Solar granulation is illustrative and fixed to the rotating surface.
            float brightness =
                lunar ? std::clamp((qGray(texture.pixel(x, y)) - 105.f) * 1.45f + 134.f, 60.f, 242.f)
                      : 0.82 + .22 * (noise() / 4294967296.) + .06 * sin(17 * l + 5 * sin(9 * b)) * cos(13 * b);
            samples.push_back({n, brightness});
        }
    }
}
void Sphere::project(const View &v, QPointF center, double radius, double depth, QVector3D light,
                     QVector3D direction, double utc) {
    // Use an approximate ecliptic pole. The lunar prime meridian faces Earth.
    const auto pole = rotateZ({0, -.39778f, .91748f}, -siderealAngle(utc));
    const auto base = lunar ? -direction : rotateZ({1, 0, 0}, -siderealAngle(utc));
    auto y = QVector3D::crossProduct(pole, base).normalized();
    auto x = lunar ? base : QVector3D::crossProduct(y, pole).normalized();
    const auto z = QVector3D::crossProduct(x, y).normalized();
    if (!lunar) {
        const double a = std::remainder(utc / 86400., 25.38) * 360 * rad / 25.38;
        const auto meridian = x * float(cos(a)) + y * float(sin(a));
        y = QVector3D::crossProduct(z, meridian);
        x = meridian;
    }
    auto local = [&](QVector3D d) {
        return QVector3D(QVector3D::dotProduct(d, x), QVector3D::dotProduct(d, y), QVector3D::dotProduct(d, z));
    };
    const auto east = local(v.east), north = local(v.north), eye = local(v.eye), sun = local(light);
    auto *out = mesh.vertexDataAsColoredPoint2D();
    auto *indices = mesh.indexDataAsUShort();
    int used = 0;
    const auto delta = center - v.center;
    const bool clip = depth < 0 && std::hypot(delta.x(), delta.y()) < v.earthRadius + radius + 1;
    const auto chan = [](float c) { return static_cast<uchar>(std::clamp(c, 0.f, 255.f)); };
    for (int i = 0; i < int(samples.size()); ++i) {
        const auto &s = samples[i];
        const float front = QVector3D::dotProduct(s.normal, eye);
        if (front < -.055f) {
            out[i].set(0, 0, 0, 0, 0, 0);
            continue;
        }
        const auto p =
            center +
            QPointF(QVector3D::dotProduct(s.normal, east), -QVector3D::dotProduct(s.normal, north)) * radius;
        float alpha = std::clamp(front * front * float(radius) * .65f + .42f, 0.f, 1.f);
        if (front < 0)
            alpha = 0;
        if (clip)
            alpha *= std::clamp(float(std::hypot(p.x() - v.center.x(), p.y() - v.center.y()) - v.earthRadius + .5),
                                0.f, 1.f);
        float red, green, blue;
        if (lunar) {
            const float f = std::sqrt(std::max(0.f, QVector3D::dotProduct(s.normal, sun)));
            const float day = s.albedo * (.135f + 1.08f * f);
            red = day;
            green = day + 3;
            blue = day + 12 - 16 * f;
        } else {
            const float f = s.albedo * (.22f + .78f * std::max(0.f, front));
            red = 255;
            green = 69 + 170 * f;
            blue = 6 + 138 * f * f;
        }
        out[i].set(p.x(), p.y(), chan(alpha * std::min(red, 255.f)), chan(alpha * std::min(green, 255.f)),
                   chan(alpha * std::min(blue, 255.f)), chan(alpha * 255));
    }
    auto triangle = [&](int a, int b, int c) {
        if (!out[a].a && !out[b].a && !out[c].a)
            return;
        indices[used++] = a;
        indices[used++] = b;
        indices[used++] = c;
    };
    for (int i = 0; i < rows * columns; ++i) {
        const int j = (i + 1) % columns == 0 ? i + 1 - columns : i + 1;
        triangle(i, j, i + columns);
        triangle(j, j + columns, i + columns);
    }
    mesh.setIndexCount(used);
    mesh.markVertexDataDirty();
    mesh.markIndexDataDirty();
    markDirty(DirtyGeometry);
}
} // namespace space
