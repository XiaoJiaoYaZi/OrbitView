#include "globe.h"
#include <cmath>

void Globe::changeMotion(Motion next) {
    const bool wasMoving = moving();
    motion = next;
    if (wasMoving != moving())
        emit movingChanged();
}
void Globe::beginDrag() {
    if (motion == Flight && tracking) {
        tracking = false;
        emit changed();
    }
    changeMotion(Idle);
    pointerClock.start();
    velocity = {};
}
void Globe::dragBy(double dx, double dy) {
    const double dt = qMax(.001, pointerClock.nsecsElapsed() / 1.e9);
    pointerClock.restart();
    const auto sample = QPointF(dx, dy) / dt;
    const double weight = 1 - std::exp(-dt / .042);
    velocity = velocity * (1 - weight) + sample * weight;
    const double speed = std::hypot(velocity.x(), velocity.y());
    if (speed > 1650)
        velocity *= 1650 / speed;
    pan(dx, dy);
}
void Globe::releaseDrag() {
    if (pointerClock.isValid() && pointerClock.elapsed() < 90 && std::hypot(velocity.x(), velocity.y()) > 38) {
        velocity *= .84 * std::exp(-pointerClock.elapsed() / 75.);
        changeMotion(Glide);
    }
}
void Globe::smoothZoom(double factor) {
    if (!(factor > 0) || !std::isfinite(factor) || factor == 1)
        return;
    if (motion == Flight && tracking) {
        tracking = false;
        emit changed();
    }
    // Accumulate wheel notches at the intended destination, even between frames.
    flight.goalZoom = qBound(.65, (motion == Zoom ? flight.goalZoom : zoom) * factor, 5. * closeZoom);
    changeMotion(Zoom);
}
void Globe::startFlight(QPointF goal, double targetZoom, bool toSelection) {
    const double dx = std::remainder(goal.x() - lon, 360.);
    const double distance = std::hypot(dx, goal.y() - lat);
    const double ratio = std::abs(std::log(targetZoom / zoom));
    flight = {{lon, lat},
              {lon + dx, goal.y()},
              zoom,
              targetZoom,
              std::min(.55, distance / 280.) * std::min(1., std::min(zoom, targetZoom) / closeZoom),
              std::clamp(.38 + distance * .003 + ratio * .17, .4, 1.22),
              0,
              toSelection};
    if (distance < .001 && ratio < 1.e-5) {
        changeMotion(Idle);
        return;
    }
    changeMotion(Flight);
}
void Globe::flyTo(int index) {
    if (index < 0 || index >= int(objects.size()) || !enabled(index))
        return;
    select(index, false);
    emit targetOpened();
    startFlight(selectionCenter(), index < naturalCount ? 1. : closeZoom, true);
}
void Globe::flyView(bool wide) {
    if (tracking && wide != (selected < naturalCount)) {
        tracking = false;
        emit changed();
    }
    startFlight(tracking ? selectionCenter() : QPointF(lon, lat), wide ? 1. : closeZoom, tracking);
}
void Globe::flyHome() {
    tracking = false;
    startFlight({positions[0].lon() + 74, 59}, layers && !(layers & 30) ? closeZoom : 1., false);
    emit changed();
}
void Globe::advance(double seconds) {
    if (!moving() || !(seconds > 0))
        return;
    if (motion == Glide) {
        // Integrate exponential drag so travel is independent of screen refresh rate.
        const double decay = std::exp(-seconds / .205);
        const auto delta = velocity * (.205 * (1 - decay));
        velocity *= decay;
        pan(delta.x(), delta.y());
        if (std::abs(lat) >= 90)
            velocity.setY(0);
        if (std::hypot(velocity.x(), velocity.y()) < 4)
            changeMotion(Idle);
        return;
    }
    if (motion == Zoom) {
        double remaining = std::log(zoom / flight.goalZoom) * std::exp(-seconds / .073);
        if (std::abs(remaining) < .00045) {
            remaining = 0;
            changeMotion(Idle);
        }
        setZoom(flight.goalZoom * std::exp(remaining));
    } else {
        if (flight.toSelection && selected >= 0) {
            const auto target = selectionCenter();
            // Unwrap against the last endpoint to keep moving targets continuous at 180°.
            flight.goal +=
                QPointF(std::remainder(target.x() - flight.goal.x(), 360.), target.y() - flight.goal.y());
        }
        flight.elapsed += seconds;
        const double t = std::min(1., flight.elapsed / flight.duration);
        const double s = t * t * (3 - 2 * t);
        const auto point = flight.from + (flight.goal - flight.from) * s;
        lon = std::remainder(point.x(), 360.);
        lat = point.y();
        const double scale = std::log(flight.goalZoom / flight.fromZoom) * s - flight.pullback * 4 * s * (1 - s);
        setZoom(t == 1 ? flight.goalZoom : std::clamp(flight.fromZoom * std::exp(scale), .65, 5. * closeZoom));
        if (t == 1)
            changeMotion(Idle);
    }
    updateCamera();
}
