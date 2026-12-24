#include "globe.h"
#include "space.h"
#include <QPainter>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
#include <QtConcurrentMap>
#include <limits>
using namespace sky;
namespace {
QRectF starTile(int i) {
    return {302. + 12 * i, 90, 10, 10};
}
QRectF lineTile(int i) {
    return {302., 106. + i * 7, 128, 5};
}
void glow(QPainter &p, QPointF pt, double radius, QColor color) {
    QRadialGradient grad(pt, radius);
    grad.setColorAt(0, color);
    color.setAlpha(0);
    grad.setColorAt(1, color);
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawEllipse(pt, radius, radius);
}
// Keep MapNative weather_constellations.cpp's legacy label, in Qt logical pixels.
QRectF paintLabel(QPainter &p, QPointF pt, QString name, double w, double h, double gap, bool secondary = false) {
    QFont font = p.font();
    font.setPixelSize(secondary ? 12 : 13);
    font.setBold(!secondary);
    p.setFont(font);
    QFontMetrics fm(font, p.device());
    QRectF box(0, 0, fm.horizontalAdvance(name) + 14, fm.height() + 6);
    box.moveLeft(pt.x() + gap);
    if (box.right() > w)
        box.moveRight(pt.x() - gap);
    box.moveLeft(qMax(1., box.left()));
    box.moveTop(qBound(1., pt.y() - box.height() / 2, qMax(1., h - box.height() - 1)));
    p.setBrush(QColor(4, 18, 31, 230));
    p.setPen(QPen(QColor(109, 228, 255, secondary ? 60 : 175), 1));
    p.drawRoundedRect(box, 5, 5);
    p.setPen(secondary ? QColor("#bdd6e8") : QColor(Qt::white));
    p.drawText(box, Qt::AlignCenter, name);
    return box;
}

// Atlas coordinates are logical pixels. All overlays, including the track, share one texture.
constexpr int atlasW = 768, atlasH = 550;
const QRectF sunTile(0, 0, 160, 160), moonTile(160, 0, 56, 56), cometTile(218, 0, 48, 24),
    rockTile(218, 26, 24, 24);
const QRectF pathTile(300, 8, 120, 4);
QRectF satelliteTile(int style, int level) {
    return {160. + 26 * style, 58. + 26 * level, 26, 26};
}
QRectF ringTile(int index) {
    return {302. + 48 * std::min(index, 2), 30, 48, 48};
}
class Batch : public QSGGeometryNode {
    QSGGeometry mesh{QSGGeometry::defaultAttributes_TexturedPoint2D(), 0};
    QSGTextureMaterial material;
    // Qt may compare a sibling material while this batch switches to a new atlas.
    std::shared_ptr<QSGTexture> retained;

  public:
    Batch() {
        mesh.setDrawingMode(QSGGeometry::DrawTriangles);
        material.setFiltering(QSGTexture::Linear);
        setGeometry(&mesh);
        setMaterial(&material);
    }
    void upload(const std::shared_ptr<QSGTexture> &atlas, const QSGGeometry::TexturedPoint2D *data, int count) {
        if (retained != atlas) {
            material.setTexture(atlas.get());
            retained = atlas;
            markDirty(DirtyMaterial);
        }
        mesh.allocate(count);
        std::copy_n(data, count, mesh.vertexDataAsTexturedPoint2D());
        markDirty(DirtyGeometry);
    }
};
class Overlay : public QSGNode {
    std::shared_ptr<QSGTexture> texture;
    QString title;
    std::array<std::unique_ptr<space::Sphere>, 2> spheres;
    std::vector<std::pair<int, space::Sphere *>> breaks;
    std::vector<std::unique_ptr<Batch>> batches;
    std::vector<QSGNode *> order;
    // The timeline spans just one hour. Reuse the fixed half-day samples throughout
    // it, connecting each side to the freshly propagated current position.
    using ScaledArc = std::array<QVector3D, 2 * halfArc + 1>;
    std::vector<ScaledArc> arcs;
    double arcStart = -std::numeric_limits<double>::infinity();

    QVector<QSGGeometry::TexturedPoint2D> vertices;

  public:
    QRectF label;
    std::vector<QRectF> names;
    ~Overlay() override { removeAllChildNodes(); }
    void prepareArcs(const Globe &globe, const std::vector<Body> &objects, int count, double start) {
        if (arcStart == start && int(arcs.size()) == count)
            return;
        arcs.resize(count);
        std::vector<int> indices;
        for (int i = 0; i < count; ++i)
            if (objects[i].kind == Comet || objects[i].kind == Asteroid)
                indices.push_back(i);
        QtConcurrent::blockingMap(indices, [&](int i) {
            const auto arc = equatorialArc(objects[i], start);
            std::transform(arc.begin(), arc.end(), arcs[i].begin(),
                           [&](const Position &s) { return s.direction * float(globe.distanceScale(s.km)); });
        });
        arcStart = start;
    }
    const ScaledArc &arc(int i) const { return arcs[i]; }
    void prepare(QQuickWindow *window, const QString &name, const std::vector<Body> &objects, int count) {
        vertices.clear();
        breaks.clear();
        if (texture && title == name)
            return;
        title = name;
        QImage tiles(atlasW * 2, atlasH * 2, QImage::Format_ARGB32_Premultiplied);
        tiles.fill(Qt::transparent);
        tiles.setDevicePixelRatio(2);
        QPainter p(&tiles);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        auto pt = sunTile.center();
        glow(p, pt, 78, QColor(255, 141, 15, 128));
        glow(p, pt, 40, QColor(255, 177, 18, 196));
        glow(p, moonTile.center(), 27, QColor(170, 200, 247, 65));
        const QColor points[] = {{156, 187, 235, 100},
                                 {189, 212, 245, 148},
                                 {213, 227, 255, 186},
                                 {177, 217, 255, 237},
                                 {255, 223, 186, 242}};
        for (int i = 0; i < 5; ++i) {
            const auto c = starTile(i).center();
            if (i > 1)
                glow(p, c, 4.8, QColor(132, 179, 247, i == 2 ? 30 : 75));
            p.setBrush(points[i]);
            const double size = .52 + i * .165;
            p.drawEllipse(c, size, size);
        }
        const QColor lines[] = {{71, 208, 191, 109},
                                {242, 158, 91, 78},
                                {104, 247, 226, 243},
                                {255, 188, 119, 240},
                                {98, 147, 194, 62}};
        for (int i = 0; i < 5; ++i) {
            const auto rect = lineTile(i);
            QLinearGradient ink(rect.topLeft(), rect.topRight());
            auto end = lines[i];
            end.setAlpha(end.alpha() / 6);
            ink.setColorAt(0, lines[i]);
            ink.setColorAt(1, end);
            p.fillRect(rect.adjusted(0, 1.8, 0, -1.8), ink);
        }
        pt = cometTile.topLeft() + QPointF(12, 12);
        QLinearGradient tail(pt, pt + QPointF(32, 0));
        tail.setColorAt(0, QColor(97, 255, 209, 185));
        tail.setColorAt(1, QColor(65, 217, 214, 0));
        p.setBrush(tail);
        p.drawPolygon(
            QPolygonF{pt - QPointF(0, 2), pt + QPointF(0, 2), pt + QPointF(32, 2.6), pt + QPointF(32, -2.6)});
        glow(p, pt, 10, QColor(58, 255, 202, 200));
        p.setBrush(QColor("#bdffed"));
        p.drawEllipse(pt, 3., 3.);
        pt = rockTile.center();
        glow(p, pt, 11, QColor(243, 145, 82, 120));
        p.setBrush(QColor("#f6a56b"));
        p.drawPolygon(QPolygonF{pt + QPointF(-3, 1), pt + QPointF(-1.5, -3), pt + QPointF(2, -2),
                                pt + QPointF(3, 1.5), pt + QPointF(0, 3)});
        const QColor colors[] = {Qt::white, QColor("#60dafa"), QColor("#a999ff"), QColor(101, 181, 255, 152),
                                 QColor(118, 240, 213, 204)};
        const double sizes[] = {1.85, .95, 1.55};
        for (int style = 0; style < 5; ++style)
            for (int level = 0; level < 3; ++level) {
                pt = satelliteTile(style, level).center();
                double size = style == 0 ? 3.9 : sizes[level];
                auto color = colors[style];
                if (!level || !style)
                    glow(p, pt, size * 3, QColor(color.red(), color.green(), color.blue(), 85));
                p.setBrush(color);
                p.drawEllipse(pt, size, size);
            }
        QLinearGradient gradient(pathTile.topLeft(), pathTile.topRight());
        gradient.setColorAt(0, QColor(96, 240, 226, 235));
        gradient.setColorAt(1, QColor(96, 240, 226, 115));
        p.fillRect(pathTile.adjusted(0, 1.175, 0, -1.175), gradient);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#6de4ff"), 1.5));
        for (int j = 0; j < 3; ++j) {
            double radius = j == 0 ? 22 : j == 1 ? 15 : 9;
            p.drawEllipse(ringTile(j).center(), radius, radius);
        }
        if (!name.isEmpty())
            label = paintLabel(p, {4, 205}, name, atlasW, atlasH, 0).adjusted(-1, -1, 1, 1);
        // Five columns of short captions below the sprites and selected label.
        names.assign(count, {});
        for (int i = 0; i < count; ++i) {
            const auto &body = objects[i];
            const auto caption = body.kind == Comet && body.name.contains(" (") ? body.id : body.name;
            const QPointF pos(3 + (i % 5) * 153, 265 + (i / 5) * 29);
            names[i] = paintLabel(p, pos, caption, atlasW, atlasH, 0, true).adjusted(-1, -1, 1, 1);
        }
        p.end();
        texture.reset(window->createTextureFromImage(tiles));
    }
    void quad(QRectF src, QPointF tl, QPointF right, QPointF down) {
        auto a = tl, b = tl + right, c = tl + down, d = b + down;
        float u = src.left() / atlasW, v = src.top() / atlasH, U = src.right() / atlasW, V = src.bottom() / atlasH;
        auto vertex = [&](QPointF xy, float x, float y) { vertices.emplaceBack().set(xy.x(), xy.y(), x, y); };
        vertex(a, u, v);
        vertex(b, U, v);
        vertex(c, u, V);
        vertex(c, u, V);
        vertex(b, U, v);
        vertex(d, U, V);
    }
    void sprite(QRectF src, QPointF center) {
        quad(src, center - QPointF(src.width() / 2, src.height() / 2), {src.width(), 0}, {0, src.height()});
    }
    void sizedSprite(QRectF tile, QPointF center, double factor) {
        const auto size = tile.size() * factor;
        quad(tile, center - QPointF(size.width() / 2, size.height() / 2), {size.width(), 0}, {0, size.height()});
    }
    void line(QPointF a, QPointF b, int style, double fade, double width = 1) {
        const auto d = b - a;
        const auto len = std::hypot(d.x(), d.y());
        if (len < .001)
            return;
        const auto side = QPointF(-d.y(), d.x()) * (2.5 * width / len);
        const auto tile = lineTile(style);
        quad({tile.left() + 1 + 125 * fade, tile.top(), .5, 5}, a - side, d, 2 * side);
    }
    space::Sphere &sphere(int id, const QImage &moon) {
        auto &body = spheres[id];
        if (!body)
            body = std::make_unique<space::Sphere>(id == 1 ? moon : QImage());
        breaks.emplace_back(int(vertices.size()), body.get());
        return *body;
    }
    void submit() {
        // Keep the surfaces interleaved in depth order without recreating buffers on pan.
        std::vector<QSGNode *> next;
        int first = 0, index = 0;
        breaks.emplace_back(int(vertices.size()), nullptr);
        for (auto [end, sphere] : breaks) {
            while (first < end) {
                if (index == int(batches.size())) {
                    auto &batch = batches.emplace_back(std::make_unique<Batch>());
                    batch->setFlag(OwnedByParent, false);
                }
                auto batch = batches[index++].get();
                const int length = std::min(60000, end - first);
                batch->upload(texture, vertices.constData() + first, length);
                next.push_back(batch);
                first += length;
            }
            if (sphere)
                next.push_back(sphere);
        }
        if (next != order) {
            removeAllChildNodes();
            for (auto n : next)
                appendChildNode(n);
            order = std::move(next);
        }
    }
};
} // namespace
// Fraction of the short edge at overview zoom. Continuous at both reference distances.
double Globe::distanceScale(double km) const {
    constexpr double lunar = 384400.;
    if (km <= lunar)
        return .185 * std::sqrt(std::max(0., km) / lunar);
    if (km <= au)
        return .185 + .175 * std::log(km / lunar) / std::log(au / lunar);
    return .36 + .085 * std::tanh(std::log(km / au) / 2.);
}
QSGNode *Globe::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    const double w = width(), h = height(), r = radiusScale() * std::min(w, h);
    hits.clear();
    labelBox = {};
    captions.clear();
    if (r < 2) {
        delete old;
        return nullptr;
    }
    auto node = old ? static_cast<Overlay *>(old) : new Overlay;
    const QMapNativeOrbitalCamera camera(lat, lon, size(), r, actual);
    const auto center = boundingRect().center();
    const double scale = std::min(w, h) * zoom;
    const auto east = camera.east(), north = camera.north();
    auto dot = [](QVector3D v, QVector3D u) { return double(QVector3D::dotProduct(v, u)); };
    const space::View view{east, north, QVector3D::crossProduct(east, north), center, r};
    const double utc = start + offset, angle = siderealAngle(utc);
    const auto solar = sun();
    node->prepare(window(), selected < 0 ? QString() : objects[selected].name, objects, naturalCount);
    const auto skyEast = rotateZ(east, angle), skyNorth = rotateZ(north, angle), skyEye = rotateZ(view.eye, angle);
    // Background rays are anchored in equatorial space.
    const double focal = .87 * std::min(w, h) * std::pow(zoom, .16);
    for (const auto &star : space::starField()) {
        const double z = -dot(star.direction, skyEye);
        if (z <= .05)
            continue;
        const auto delta = QPointF(dot(star.direction, skyEast), -dot(star.direction, skyNorth)) * (focal / z);
        if (std::abs(delta.x()) > w / 2 + 4 || std::abs(delta.y()) > h / 2 + 4 ||
            QPointF::dotProduct(delta, delta) < (r + 3) * (r + 3))
            continue;
        node->sprite(starTile(star.style), center + delta);
    }
    auto project = [&](const Position &pos, Kind kind, QPointF &pt) {
        if (!pos.km)
            return false;
        if (kind == Satellite)
            return camera.project(pos.direction * float(pos.km), qMax(0., pos.km - earth), pt);
        const auto delta = view.offset(pos.direction) * (scale * distanceScale(pos.km));
        pt = center + delta;
        return !view.blocked(delta, view.depth(pos.direction));
    };
    // Clip a far-side segment at the projected Earth limb, including crossings
    // for which both endpoints lie outside the Earth disc.
    auto stroke = [&](QPointF a, QPointF b, double depth, int style, double fade, double width) {
        if (!QRectF(a, b).normalized().adjusted(-2, -2, 2, 2).intersects(boundingRect()))
            return;
        if (depth < 0) {
            const auto d = b - a, u = a - center;
            const auto norm = QPointF::dotProduct(d, d);
            if (norm < 1.e-6)
                return;
            const auto t = -QPointF::dotProduct(u, d) / norm;
            const auto nearest = u + t * d;
            const auto margin = r * r - QPointF::dotProduct(nearest, nearest);
            if (margin > 0) {
                const double span = sqrt(margin / norm);
                if (t + span > 0 && t - span < 1) {
                    if (t - span > 0)
                        node->line(a, a + (t - span) * d, style, fade, width);
                    if (t + span < 1)
                        node->line(a + (t + span) * d, b, style, fade, width);
                    return;
                }
            }
        }
        node->line(a, b, style, fade, width);
    };
    if (overview() && (layers & 30)) {
        // Reference circles lie in the ecliptic, so their apparent tilt follows the globe.
        const QVector3D axis(0, .91748f, .39778f);
        const auto x = QPointF(skyEast.x(), -skyNorth.x()), y = QPointF(dot(axis, skyEast), -dot(axis, skyNorth));
        for (double km : {384400., 1.e7, au}) {
            const double radius = scale * distanceScale(km);
            auto prev = center + x * radius;
            for (int i = 1; i <= 180; ++i) {
                const double a = 2 * i * rad;
                const auto next = center + (x * cos(a) + y * sin(a)) * radius;
                const auto z = skyEye.x() * cos(a) + dot(axis, skyEye) * sin(a);
                stroke(prev, next, z, 4, z < 0 ? .6 : .18, .8);
                prev = next;
            }
        }
    }
    if (showTrails && (layers & 24)) {
        node->prepareArcs(*this, objects, naturalCount, start);
        const int steps = spanDays * stepsPerDay;
        for (int j = 0; j < naturalCount; ++j) {
            const auto &body = objects[j];
            if ((body.kind != Comet && body.kind != Asteroid) || !enabled(j))
                continue;
            const auto &arc = node->arc(j);
            const auto &now = positions[j];
            for (int sign : {-1, 1}) {
                auto last = center + view.offset(now.direction) * (scale * distanceScale(now.km));
                double phase = 0;
                for (int i = 1; i <= steps; ++i) {
                    const auto &s = arc[halfArc + sign * i];
                    const auto pt = center + QPointF(dot(s, skyEast), -dot(s, skyNorth)) * scale;
                    const auto delta = pt - last;
                    if (i < steps && QPointF::dotProduct(delta, delta) < 2.25)
                        continue;
                    const auto z = dot(s, skyEye);
                    const int style = (j == selected ? 2 : 0) + (body.kind == Asteroid);
                    const double fade = .78 * i / steps + (z < 0 ? .18 : 0);
                    const double width = j == selected ? 1.35 : .92;
                    if (sign > 0)
                        stroke(last, pt, z, style, fade, width);
                    else {
                        const double length = QLineF(last, pt).length();
                        if (!QRectF(last, pt).normalized().adjusted(-2, -2, 2, 2).intersects(boundingRect())) {
                            phase = std::fmod(phase + length, 7.);
                            last = pt;
                            continue;
                        }
                        for (double at = 0; at < length;) {
                            const double step = std::min(length - at, (phase < 4 ? 4 : 7) - phase);
                            if (phase < 4)
                                stroke(last + (pt - last) * (at / length),
                                       last + (pt - last) * ((at + step) / length), z, style, fade, width);
                            at += step;
                            phase += step;
                            if (phase >= 7 - 1.e-8)
                                phase = 0;
                        }
                    }
                    last = pt;
                }
            }
        }
    }
    if (selected >= naturalCount) {
        QPointF prev;
        bool prevOk = false;
        for (int j = 0; j < int(track.size()); ++j) {
            QPointF pt;
            bool ok = project(track[j], objects[selected].kind, pt);
            if (ok && prevOk) {
                QPointF along = pt - prev;
                QPointF side = QVector2D(-along.y(), along.x()).normalized().toPointF() * 2;
                node->quad({pathTile.left() + j - .75, pathTile.top(), .5, 4}, prev - side, along, side * 2);
            }
            prev = pt;
            prevOk = ok;
        }
    }
    const int level = group == 0 ? 0 : group == 1 ? 1 : 2;
    std::vector<QRectF> tails;
    QPointF mark;
    bool found = false;
    std::vector<int> natural;
    for (int j = 0; j < naturalCount; ++j)
        if (enabled(j))
            natural.push_back(j);
    auto depth = [&](int i) { return view.depth(positions[i].direction) * distanceScale(positions[i].km); };
    std::sort(natural.begin(), natural.end(), [&](int a, int b) { return depth(a) < depth(b); });
    const auto front = std::partition_point(natural.begin(), natural.end(), [&](int i) { return depth(i) < 0; });
    const int rear = int(front - natural.begin());
    auto surfaceRadius = [&](int i) {
        return (i == 0 ? 25. : 18.) * std::clamp(std::min(w, h) / 780., .88, 1.45) *
               std::clamp(std::pow(zoom, .47), .8, 3.) * (1 + .48 * depth(i));
    };
    for (int k = 0; k < int(visibleIndices.size()); ++k) {
        const int j = k < rear                    ? natural[k]
                      : k < rear + satelliteCount ? visibleIndices[k - rear]
                                                  : natural[k - satelliteCount];
        const auto &pos = positions[j];
        const Kind kind = objects[j].kind;
        QPointF pt;
        bool visible = project(pos, kind, pt);
        const bool sphere = kind == Moon || kind == Sun;
        if (sphere && pos.km) {
            const double radius = surfaceRadius(j), z = depth(j);
            const auto distance = QLineF(pt, center).length();
            const bool exposed = z >= 0 || distance > r + radius;
            if ((z >= 0 || distance + radius > r) &&
                boundingRect().adjusted(-radius * 4, -radius * 4, radius * 4, radius * 4).contains(pt)) {
                if (exposed)
                    node->sizedSprite(j == 0 ? sunTile : moonTile, pt, radius / (j == 0 ? 22. : 15.));
                const auto light = (solar * float(positions[0].km) - pos.direction * float(pos.km)).normalized();
                node->sphere(j, moon).project(view, pt, radius, z, light, pos.direction, utc);
            }
        }
        if (!visible || !boundingRect().contains(pt))
            continue;
        // A nearer opaque sphere covers the previously submitted objects beneath it.
        if (sphere) {
            const auto radius = surfaceRadius(j);
            const auto covered = [&](QPointF p) {
                const auto d = p - pt;
                return QPointF::dotProduct(d, d) < radius * radius;
            };
            hits.erase(
                std::remove_if(hits.begin(), hits.end(), [&](const Hit &hit) { return covered(hit.center); }),
                hits.end());
            if (found && covered(mark))
                found = false;
        }
        hits.push_back({pt, j, sphere ? surfaceRadius(j) : 12.});
        if (j == selected) {
            mark = pt;
            found = true;
        }
        if (kind == Satellite) {
            const int density = overview() || styles[j] == 3 ? 1 : level;
            auto tile = satelliteTile(styles[j], density);
            // Dense groups only need a few pixels of the transparent tile.
            if (density && styles[j])
                tile = tile.adjusted(10, 10, -10, -10);
            node->sprite(tile, pt);
        } else if (kind == Comet) {
            auto tail = pos.direction * float(pos.km) - solar * float(positions[0].km);
            auto v = QVector2D(dot(tail, east), -dot(tail, north)).normalized().toPointF();
            QPointF side(-v.y(), v.x());
            tails.push_back(QRectF(pt, pt + v * 23).normalized().adjusted(-3, -3, 3, 3));
            node->quad(cometTile, pt - v * 9 - side * 9, v * 36, side * 18);
        } else if (kind == Asteroid)
            node->sprite(rockTile, pt);
    }
    if (found) {
        const double radius = selected < 2 ? surfaceRadius(selected) + 4 : 9;
        const auto tile = ringTile(selected);
        node->sizedSprite(tile, mark, radius / (selected == 0 ? 22 : selected == 1 ? 15 : 9));
        const double gap = radius + 4;
        labelBox = QRectF(QPointF(), node->label.size() - QSizeF(2, 2));
        labelBox.moveLeft(mark.x() + gap);
        const bool coversSphere = std::any_of(hits.cbegin(), hits.cend(), [&](const Hit &hit) {
            if (hit.index >= 2 || hit.index == selected)
                return false;
            const double pad = hit.radius + 5;
            return QRectF(hit.center - QPointF(pad, pad), QSizeF(2 * pad, 2 * pad))
                .intersects(QRectF(labelBox.left(), mark.y() - labelBox.height() / 2, labelBox.width(),
                                   labelBox.height()));
        });
        if (labelBox.right() > w - 64 || (coversSphere && mark.x() > labelBox.width() + gap))
            labelBox.moveRight(mark.x() - gap);
        labelBox.moveLeft(qMax(1., labelBox.left()));
        labelBox.moveTop(qBound(1., mark.y() - labelBox.height() / 2, qMax(1., h - labelBox.height() - 1)));
        node->sprite(node->label, labelBox.center());
    }
    if (overview()) {
        // Reserve the controls, the distance readouts, and all visible natural markers.
        std::vector<QRectF> occupied{{w - 410, 0, 410, 100}, {w - 62, h / 2 - 115, 62, 230}};
        const auto keepClear = r + 10;
        occupied.emplace_back(center - QPointF(keepClear, keepClear), QSizeF(2 * keepClear, 2 * keepClear));
        occupied.insert(occupied.end(), tails.begin(), tails.end());
        if (selected >= 0) {
            occupied.push_back(cardBounds.adjusted(-5, -5, 5, 5));
            occupied.push_back(labelBox);
        }
        for (const auto &hit : hits) {
            if (hit.index >= naturalCount)
                continue;
            const double pad = hit.index < 2 ? surfaceRadius(hit.index) + 4 : 9;
            occupied.emplace_back(hit.center - QPointF(pad, pad), QSizeF(2 * pad, 2 * pad));
        }
        const QRectF safe(8, 8, w - 16, h - 70);
        std::vector<Hit> labels;
        for (auto it = hits.rbegin(); it != hits.rend(); ++it)
            if (it->index < naturalCount)
                labels.push_back(*it);
        // A stable catalogue priority avoids changing names whenever two depths cross.
        std::sort(labels.begin(), labels.end(), [](const Hit &a, const Hit &b) { return a.index < b.index; });
        int remaining[] = {0, 1, 1, std::clamp(int(h / 110), 4, 10), std::clamp(int(h / 160), 3, 7)};
        for (const auto &hit : labels) {
            const int i = hit.index;
            auto &limit = remaining[objects[i].kind];
            if (!limit)
                continue;
            const auto tile = node->names[i];
            if (i == selected || tile.isEmpty())
                continue;
            const double gap = i < 2 ? surfaceRadius(i) + 10 : 14;
            const double dx = gap + tile.width() / 2, dy = gap + tile.height() / 2;
            for (auto offset : {QPointF(dx, 0), QPointF(-dx, 0), QPointF(0, -dy), QPointF(0, dy), QPointF(dx, -dy),
                                QPointF(-dx, -dy), QPointF(dx, dy), QPointF(-dx, dy)}) {
                QRectF area({}, tile.size());
                area.moveCenter(hit.center + offset);
                if (!safe.contains(area) || std::any_of(occupied.begin(), occupied.end(), [&](const QRectF &box) {
                        return area.adjusted(-2, -2, 2, 2).intersects(box);
                    }))
                    continue;
                node->sprite(tile, area.center());
                captions.emplace_back(area, i);
                --limit;
                occupied.push_back(area.adjusted(-12, -12, 12, 12));
                break;
            }
        }
    }
    node->submit();
    return node;
}
