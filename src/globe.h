#pragma once
#include "sky.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QQuickItem>
#include <QTimeZone>
#include <QTimer>
#include <array>
#include <mapitem.hpp>
#include <qmapnativeorbitalcamera.hpp>

bool configureMapNative();
void registerOrbitTypes();

class Globe : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QRectF viewRect MEMBER viewRect NOTIFY framingChanged)
    Q_PROPERTY(double framing READ frameSize WRITE setFrameSize NOTIFY framingChanged)
    Q_PROPERTY(QRectF catalogBounds MEMBER catalogBounds NOTIFY cardBoundsChanged)
    Q_PROPERTY(QRectF cardBounds MEMBER cardBounds NOTIFY cardBoundsChanged)
    Q_PROPERTY(bool moving READ moving NOTIFY movingChanged)
    Q_PROPERTY(int trailDays READ trailDays WRITE setTrailDays NOTIFY trailDaysChanged)
    Q_PROPERTY(bool trails READ trails WRITE setTrails NOTIFY trailsChanged)
    Q_PROPERTY(double viewZoom READ viewZoom NOTIFY viewZoomChanged)
    Q_PROPERTY(bool overview READ overview NOTIFY viewZoomChanged)
    Q_PROPERTY(MapItem *earthMap READ earthMap WRITE setEarthMap)
    Q_PROPERTY(QVariantList categories READ categories NOTIFY catalogChanged)
    Q_PROPERTY(int featuredCategories READ featuredCategories CONSTANT)
    Q_PROPERTY(int allCategories READ allCategoryBits CONSTANT)
    Q_PROPERTY(int starlinkCount READ starlinkCount NOTIFY catalogChanged)
    Q_PROPERTY(QVariantMap detail READ detail NOTIFY changed)
    Q_PROPERTY(QVariantMap clock READ clock NOTIFY changed)
    Q_PROPERTY(QVariantList catalog READ catalog NOTIFY catalogChanged)
    Q_PROPERTY(QString passSource READ passSource NOTIFY approachesChanged)
    Q_PROPERTY(QVariantList approaches READ approaches NOTIFY approachesChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY filtersChanged)
    Q_PROPERTY(int count READ count NOTIFY catalogChanged)
  public:
    Globe();
    MapItem *earthMap() const { return map; }
    void setEarthMap(MapItem *item);
    int featuredCategories() const { return sky::featured; }
    int allCategoryBits() const { return sky::allCategories; }
    QVariantList categories() const;
    Q_INVOKABLE QVariantMap categoryAt(int category, int index) const;
    int starlinkCount() const { return int(starlinks.size()); }
    Q_INVOKABLE QVariantMap starlinkAt(int index) const;
    void geometryChange(const QRectF &geometry, const QRectF &old) override;
    QSGNode *updatePaintNode(QSGNode *, UpdatePaintNodeData *) override;
    QVector3D sun() const { return positions[0].direction; }
    int trailDays() const { return spanDays; }
    void setTrailDays(int days) {
        if ((days != 60 && days != 180 && days != sky::arcDays) || days == spanDays)
            return;
        spanDays = days;
        emit trailDaysChanged();
        update();
    }
    bool trails() const { return showTrails; }
    void setTrails(bool on) {
        if (on == showTrails)
            return;
        showTrails = on;
        emit trailsChanged();
        update();
    }
    double viewZoom() const { return zoom; }
    bool overview() const { return zoom < 2.0; }
    double radiusScale() const { return zoom / closeZoom * (actual ? .12 : .302); }
    Q_INVOKABLE double distanceScale(double km) const;
    Q_INVOKABLE void frameView(bool wide);
    double frameSize() const { return extent > 0 ? extent : std::min(width(), height()); }
    void setFrameSize(double value) {
        if (extent == value)
            return;
        extent = value;
        emit framingChanged();
    }
    QPointF screenCenter() const { return viewRect.isValid() ? viewRect.center() : boundingRect().center(); }
    double selectedRadius() const;
    QVariantMap detail() const;
    QVariantMap clock() const;
    QVariantList catalog() const { return list; }
    QVariantList approaches() const { return passes; }
    QString passSource() const { return source; }
    QString status() const { return message; }
    int filteredCount() const;
    int count() const { return int(objects.size()) - naturalCount; }
    Q_INVOKABLE void select(int index, bool center = true);
    Q_INVOKABLE void filter(int categories, int layers);
    Q_INVOKABLE QVariantList search(QString text) const;
    bool moving() const { return motion != Idle; }
    Q_INVOKABLE void advance(double seconds);
    Q_INVOKABLE void beginDrag();
    Q_INVOKABLE void dragBy(double dx, double dy);
    Q_INVOKABLE void releaseDrag();
    Q_INVOKABLE void smoothZoom(double factor);
    Q_INVOKABLE void flyTo(int index);
    Q_INVOKABLE void flyView(bool wide);
    Q_INVOKABLE void flyHome();
    Q_INVOKABLE void pan(double dx, double dy);
    Q_INVOKABLE void magnify(double factor);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void pick(double x, double y);
    Q_INVOKABLE void follow();
    Q_INVOKABLE void play(int rate);
    Q_INVOKABLE void seek(double time);
    Q_INVOKABLE void now();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void trueScale(bool value) {
        actual = value;
        updateCamera();
    }
    void freeze(double t) {
        start = t;
        replay = false;
        seek(0);
        reset();
    }
    bool verifyPick();
  signals:
    void framingChanged();
    void cardBoundsChanged();
    void targetOpened();
    void movingChanged();
    void trailsChanged();
    void trailDaysChanged();
    void viewZoomChanged();
    void filtersChanged();
    void changed();
    void catalogChanged();
    void approachesChanged();
    void statusChanged();

  private:
    void load(sky::Fleet fleet);
    void updateFrame();
    void setMessage(QString s) {
        message = s;
        emit statusChanged();
    }
    bool loadPasses(QByteArray data, QString origin);
    void fetchPasses();
    static constexpr double closeZoom = 6.5;
    enum Motion { Idle, Glide, Zoom, Flight } motion = Idle;
    struct FlightState {
        QPointF from, goal;
        double fromZoom = 1, goalZoom = 1, pullback = 0, duration = 0, elapsed = 0;
        bool toSelection = false;
    } flight;
    QPointF velocity;
    QElapsedTimer pointerClock;
    void changeMotion(Motion next);
    void startFlight(QPointF goal, double targetZoom, bool toSelection);
    QPointF selectionCenter() const;
    void aimAtSelection();
    void setZoom(double value);
    void updateCamera();
    void updateTrack();
    int spanDays = 180;
    bool showTrails = true;
    void rebuildFilter();
    QVariantMap row(int i) const;
    bool enabled(int i) const;
    std::vector<sky::Body> objects;
    std::vector<sky::Position> positions;
    struct Hit {
        QPointF center;
        int index;
        double radius = 12;
    };
    std::vector<Hit> hits;
    QRectF labelBox, cardBounds, catalogBounds, viewRect;
    double extent = 0;
    std::vector<std::pair<QRectF, int>> captions;
    QString message, root, cache, source;
    std::array<std::vector<int>, sky::Starlink> categoryRows;
    QVariantList list, passes;
    QImage moon;
    QPointer<MapItem> map;
    bool styleReady = false;
    QImage lastHeader;
    std::vector<int> starlinks;
    void syncEarth();
    std::array<sky::Position, 121> track;
    std::vector<int> visibleIndices;
    std::vector<int> styles;
    int satelliteCount = 0;
    double start = 0, offset = 0, median = 0, lon = 0, lat = 0, zoom = 1;
    int naturalCount = 0;
    int rate = 1, selected = -1, layers = 31, categoryMask = sky::featured;
    bool tracking = false, actual = false, replay = false, offline = false, live = true;
    QElapsedTimer elapsed;
    QTimer timer;
    QNetworkAccessManager network;
    std::unique_ptr<QLockFile> lock;
};
