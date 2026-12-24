#include "globe.h"
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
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
QRectF paintLabel(QPainter &p, QPointF pt, QString name, double w, double h, double gap) {
    QFont font = p.font();
    font.setPixelSize(13);
    font.setBold(true);
    p.setFont(font);
    QFontMetrics fm(font, p.device());
    QRectF box(0, 0, fm.horizontalAdvance(name) + 14, fm.height() + 6);
    box.moveLeft(pt.x() + gap);
    if (box.right() > w)
        box.moveRight(pt.x() - gap);
    box.moveLeft(qMax(1., box.left()));
    box.moveTop(qBound(1., pt.y() - box.height() / 2, qMax(1., h - box.height() - 1)));
    p.setBrush(QColor(4, 18, 31, 230));
    p.setPen(QPen(QColor(109, 228, 255, 175), 1));
    p.drawRoundedRect(box, 5, 5);
    p.setPen(Qt::white);
    p.drawText(box, Qt::AlignCenter, name);
    return box;
}
} // namespace
void Globe::earthImage(int r, QVector3D sun, QVector3D east, QVector3D north, QVector3D eye) {
    if (earthDisc.width() == 2 * r && cachedAxis == eye && (sun - cachedSun).length() < .002)
        return;
    cachedAxis = eye;
    cachedSun = sun;
    earthDisc = QImage(2 * r, 2 * r, QImage::Format_ARGB32_Premultiplied);
    earthDisc.fill(Qt::transparent);
    for (int j = 0; j < 2 * r; ++j) {
        auto out = reinterpret_cast<QRgb *>(earthDisc.scanLine(j));
        const double y = 1. - (j + .5) / r;
        for (int k = 0; k < 2 * r; ++k) {
            double x = (k + .5) / r - 1, z2 = 1 - x * x - y * y;
            if (z2 <= 0)
                continue;
            double z = sqrt(z2);
            auto n = eye * float(z) + east * float(x) + north * float(y);
            double u = .5 + atan2(n.y(), n.x()) / (360 * rad),
                   v = .5 - asin(qBound(-1.f, n.z(), 1.f)) / (180 * rad);
            auto texel = [&](const QImage &im) {
                auto line = reinterpret_cast<const QRgb *>(
                    im.constScanLine(std::min(im.height() - 1, int(v * im.height()))));
                return line[std::min(im.width() - 1, int(u * im.width()))];
            };
            auto a = texel(day), b = texel(night);
            double light = QVector3D::dotProduct(n, sun);
            double mix = qBound(0., .5 + light * 4.5, 1.);
            mix = mix * mix * (3 - 2 * mix);
            double intensity = .135 + mix * (.36 + .71 * sqrt(qMax(0., light)));
            double lights = (1 - mix) * (qRed(b) * 1.35 + qBlue(b) * .68);
            double edge = (1 - z) * (1 - z) * (.36 + mix * .64), sea = qGreen(b) / 255.;
            double haze = (.17 + .83 * mix) * sea;
            out[k] = qRgb(channel(4 + qRed(a) * intensity + lights + edge * 64),
                          channel(10 + qGreen(a) * intensity + lights * .78 + edge * 151 + haze * 23),
                          channel(21 + qBlue(a) * intensity + lights * .46 + edge * 236 + haze * 55));
        }
    }
}
void Globe::paint(QPainter *p) {
    const double w = width(), h = height(), r = zoom * std::min(w, h) * (actual ? .12 : .302);
    if (r < 2 || positions.empty())
        return;
    p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p->fillRect(boundingRect(), QColor("#030918"));
    p->setOpacity(.6);
    p->drawImage(boundingRect(), stars);
    p->setOpacity(1);
    QPointF c(w / 2, h / 2);
    const double a = lon * rad, b = lat * rad;
    QVector3D eye(cos(b) * cos(a), cos(b) * sin(a), sin(b)), east(-sin(a), cos(a), 0),
        north = QVector3D::crossProduct(eye, east);
    const auto sun = positions[0].direction;
    QRadialGradient halo(c, r * 1.23);
    halo.setColorAt(0, QColor(20, 82, 178, 110));
    halo.setColorAt(.77, QColor(36, 104, 220, 82));
    halo.setColorAt(.81, QColor(65, 168, 255, 146));
    halo.setColorAt(.835, QColor(30, 112, 228, 68));
    halo.setColorAt(1, QColor(19, 69, 167, 0));
    p->setPen(Qt::NoPen);
    p->setBrush(halo);
    p->drawEllipse(c, r * 1.23, r * 1.23);
    earthImage(qBound(2, qRound(r * 1.45), 780), sun, east, north, eye);
    p->drawImage(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), earthDisc);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor(131, 208, 255, 155), 1.1));
    p->drawEllipse(c, r, r);
    auto dot = [](QVector3D v, QVector3D u) { return double(QVector3D::dotProduct(v, u)); };
    auto project = [&](Position pos, Kind kind, QPointF &pt) {
        if (!pos.km)
            return false;
        double radius = kind == Satellite
                            ? (actual ? pos.km / earth : 1 + .21 * log1p(qMax(0., pos.km - earth) / 650.))
                            : (kind == Moon  ? 1.33
                               : kind == Sun ? 1.49
                                             : 1.38 + .083 * log1p(pos.km / au));
        double x = dot(pos.direction, east) * radius, y = -dot(pos.direction, north) * radius;
        pt = c + QPointF(x * r, y * r);
        return dot(pos.direction, eye) >= 0 || x * x + y * y >= 1;
    };
    hits.clear();
    labelBox = {};
    if (selected >= 0) {
        auto &target = objects[selected];
        QPointF prev;
        bool prevOk = false;
        for (int j = 0; j <= 120; j++) {
            QPointF pt;
            bool ok = project(target.at(start + offset + 30 * j), target.kind, pt);
            if (ok && prevOk) {
                p->setPen(QPen(QColor(96, 240, 226, 235 - j), 1.65));
                p->drawLine(prev, pt);
            }
            prev = pt;
            prevOk = ok;
        }
    }
    QPointF mark;
    bool found = false;
    for (int j = int(objects.size()) - 1; j >= 0; --j) {
        if (!enabled(j))
            continue;
        auto &o = objects[j];
        auto pos = positions[j];
        QPointF pt;
        if (!project(pos, o.kind, pt) || !boundingRect().contains(pt))
            continue;
        hits.push_back({pt, j});
        if (selected == j) {
            mark = pt;
            found = true;
        }
        p->setPen(Qt::NoPen);
        if (o.kind == Satellite) {
            bool station = o.group == "空间站";
            double size = station ? 3.9 : group == 0 ? 1.85 : group == 1 || group == 3 ? .95 : 1.55;
            QColor color = station             ? QColor("#ffffff")
                           : o.group == "导航" ? QColor("#60dafa")
                           : o.group == "气象" ? QColor("#a999ff")
                           : o.group == "星链" ? QColor(101, 181, 255, 152)
                                               : QColor(118, 240, 213, 204);
            if (group == 0 || station)
                glow(*p, pt, size * 3, QColor(color.red(), color.green(), color.blue(), 85));
            p->setBrush(color);
            p->drawEllipse(pt, size, size);
        } else if (o.kind == Sun) {
            glow(*p, pt, 78, QColor(255, 141, 15, 128));
            glow(*p, pt, 40, QColor(255, 177, 18, 196));
            QRadialGradient g(pt, 18);
            g.setColorAt(0, QColor("#fffdea"));
            g.setColorAt(.8, QColor("#ffdf7b"));
            g.setColorAt(1, QColor("#ffa035"));
            p->setBrush(g);
            p->drawEllipse(pt, 18., 18.);
        } else if (o.kind == Moon) {
            // Show the illuminated fraction on a small sphere viewed from Earth.
            glow(*p, pt, 27, QColor(195, 225, 255, 100));
            QImage disc(48, 48, QImage::Format_ARGB32_Premultiplied);
            disc.fill(Qt::transparent);
            double facing = -dot(sun, pos.direction), side = sqrt(qMax(0., 1 - facing * facing));
            if (dot(sun, east) < 0)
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
            p->drawImage(QRectF(pt.x() - 12, pt.y() - 12, 24, 24), disc);
        } else if (o.kind == Comet) {
            auto tail = pos.direction * float(pos.km) - sun * float(positions[0].km);
            auto v = QVector2D(dot(tail, east), -dot(tail, north)).normalized().toPointF();
            QPointF side(-v.y(), v.x());
            QLinearGradient g(pt, pt + v * 32);
            g.setColorAt(0, QColor(97, 255, 209, 222));
            g.setColorAt(1, QColor(65, 217, 214, 0));
            p->setBrush(g);
            p->drawPolygon(
                QPolygonF{pt - side * 2, pt + side * 2, pt + v * 32 + side * 5, pt + v * 32 - side * 5});
            glow(*p, pt, 10, QColor(58, 255, 202, 200));
            p->setBrush(QColor("#bdffed"));
            p->drawEllipse(pt, 3., 3.);
        } else {
            glow(*p, pt, 11, QColor(243, 145, 82, 120));
            p->setBrush(QColor("#f6a56b"));
            p->drawPolygon(QPolygonF{pt + QPointF(-4, 1), pt + QPointF(-2, -4), pt + QPointF(3, -3),
                                     pt + QPointF(4, 2), pt + QPointF(0, 4)});
        }
    }
    if (found) {
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(QColor("#6de4ff"), 1.5));
        double size = selected == 0 ? 22 : selected == 1 ? 15 : 9;
        p->drawEllipse(mark, size, size);
        labelBox = paintLabel(*p, mark, objects[selected].name, w, h, size + 4);
    }
}
