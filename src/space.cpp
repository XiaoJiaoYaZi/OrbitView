#include "space.h"
#include <QQuickWindow>
#include <random>
using namespace sky;
namespace space {
Galaxy::Galaxy(QQuickWindow *window) {
    setFlag(OwnedByParent, false);
    ring.setDrawingMode(QSGGeometry::DrawTriangleStrip);
    setGeometry(&ring);
    texture.reset(window->createTextureFromImage(QImage(":/assets/galaxy.jpg"), QQuickWindow::TextureHasMipmaps));
    material.setTexture(texture.get());
    material.setFiltering(QSGTexture::Linear);
    material.setMipmapFiltering(QSGTexture::Linear);
    mesh.setDrawingMode(QSGGeometry::DrawTriangles);
    mesh.setVertexDataPattern(QSGGeometry::StreamPattern);
    mesh.setIndexDataPattern(QSGGeometry::StreamPattern);
    skyNode.setFlag(OwnedByParent, false);
    skyNode.setGeometry(&mesh);
    skyNode.setMaterial(&material);
    appendChildNode(&skyNode);

    // The six padded tiles share directions along each edge (see tools/galaxy.py).
    // A cube avoids longitude singularities and stretched stars near the poles.
    constexpr float inset = 8.f / 1360;
    directions.reserve(mesh.vertexCount());
    auto *points = mesh.vertexDataAsTexturedPoint2D();
    for (int face = 0; face < 6; ++face) {
        for (int j = 0; j <= cells; ++j) {
            for (int i = 0; i <= cells; ++i) {
                QVector3D direction;
                direction[face % 3] = face < 3 ? 1.f : -1.f;
                direction[(face + 1) % 3] = float(2 * i - cells) / cells;
                direction[(face + 2) % 3] = float(2 * j - cells) / cells;
                directions.push_back(direction.normalized());
                const float u = inset + (1 - 2 * inset) * i / cells;
                const float v = inset + (1 - 2 * inset) * j / cells;
                (points++)->set(0, 0, (face % 3 + u) / 3, (face / 3 + v) / 2);
            }
        }
    }
}

void Galaxy::project(const View &v, double focal, QSizeF viewport) {
    const double outer = std::hypot(std::max(v.center.x(), viewport.width() - v.center.x()),
                                    std::max(v.center.y(), viewport.height() - v.center.y())) +
                         2.;
    const double inner = v.earthRadius + 1.5;
    if (lastRadius != inner || lastOuter != outer || lastCenter != v.center) {
        lastOuter = outer;
        auto *out = ring.vertexDataAsPoint2D();
        for (int i = 0; i <= segments; ++i) {
            const double a = i * 360. * rad / segments;
            for (double r : {std::min(inner, outer), outer})
                (out++)->set(v.center.x() + r * cos(a), v.center.y() + r * sin(a));
        }
        lastCenter = v.center;
        lastRadius = inner;
        markDirty(DirtyGeometry);
    }
    // Skip the far hemisphere and keep a margin wider than one cell diagonal
    // around the corners of the viewport, including during animated zoom.
    const double near = std::max(.001, focal / std::hypot(focal, outer) - .04);
    auto *points = mesh.vertexDataAsTexturedPoint2D();
    auto *indices = mesh.indexDataAsUShort();
    int count = 0;
    static_assert(6 * faceSize <= 65536);
    std::array<bool, 2 * stride> visible;
    if (inner < outer) {
        for (int i = 0; i < mesh.vertexCount(); ++i) {
            const auto d = directions[i];
            const double z = -v.depth(d);
            auto &pt = points[i];
            visible[i % visible.size()] = z >= near;
            if (z < near)
                continue;
            const auto screen = v.center + v.offset(d) * (focal / z);
            pt.x = screen.x();
            pt.y = screen.y();
            if (i % faceSize < stride || i % stride == 0 || !visible[(i - 1) % visible.size()] ||
                !visible[(i - stride) % visible.size()] || !visible[(i - stride - 1) % visible.size()])
                continue;
            for (int k : {i - stride - 1, i - stride, i, i, i - 1, i - stride - 1})
                indices[count++] = k;
        }
    }
#if QT_VERSION >= QT_VERSION_CHECK(6,10,0)
    mesh.setIndexCount(count);
#else
    // Qt 6.8 uses the allocated index count. Pad with degenerate triangles.
    std::fill(indices+count, indices+mesh.indexCount(), 0);
#endif
    mesh.markVertexDataDirty();
    mesh.markIndexDataDirty();
    skyNode.markDirty(DirtyGeometry);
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
#if QT_VERSION >= QT_VERSION_CHECK(6,10,0)
    mesh.setIndexCount(used);
#else
    // Qt 6.8 uses the allocated index count. Pad with degenerate triangles.
    std::fill(indices+used, indices+mesh.indexCount(), 0);
#endif
    mesh.markVertexDataDirty();
    mesh.markIndexDataDirty();
    markDirty(DirtyGeometry);
}
} // namespace space
