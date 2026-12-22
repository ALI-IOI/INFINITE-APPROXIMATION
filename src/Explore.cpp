// Explore.cpp - the commands behind the graph's tools: a clicked point, one member, the slope field, the method race,
// and the comparison of a hand-drawn line.
#include <algorithm>
#include <cmath>

#include "Contour.h"
#include "CurveGenerator.h"
#include "Json.h"
#include "Request.h"
#include "Solver.h"
#include "Tokenizer.h"

namespace ot {

namespace {
constexpr double kPi = 3.14159265358979323846;

// The angle in degrees, from 0 to 180, by which the line (ax, ay) must be turned counterclockwise to lie along (bx, by).
double angleBetween(double ax, double ay, double bx, double by) {
    double d = std::atan2(ax * by - ay * bx, ax * bx + ay * by) * 180 / kPi;
    if (d < 0) d += 180;
    return d >= 180 - 1e-12 ? 0 : d;
}

// Tangent of a traced curve at its point i, from the neighbouring points (three-point rule for unequal steps).
bool tangentAt(const Polyline& p, size_t i, double& tx, double& ty) {
    if (p.size() < 3) return false;
    size_t a = i > 0 ? i - 1 : 0, b = i + 1 < p.size() ? i + 1 : i;
    if (p.closed && p.size() > 4) {   // the first and the last point are the same
        if (i == 0) a = p.size() - 2;
        if (i + 1 == p.size()) b = 1;
    }
    if (a == i || b == i) { tx = p.x(b) - p.x(a); ty = p.y(b) - p.y(a); }
    else {
        double ax = p.x(i) - p.x(a), ay = p.y(i) - p.y(a), bx = p.x(b) - p.x(i), by = p.y(b) - p.y(i);
        double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
        if (la < 1e-300 || lb < 1e-300) return false;
        tx = ax / la * lb + bx / lb * la;
        ty = ay / la * lb + by / lb * la;
    }
    double n = std::hypot(tx, ty);
    if (n < 1e-300) return false;
    tx /= n; ty /= n;
    return true;
}

// The member through (x, y): c if it is given, else the first one a scan finds.
bool memberAt(const Family& fa, double x, double y, Local& s) {
    if (fa.anywhere()) { s = Local{}; return fa.locate(x, y, s); }
    std::vector<Local> all = fa.members(x, y);
    if (all.empty()) return false;
    s = all[0];
    return true;
}
}  // namespace

std::string through(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    const double x = q.number("x", "x of the point"), y = q.number("y", "y of the point");
    std::vector<Local> all;
    if (fa.anywhere() && !fa.polar) { Local s; if (fa.locate(x, y, s)) all.push_back(s); }
    else all = fa.members(x, y);
    if (all.empty()) throw InputError("No curve of the family passes through this point, or the point is singular (every curve meets there).");
    if (all.size() > 6) all.resize(6);
    // a crossing knows which member it belongs to: put that one first
    if (!q.get("near").empty()) {
        double c = q.number("near", "c");
        std::stable_sort(all.begin(), all.end(), [&](const Local& a, const Local& b) { return std::fabs(a.c - c) < std::fabs(b.c - c); });
    }
    ClosedForm cf = ClosedFormSolver().solve(fa, p.settings.view);
    Tracer tracer(fa, p.area, p.h, p.settings.adaptive);
    std::string list = jsonList(all, [&](const Local& s) {
        std::vector<Polyline> curve;
        fa.member(s.c, p.area, curve);
        double fx = NAN, fy = NAN, tx = NAN, ty = NAN, angle = NAN;
        Polyline t;
        if (fa.familyDirection(x, y, s, fx, fy)) {
            t = tracer.trace(x, y, s);
            for (size_t i = 0; i < t.size(); ++i)
                if (t.x(i) == x && t.y(i) == y) {
                    if (tangentAt(t, i, tx, ty)) angle = angleBetween(fx, fy, tx, ty);
                    break;
                }
        }
        J j;
        j.num("c", s.c).raw("family", jsonList(curve, jsonCurve));
        if (t.size() > 1) j.raw("trajectory", jsonCurve(t));
        j.nums("familyTangent", {fx, fy}).nums("trajectoryTangent", {tx, ty}).num("angle", angle);
        if (cf.found && cf.k && fa.parametric) j.num("k", cf.k->eval(Env(s.t, s.c, 0)));
        else if (cf.found && cf.k && fa.polar) j.num("k", cf.k->eval(Env(s.t, x * std::cos(s.t) + y * std::sin(s.t), 0)));
        else if (cf.found && cf.k) j.num("k", cf.k->eval(Env(x, y, 0)));
        return j.done();
    });
    return J().yes("ok", true).num("x", x).num("y", y).num("wanted", fa.angle).str("closedForm", cf.found ? cf.result : "").raw("members", list).done();
}

std::string member(const Request& q) {
    Problem p(q.inputs());
    double c = q.number("value", "value of the parameter");
    std::vector<Polyline> curve;
    p.family->member(c, p.area, curve);
    return J().yes("ok", true).num("c", c).raw("family", jsonList(curve, jsonCurve)).done();
}

std::string slopeField(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    const Box& v = p.settings.view;
    const int across = q.whole("across", "marks across", 4, 60, 25);
    const double gap = v.width() / across;
    const int up = std::clamp(static_cast<int>(std::lround(v.height() / gap)), 2, 60);
    std::vector<double> marks;   // x, y, tangent of the family, tangent of the trajectory
    for (int j = 0; j < up; ++j)
        for (int i = 0; i < across; ++i) {
            double x = v.xmin + (i + 0.5) * v.width() / across, y = v.ymin + (j + 0.5) * v.height() / up, fx, fy, tx, ty;
            Local s;
            if (!memberAt(fa, x, y, s) || !fa.familyDirection(x, y, s, fx, fy)) continue;
            fa.turn(fx, fy, tx, ty);
            marks.insert(marks.end(), {x, y, fx, fy, tx, ty});
        }
    J out;
    out.yes("ok", true).nums("marks", marks);
    // Isoclines: along each one, every curve of the family has the same slope m.
    std::string list = "[]";
    if (fa.anywhere()) {
        std::vector<Polyline> lines;
        for (double m : {0.0, 0.5, 1.0, 2.0, static_cast<double>(INFINITY), -2.0, -1.0, -0.5}) {
            const double a = std::isinf(m) ? kPi / 2 : std::atan(m), ca = std::cos(a), sa = std::sin(a);
            auto across_ = [&](double x, double y, double& cross, double& dot) {
                Local s;
                double dx, dy;
                if (!fa.locate(x, y, s) || !fa.familyDirection(x, y, s, dx, dy)) return false;
                cross = ca * dy - sa * dx; dot = ca * dx + sa * dy;
                return true;
            };
            std::vector<Polyline> found;
            // sin 2(φ - φm) does not change when a direction flips, but it is also 0 where the curve is perpendicular to m
            contour([&](double x, double y) { double c, d; return across_(x, y, c, d) ? 2 * c * d : NAN; }, v, 110, m, found);
            for (Polyline& f : found) {
                Polyline part;   // the pieces where the slope really is m (both kinds can meet at a singular point)
                part.c = m;
                for (size_t i = 0; i <= f.size(); ++i) {
                    double c = 1, d = 0;
                    if (i < f.size() && across_(f.x(i), f.y(i), c, d) && std::fabs(c) < 0.3 * std::fabs(d)) { part.add(f.x(i), f.y(i)); continue; }
                    if (part.size() > 1) lines.push_back(part);
                    part.pts.clear();
                }
            }
        }
        list = jsonList(lines, [](const Polyline& f) { return J().str("slope", std::isinf(f.c) ? "vertical" : formatNumber(f.c)).nums("pts", f.pts).done(); });
    }
    return out.raw("isoclines", list).yes("hasIsoclines", fa.anywhere()).done();
}

std::string race(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    const double x0 = q.number("x", "x of the start"), y0 = q.number("y", "y of the start");
    const double size = std::min(p.settings.view.width(), p.settings.view.height());
    const double h = q.number("h", "Step length", size / 12);
    if (!(h >= size * 1e-3 && h <= size)) throw InputError("'Step length' must be between " + jsonNumber(size * 1e-3) + " and " + jsonNumber(size) + " for this view.");
    const int steps = q.whole("steps", "Number of steps", 2, 400, 24);
    Local s0;
    double dx, dy;
    if (!memberAt(fa, x0, y0, s0) || !fa.trajectoryDirection(x0, y0, s0, dx, dy))
        throw InputError("No trajectory starts at this point: it is singular, or no curve of the family passes through it.");
    if (q.get("back") == "1") { dx = -dx; dy = -dy; }

    struct Path { std::vector<double> pts; std::vector<double> error; };
    // the path of one method with n small steps to every step of h; only the ends of the steps of h are kept
    auto run = [&](Method m, int n, int count) {
        Path path;
        Tracer t(fa, p.area, h);
        t.minTurn = m == Method::RK4 && n >= 32 ? 0.77 : 0.1;
        double x = x0, y = y0, px = dx, py = dy;
        Local s = s0;
        path.pts = {x, y};
        for (int i = 0; i < count; ++i) {
            for (int k = 0; k < n; ++k)
                if (!t.step(m, h / n, x, y, s, px, py)) return path;
            path.pts.insert(path.pts.end(), {x, y});
            if (!p.area.contains(x, y)) return path;
        }
        return path;
    };
    Path exact = run(Method::RK4, 64, steps);
    const size_t have = exact.pts.size() / 2;
    if (have < 3) throw InputError("The trajectory ends after less than two steps here. Choose another start point or a smaller step.");
    auto compare = [&](Path& a) {
        size_t n = std::min(have, a.pts.size() / 2);
        a.pts.resize(2 * n);
        for (size_t i = 0; i < n; ++i) a.error.push_back(std::hypot(a.pts[2 * i] - exact.pts[2 * i], a.pts[2 * i + 1] - exact.pts[2 * i + 1]));
    };
    struct Entry { const char* name; Method m; int order; };
    const std::vector<Entry> entries = {{"Euler", Method::Euler, 1}, {"Midpoint", Method::Midpoint, 2}, {"RK4", Method::RK4, 4}};
    std::string runs = jsonList(entries, [&](const Entry& e) {
        Path a = run(e.m, 1, steps), b = run(e.m, 2, steps);   // b: half the step
        compare(a);
        compare(b);
        size_t last = std::min(a.error.size(), b.error.size()) - 1;
        // halving the step divides the error by about 2^order
        double measured = b.error[last] > 1e-13 ? std::log2(a.error[last] / b.error[last]) : NAN;
        return J().str("name", e.name).num("order", e.order).num("measuredOrder", measured).num("slopesPerStep", e.m == Method::Euler ? 1 : e.m == Method::Midpoint ? 2 : 4)
            .yes("stopped", a.pts.size() / 2 < have).num("finalError", a.error.back()).num("halfStepError", b.error[last]).nums("pts", a.pts).nums("error", a.error).done();
    });
    Tracer adaptive(fa, p.area, h, true);
    adaptive.trace(x0, y0, s0);
    return J().yes("ok", true).num("h", h).nums("reference", exact.pts).raw("runs", runs)
        .raw("adaptive", J().num("steps", adaptive.steps).num("refused", adaptive.refused).num("estimate", adaptive.errorSum).done()).done();
}

std::string sketch(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    // points "x y;x y;..."
    std::vector<double> pts;
    const std::string text = q.get("pts");
    size_t at = 0;
    while (at < text.size()) {
        size_t end = std::min(text.find(';', at), text.size()), gap = text.find(' ', at);
        if (gap == std::string::npos || gap > end) throw InputError("The sketch could not be read.");
        pts.push_back(Validator::number(text.substr(at, gap - at), "x"));
        pts.push_back(Validator::number(text.substr(gap + 1, end - gap - 1), "y"));
        at = end + 1;
        if (pts.size() > 800) throw InputError("The sketch has too many points (at most 400).");
    }
    if (pts.size() < 6) throw InputError("The sketch is too short. Draw a longer line.");
    std::vector<double> off;   // degrees between the sketch and the trajectory's direction, at the middle of each piece
    double sum = 0, worst = 0, length = 0;
    for (size_t i = 0; i + 3 < pts.size(); i += 2) {
        double sx = pts[i + 2] - pts[i], sy = pts[i + 3] - pts[i + 1], len = std::hypot(sx, sy), mx = (pts[i] + pts[i + 2]) / 2, my = (pts[i + 1] + pts[i + 3]) / 2;
        Local s;
        double tx, ty;
        if (len < 1e-12 || !memberAt(fa, mx, my, s) || !fa.trajectoryDirection(mx, my, s, tx, ty)) { off.push_back(NAN); continue; }
        double a = std::fabs(std::asin(std::clamp((sx * ty - sy * tx) / len, -1.0, 1.0))) * 180 / kPi;
        off.push_back(a);
        sum += a * len;
        length += len;
        worst = std::max(worst, a);
    }
    if (length <= 0) throw InputError("No direction could be measured along this line. Draw it away from singular points.");
    size_t mid = pts.size() / 4 * 2;
    Local s;
    std::string curve = "null";
    if (memberAt(fa, pts[mid], pts[mid + 1], s)) curve = jsonCurve(Tracer(fa, p.area, p.h).trace(pts[mid], pts[mid + 1], s));
    return J().yes("ok", true).num("mean", sum / length).num("worst", worst).nums("off", off).raw("trajectory", curve).done();
}

}  // namespace ot
