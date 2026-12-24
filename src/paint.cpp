#include "globe.h"
#include <QPainter>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
using namespace sky;
namespace {
int channel(double v) {
    return qBound(0, int(v), 255);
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
constexpr int atlasW = 768, atlasH = 256;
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
    int phase = -2;

    QVector<QSGGeometry::TexturedPoint2D> vertices;

  public:
    QRectF label;
    std::vector<QRectF> names;
    void prepare(QQuickWindow *window, const QString &name, const QImage &moon, double facing, bool showMoon,
                 const std::vector<Body> &objects, int count) {
        vertices.clear();
        int key = qRound(facing * 1000);
        if (texture && title == name && (!showMoon || phase == key))
            return;
        phase = showMoon ? key : -2000;

        title = name;
        QImage tiles(atlasW * 2, atlasH * 2, QImage::Format_ARGB32_Premultiplied);
        tiles.fill(Qt::transparent);
        tiles.setDevicePixelRatio(2);
        QPainter p(&tiles);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        auto pt = sunTile.center();
        glow(p, pt, 78, QColor(255, 141, 15, 128));
        glow(p, pt, 40, QColor(255, 177, 18, 196));
        QRadialGradient g(pt, 18);
        g.setColorAt(0, QColor("#fffdea"));
        g.setColorAt(.8, QColor("#ffdf7b"));
        g.setColorAt(1, QColor("#ffa035"));
        p.setBrush(g);
        p.drawEllipse(pt, 18., 18.);
        for (int flip = 0; showMoon && flip < 2; ++flip) {
            pt = moonTile.center() + QPointF(300 * flip, 0);
            glow(p, pt, 27, QColor(195, 225, 255, 100));
            QImage disc(48, 48, QImage::Format_ARGB32_Premultiplied);
            disc.fill(Qt::transparent);
            double side = sqrt(qMax(0., 1 - facing * facing));
            if (flip)
                side = -side;
            for (int y = 0; y < 48; y++)
                for (int x = 0; x < 48; x++) {
                    double u = (x - 23.5) / 24, v = (23.5 - y) / 24, z2 = 1 - u * u - v * v;
                    if (z2 < 0)
                        continue;
                    double z = sqrt(z2), brightness = .16 + 1.2 * sqrt(qMax(0., facing * z + side * u));
                    int tx = int((.5 + atan2(u, z) / (360 * rad)) * moon.width()),
                        ty = int((.5 - asin(v) / (180 * rad)) * moon.height());
                    QRgb m = moon.pixel(tx, ty);
                    disc.setPixel(x, y,
                                  qRgb(channel(qRed(m) * brightness), channel(qGreen(m) * brightness),
                                       channel(qBlue(m) * brightness + 5)));
                }
            p.drawImage(QRectF(pt.x() - 12, pt.y() - 12, 24, 24), disc);
        }
        pt = cometTile.topLeft() + QPointF(12, 12);
        QLinearGradient tail(pt, pt + QPointF(32, 0));
        tail.setColorAt(0, QColor(97, 255, 209, 222));
        tail.setColorAt(1, QColor(65, 217, 214, 0));
        p.setBrush(tail);
        p.drawPolygon(
            QPolygonF{pt - QPointF(0, 2), pt + QPointF(0, 2), pt + QPointF(32, 5), pt + QPointF(32, -5)});
        glow(p, pt, 10, QColor(58, 255, 202, 200));
        p.setBrush(QColor("#bdffed"));
        p.drawEllipse(pt, 3., 3.);
        pt = rockTile.center();
        glow(p, pt, 11, QColor(243, 145, 82, 120));
        p.setBrush(QColor("#f6a56b"));
        p.drawPolygon(QPolygonF{pt + QPointF(-4, 1), pt + QPointF(-2, -4), pt + QPointF(3, -3), pt + QPointF(4, 2),
                                pt + QPointF(0, 4)});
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
        // Pack the fixed catalogue in the free right-hand strip of the legacy label atlas.
        names.assign(count, {});
        const double strip = moonTile.right() + 300 + 12; // Leave both moon orientations clear.
        int top = 3;
        for (int i = 0; i < count && top + 29 <= atlasH; ++i) {
            if (objects[i].kind == Asteroid)
                continue;
            names[i] = paintLabel(p, {strip, double(top + 12)}, objects[i].name, atlasW, atlasH, 0, true)
                           .adjusted(-1, -1, 1, 1);
            top += 29;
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
    void submit() {
        // The Qt Quick batch renderer can generate 16-bit indices. Split on a quad boundary.
        auto batch = static_cast<Batch *>(firstChild());
        constexpr int limit = 60000;
        for (int i = 0; i < vertices.size(); i += limit) {
            if (!batch)
                batch = new Batch;
            batch->upload(texture, vertices.constData() + i, std::min(limit, int(vertices.size()) - i));
            if (!batch->parent())
                appendChildNode(batch);
            batch = static_cast<Batch *>(batch->nextSibling());
        }
        while (batch) {
            auto next = static_cast<Batch *>(batch->nextSibling());
            removeChildNode(batch);
            delete batch;
            batch = next;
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
    if (r < 2 || visibleIndices.empty()) {
        delete old;
        return nullptr;
    }
    auto node = old ? static_cast<Overlay *>(old) : new Overlay;
    const QMapNativeOrbitalCamera camera(lat, lon, size(), r, actual);
    const auto center = boundingRect().center();
    const double scale = std::min(w, h) * zoom;
    const auto east = camera.east(), north = camera.north();
    auto dot = [](QVector3D v, QVector3D u) { return double(QVector3D::dotProduct(v, u)); };
    auto project = [&](Position pos, Kind kind, QPointF &pt) {
        if (!pos.km)
            return false;
        if (kind == Satellite)
            return camera.project(pos.direction * float(pos.km), qMax(0., pos.km - earth), pt);
        // Distance diagram: retain the camera bearing without foreshortening the radius.
        const QPointF axis(dot(pos.direction, east), -dot(pos.direction, north));
        const double length = std::hypot(axis.x(), axis.y());
        pt = center + (length > 1e-7 ? axis / length : QPointF(1, 0)) * (scale * distanceScale(pos.km));
        return true;
    };
    auto solar = sun();
    node->prepare(window(), selected < 0 ? QString() : objects[selected].name, moon,
                  -dot(solar, positions[1].direction), layers & (1 << Moon), objects, naturalCount);
    if (selected >= 0) {
        QPointF prev;
        bool prevOk = false;
        for (int j = 0; j < int(track.size()); ++j) {
            QPointF pt;
            bool ok = project(track[j], objects[selected].kind, pt);
            // A track crossing the viewing axis changes bearing by 180 degrees.
            if (ok && prevOk && (selected >= naturalCount || QLineF(pt, prev).length() < .06 * scale)) {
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
    for (int j : visibleIndices) {
        const auto &pos = positions[j];
        const Kind kind = j >= naturalCount ? Satellite : objects[j].kind;
        QPointF pt;
        if (!project(pos, kind, pt) || !boundingRect().contains(pt))
            continue;
        hits.push_back({pt, j});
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
            tails.push_back(QRectF(pt, pt + v * 30).normalized().adjusted(-3, -3, 3, 3));
            node->quad(cometTile, pt - v * 12 - side * 12, v * 48, side * 24);
        } else if (kind == Moon)
            node->sprite(moonTile.translated(dot(solar, east) < 0 ? 300 : 0, 0), pt);
        else
            node->sprite(kind == Sun ? sunTile : rockTile, pt);
    }
    if (found) {
        node->sprite(ringTile(selected), mark);
        const double gap = (selected == 0 ? 22 : selected == 1 ? 15 : 9) + 4;
        labelBox = QRectF(QPointF(), node->label.size() - QSizeF(2, 2));
        labelBox.moveLeft(mark.x() + gap);
        if (labelBox.right() > w - 64)
            labelBox.moveRight(mark.x() - gap);
        labelBox.moveLeft(qMax(1., labelBox.left()));
        labelBox.moveTop(qBound(1., mark.y() - labelBox.height() / 2, qMax(1., h - labelBox.height() - 1)));
        node->sprite(node->label, labelBox.center());
    }
    if (overview()) {
        // Reserve the controls, the distance readouts, and all visible natural markers.
        std::vector<QRectF> occupied{{w - 320, 0, 320, 100}, {w - 62, h / 2 - 115, 62, 230}};
        occupied.insert(occupied.end(), tails.begin(), tails.end());
        if (selected >= 0) {
            occupied.emplace_back(18, 18, 270, 200);
            occupied.push_back(labelBox);
        }
        for (double km : {384400., 1.e7, au})
            occupied.emplace_back(w / 2 - 90, h / 2 + scale * distanceScale(km), 180, 22);
        for (auto it = hits.rbegin(); it != hits.rend() && it->index < naturalCount; ++it) {
            const double pad = it->index == 0 ? 25 : it->index == 1 ? 16 : 9;
            occupied.emplace_back(it->center - QPointF(pad, pad), QSizeF(2 * pad, 2 * pad));
        }
        const QRectF safe(8, 8, w - 16, h - 50);
        for (auto it = hits.rbegin(); it != hits.rend() && it->index < naturalCount; ++it) {
            const int i = it->index;
            const auto tile = node->names[i];
            if (i == selected || tile.isEmpty())
                continue;
            const double gap = i == 0 ? 32 : i == 1 ? 22 : 14;
            const double dx = gap + tile.width() / 2, dy = gap + tile.height() / 2;
            for (auto offset : {QPointF(dx, 0), QPointF(-dx, 0), QPointF(0, -dy), QPointF(0, dy), QPointF(dx, -dy),
                                QPointF(-dx, -dy), QPointF(dx, dy), QPointF(-dx, dy)}) {
                QRectF area({}, tile.size());
                area.moveCenter(it->center + offset);
                if (!safe.contains(area) || std::any_of(occupied.begin(), occupied.end(), [&](const QRectF &box) {
                        return area.adjusted(-2, -2, 2, 2).intersects(box);
                    }))
                    continue;
                node->sprite(tile, area.center());
                captions.emplace_back(area, i);
                occupied.push_back(area);
                break;
            }
        }
    }
    node->submit();
    return node;
}
