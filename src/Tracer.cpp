// Tracer.cpp
#include "Tracer.h"

#include <algorithm>
#include <cmath>

namespace ot {

Tracer::Tracer(const Family& fa, const Box& bounds, double h, bool adaptive, double tolerance)
    : fa_(fa), bounds_(bounds), h_(h), adaptive_(adaptive), tol_(tolerance) {}

bool Tracer::field(double x, double y, const Local& s, double px, double py, double& dx, double& dy) const {
    Local here = s;
    if (!fa_.trajectoryDirection(x, y, here, dx, dy)) return false;
    if (dx * px + dy * py < 0) { dx = -dx; dy = -dy; }  // keep moving the same way
    return true;
}

// Accepts the new point: checks the turn, finds c (and t) there, and updates the direction.
bool Tracer::finishStep(double nx, double ny, double& x, double& y, Local& s, double& px, double& py) const {
    double sx = nx - x, sy = ny - y, len = std::hypot(sx, sy);
    if (!std::isfinite(len) || len < 1e-15) return false;
    if ((sx * px + sy * py) / len < minTurn) return false;  // turned more than ~40°: singular point
    Local next = s;
    if (fa_.tracked() && !fa_.locate(nx, ny, next)) return false;
    s = next;
    x = nx; y = ny;
    px = sx / len; py = sy / len;
    return true;
}

bool Tracer::step(Method m, double h, double& x, double& y, Local& s, double& px, double& py) const {
    double k1x, k1y, k2x, k2y, k3x, k3y, k4x, k4y;
    if (!field(x, y, s, px, py, k1x, k1y)) return false;
    if (m == Method::Euler) return finishStep(x + h * k1x, y + h * k1y, x, y, s, px, py);
    if (!field(x + h / 2 * k1x, y + h / 2 * k1y, s, k1x, k1y, k2x, k2y)) return false;
    if (m == Method::Midpoint) return finishStep(x + h * k2x, y + h * k2y, x, y, s, px, py);
    // Classical RK4:  k1 = f(p), k2 = f(p + h/2 k1), k3 = f(p + h/2 k2), k4 = f(p + h k3)
    if (!field(x + h / 2 * k2x, y + h / 2 * k2y, s, k2x, k2y, k3x, k3y)) return false;
    if (!field(x + h * k3x, y + h * k3y, s, k3x, k3y, k4x, k4y)) return false;
    // The direction swings by more than ~40° within one step: a corner of the family (y = |x| + c at x = 0). There is
    // no trajectory across it, and going on would zigzag along the corner line.
    if (k1x * k4x + k1y * k4y < minTurn) return false;
    return finishStep(x + h / 6 * (k1x + 2 * k2x + 2 * k3x + k4x), y + h / 6 * (k1y + 2 * k2y + 2 * k3y + k4y), x, y, s, px, py);
}

bool Tracer::adaptiveStep(double& h, double& x, double& y, Local& s, double& px, double& py) const {
    // Dormand-Prince coefficients: a[i] are the weights of the earlier slopes, b the 5th-order answer, e = b - b4 the error.
    static const double a[7][6] = {{0, 0, 0, 0, 0, 0},
                                   {1.0 / 5, 0, 0, 0, 0, 0},
                                   {3.0 / 40, 9.0 / 40, 0, 0, 0, 0},
                                   {44.0 / 45, -56.0 / 15, 32.0 / 9, 0, 0, 0},
                                   {19372.0 / 6561, -25360.0 / 2187, 64448.0 / 6561, -212.0 / 729, 0, 0},
                                   {9017.0 / 3168, -355.0 / 33, 46732.0 / 5247, 49.0 / 176, -5103.0 / 18656, 0},
                                   {35.0 / 384, 0, 500.0 / 1113, 125.0 / 192, -2187.0 / 6784, 11.0 / 84}};
    static const double e[7] = {71.0 / 57600, 0, -71.0 / 16695, 71.0 / 1920, -17253.0 / 339200, 22.0 / 525, -1.0 / 40};
    for (int tries = 0; tries < 40; ++tries) {
        double kx[7], ky[7];
        bool ok = true;
        double nx = x, ny = y;
        for (int i = 0; i < 7 && ok; ++i) {
            nx = x; ny = y;
            for (int j = 0; j < i; ++j) { nx += h * a[i][j] * kx[j]; ny += h * a[i][j] * ky[j]; }
            ok = field(nx, ny, s, i ? kx[i - 1] : px, i ? ky[i - 1] : py, kx[i], ky[i]);
            ok = ok && (i == 0 || kx[0] * kx[i] + ky[0] * ky[i] > minTurn);
        }
        double err = INFINITY;
        if (ok) {
            double ex = 0, ey = 0;
            for (int i = 0; i < 7; ++i) { ex += h * e[i] * kx[i]; ey += h * e[i] * ky[i]; }
            err = std::hypot(ex, ey);
        }
        double wish = std::isfinite(err) ? 0.9 * std::pow(tol_ / std::max(err, 1e-300), 0.2) : 0.25;
        if (ok && err <= tol_) {
            if (!finishStep(nx, ny, x, y, s, px, py)) return false;  // nx, ny: the 5th-order answer (the last stage is taken there)
            errorSum += err;
            ++steps;
            h = std::min(h_, h * std::clamp(wish, 0.2, 5.0));
            return true;
        }
        ++refused;
        h *= std::clamp(wish, 0.1, 0.9);
        if (h < h_ * 1e-6) return false;  // the steps shrink to nothing: a singular point
    }
    return false;
}

void Tracer::traceOneWay(double x, double y, Local s, double sign, Polyline& out, bool& closed) const {
    const double x0 = x, y0 = y;
    const Local s0 = s;
    double px, py;
    if (!fa_.trajectoryDirection(x, y, s, px, py)) return;
    px *= sign; py *= sign;
    const double limit = 4 * (bounds_.width() + bounds_.height());  // longest trajectory followed
    double h = h_, length = 0;
    for (int i = 0; length < limit && i < 60000; ++i) {
        double ax = x, ay = y;
        if (!(adaptive_ ? adaptiveStep(h, x, y, s, px, py) : step(Method::RK4, h_, x, y, s, px, py))) return;
        double len = std::hypot(x - ax, y - ay);
        length += len;
        out.add(x, y);
        out.at.push_back(s);
        if (!bounds_.contains(x, y)) return;
        if (length > 20 * h_ && std::hypot(x - x0, y - y0) < 0.8 * std::max(len, 1e-3 * h_)) {  // came back to the start: closed curve
            // If this last step ran past the start point, end exactly on the start point instead
            // (appending it after the overshoot would add a tiny backward kink to the loop).
            double part = ((x0 - ax) * (x - ax) + (y0 - ay) * (y - ay)) / ((x - ax) * (x - ax) + (y - ay) * (y - ay));
            if (part > 0 && part < 1) { out.pts[out.pts.size() - 2] = x0; out.pts[out.pts.size() - 1] = y0; out.at.back() = s0; }
            else { out.add(x0, y0); out.at.push_back(s0); }
            closed = true;
            return;
        }
    }
}

Polyline Tracer::trace(double x0, double y0, const Local& start) const {
    Polyline p, fwd, back;
    bool closed = false, dummy = false;
    Local s = start;
    fa_.locate(x0, y0, s);
    traceOneWay(x0, y0, s, +1, fwd, closed);
    if (!closed) traceOneWay(x0, y0, s, -1, back, dummy);
    for (size_t i = back.size(); i-- > 0;) p.add(back.x(i), back.y(i));  // backward part, reversed
    p.add(x0, y0);
    p.pts.insert(p.pts.end(), fwd.pts.begin(), fwd.pts.end());
    p.closed = closed;
    if (fa_.tracked()) {  // remember c and t along the curve (used by the angle check)
        p.at.assign(back.at.rbegin(), back.at.rend());
        p.at.push_back(s);
        p.at.insert(p.at.end(), fwd.at.begin(), fwd.at.end());
    }
    return p;
}

}  // namespace ot
