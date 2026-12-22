// Fields.cpp - pairs of families that come from physics and geometry instead of an equation F(x, y, c) = 0:
// the field of electric charges, and the grid of a coordinate system.
#include <algorithm>
#include <cmath>

#include "Contour.h"
#include "Differentiator.h"
#include "Json.h"
#include "Parser.h"
#include "Request.h"
#include "Tokenizer.h"

namespace ot {

namespace {

constexpr double kPi = 3.14159265358979323846;

Box viewOf(const Request& q) {
    Box v{q.number("xmin", "x min", -5), q.number("xmax", "x max", 5), q.number("ymin", "y min", -4), q.number("ymax", "y max", 4)};
    if (v.xmin >= v.xmax || v.ymin >= v.ymax) throw InputError("The view range must go from a smaller to a larger number.");
    if (v.width() > 1e6 || v.height() > 1e6 || v.width() < 1e-6 || v.height() < 1e-6) throw InputError("The view range is too large or too small.");
    return v;
}

struct Charge { double q, x, y; };

// The field of long charged wires seen end on (E = q/r, V = -q ln r) or of point charges (E = q/r², V = q/r).
struct Field {
    std::vector<Charge> list;
    bool points;   // true: point charges

    double potential(double x, double y) const {
        double v = 0;
        for (const Charge& c : list) {
            double r = std::hypot(x - c.x, y - c.y);
            v += points ? c.q / r : -c.q * std::log(r);
        }
        return v;
    }
    void at(double x, double y, double& ex, double& ey) const {
        ex = ey = 0;
        for (const Charge& c : list) {
            double dx = x - c.x, dy = y - c.y, r2 = dx * dx + dy * dy, w = c.q / (points ? r2 * std::sqrt(r2) : r2);
            ex += w * dx;
            ey += w * dy;
        }
    }
    bool direction(double x, double y, double sign, double& dx, double& dy) const {
        at(x, y, dx, dy);
        double n = std::hypot(dx, dy);
        if (!std::isfinite(n) || n < 1e-12) return false;
        dx *= sign / n;
        dy *= sign / n;
        return true;
    }
};

}  // namespace

std::string charges(const Request& q) {
    const Box view = viewOf(q), area = view.expanded(0.5);
    Field f;
    f.points = q.get("law") == "point";
    const std::string text = q.get("charges");
    size_t at = 0;
    while (at < text.size()) {
        size_t end = std::min(text.find(';', at), text.size());
        std::string item = text.substr(at, end - at);
        at = end + 1;
        size_t a = item.find(','), b = a == std::string::npos ? a : item.find(',', a + 1);
        if (b == std::string::npos) throw InputError("Each charge needs a size and a place: q, x, y.");
        Charge c{Validator::number(item.substr(0, a), "Charge"), Validator::number(item.substr(a + 1, b - a - 1), "x of the charge"), Validator::number(item.substr(b + 1), "y of the charge")};
        if (c.q == 0) throw InputError("A charge of 0 makes no field. Remove it or give it a size.");
        if (std::fabs(c.q) > 100) throw InputError("A charge must be between -100 and 100.");
        if (!area.contains(c.x, c.y)) throw InputError("A charge is outside the view.");
        for (const Charge& o : f.list)
            if (std::hypot(o.x - c.x, o.y - c.y) < 1e-3 * view.width()) throw InputError("Two charges are at the same place.");
        f.list.push_back(c);
        if (f.list.size() > 8) throw InputError("At most 8 charges.");
    }
    if (f.list.empty()) throw InputError("Add at least one charge.");

    const double size = std::min(view.width(), view.height()), h = size / 200, near = size / 60;
    double largest = 0;
    for (const Charge& c : f.list) largest = std::max(largest, std::fabs(c.q));

    // Field lines: they leave positive charges and end on negative ones. Lines that end on a negative charge but come from
    // outside are found by walking backwards from that charge.
    std::vector<Polyline> lines;
    for (int round = 0; round < 2; ++round)
        for (const Charge& c : f.list) {
            const double sign = c.q > 0 ? 1 : -1;
            if ((round == 0) != (c.q > 0)) continue;
            const int n = std::max(4, static_cast<int>(std::lround(20 * std::fabs(c.q) / largest)));
            for (int k = 0; k < n; ++k) {
                const double a = 2 * kPi * (k + 0.5) / n;
                double x = c.x + near * std::cos(a), y = c.y + near * std::sin(a);
                Polyline p;
                p.add(x, y);
                bool ended = false;
                for (int i = 0; i < 4000 && !ended; ++i) {
                    double k1x, k1y, k2x, k2y, k3x, k3y, k4x, k4y;
                    if (!f.direction(x, y, sign, k1x, k1y) || !f.direction(x + h / 2 * k1x, y + h / 2 * k1y, sign, k2x, k2y) ||
                        !f.direction(x + h / 2 * k2x, y + h / 2 * k2y, sign, k3x, k3y) || !f.direction(x + h * k3x, y + h * k3y, sign, k4x, k4y)) break;
                    if (k1x * k4x + k1y * k4y < 0.5) break;    // a neutral point: the direction jumps there
                    x += h / 6 * (k1x + 2 * k2x + 2 * k3x + k4x);
                    y += h / 6 * (k1y + 2 * k2y + 2 * k3y + k4y);
                    p.add(x, y);
                    if (!area.contains(x, y)) break;
                    for (const Charge& o : f.list) ended = ended || (&o != &c && o.q * c.q < 0 && std::hypot(o.x - x, o.y - y) < near);
                }
                if (round == 1 && ended) continue;   // it came from a positive charge: already drawn
                if (round == 1) {                    // store it in the direction of the field
                    Polyline back;
                    for (size_t i = p.size(); i-- > 0;) back.add(p.x(i), p.y(i));
                    p = back;
                }
                if (p.size() > 3) lines.push_back(p);
            }
        }

    // Equipotentials: levels taken from the potential on a grid, so that they are spread over the view.
    std::vector<double> seen;
    for (int i = 1; i <= 900; ++i) {
        double v = f.potential(view.xmin + halton(i, 2) * view.width(), view.ymin + halton(i, 3) * view.height());
        if (std::isfinite(v)) seen.push_back(v);
    }
    std::sort(seen.begin(), seen.end());
    std::vector<Polyline> equal;
    const int levels = q.whole("levels", "Number of equipotentials", 1, 30, 14);
    for (int k = 0; k < levels; ++k) {
        const double v = seen[static_cast<size_t>((k + 0.5) / levels * seen.size())];
        std::vector<Polyline> found;
        contour([&](double x, double y) { return f.potential(x, y) - v; }, area, 170, v, found);
        for (Polyline& p : found) {
            for (size_t i = 0; i < p.size(); ++i)          // put every point exactly on its level
                for (int it = 0; it < 4; ++it) {
                    double ex, ey, d = f.potential(p.x(i), p.y(i)) - v;
                    f.at(p.x(i), p.y(i), ex, ey);          // E = -grad V
                    double g = ex * ex + ey * ey;
                    if (!(g > 1e-20) || std::hypot(d * ex, d * ey) / g > size / 50) break;
                    p.pts[2 * i] += d * ex / g;
                    p.pts[2 * i + 1] += d * ey / g;
                }
            equal.push_back(p);
        }
    }

    // Neutral points: E = 0. Newton's method from the grid points where |E| is smallest among its neighbours.
    std::vector<double> neutral;
    const int N = 60;
    auto strength = [&](int i, int j) {
        double ex, ey;
        f.at(view.xmin + (i + 0.37) * view.width() / N, view.ymin + (j + 0.41) * view.height() / N, ex, ey);
        return std::hypot(ex, ey);
    };
    for (int j = 1; j < N - 1; ++j)
        for (int i = 1; i < N - 1; ++i) {
            const double s = strength(i, j);
            bool lowest = true;
            for (int a = -1; a <= 1 && lowest; ++a)
                for (int b = -1; b <= 1; ++b) if ((a || b) && strength(i + a, j + b) < s) { lowest = false; break; }
            if (!lowest) continue;
            double x = view.xmin + (i + 0.37) * view.width() / N, y = view.ymin + (j + 0.41) * view.height() / N, ex = 0, ey = 0;
            const double e = 1e-6 * size;
            for (int it = 0; it < 40; ++it) {
                double ax, ay, bx, by, cx, cy, dx, dy;
                f.at(x, y, ex, ey);
                f.at(x + e, y, ax, ay); f.at(x - e, y, bx, by); f.at(x, y + e, cx, cy); f.at(x, y - e, dx, dy);
                double a11 = (ax - bx) / (2 * e), a21 = (ay - by) / (2 * e), a12 = (cx - dx) / (2 * e), a22 = (cy - dy) / (2 * e), det = a11 * a22 - a12 * a21;
                if (!std::isfinite(det) || std::fabs(det) < 1e-18) break;
                double sx = (ex * a22 - ey * a12) / det, sy = (ey * a11 - ex * a21) / det, len = std::hypot(sx, sy), cap = std::min(1.0, size / 20 / std::max(len, 1e-300));
                x -= cap * sx; y -= cap * sy;
                if (len < 1e-13 * size) break;
            }
            f.at(x, y, ex, ey);
            if (!view.contains(x, y) || !(std::hypot(ex, ey) < 1e-7 * largest / size)) continue;
            bool again = false;
            for (size_t k = 0; k < neutral.size(); k += 2) again = again || std::hypot(neutral[k] - x, neutral[k + 1] - y) < 1e-4 * size;
            if (!again) { neutral.push_back(x); neutral.push_back(y); }
        }

    // The check: the direction of each equipotential, measured from its drawn points, against the direction of the field.
    double worst = 0;
    int measured = 0;
    for (const Polyline& p : equal)
        for (size_t i = 3; i + 3 < p.size(); i += 5) {
            double ex, ey, ax = p.x(i) - p.x(i - 1), ay = p.y(i) - p.y(i - 1), bx = p.x(i + 1) - p.x(i), by = p.y(i + 1) - p.y(i);
            double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
            if (la < h / 10 || lb < h / 10 || la > 10 * h || lb > 10 * h || !f.direction(p.x(i), p.y(i), 1, ex, ey)) continue;
            bool close = false;                            // the step is too coarse next to a charge or a neutral point
            for (const Charge& c : f.list) close = close || std::hypot(p.x(i) - c.x, p.y(i) - c.y) < 4 * near;
            for (size_t k = 0; k < neutral.size(); k += 2) close = close || std::hypot(p.x(i) - neutral[k], p.y(i) - neutral[k + 1]) < 4 * near;
            if (close) continue;
            double tx = ax / la * lb + bx / lb * la, ty = ay / la * lb + by / lb * la;
            worst = std::max(worst, std::fabs(tx * ex + ty * ey) / std::hypot(tx, ty));
            ++measured;
        }
    return J().yes("ok", true).raw("lines", jsonList(lines, jsonCurve)).raw("equal", jsonList(equal, jsonCurve)).nums("neutral", neutral)
        .num("measured", measured).num("worstAngle", std::acos(std::min(1.0, worst)) * 180 / kPi).done();
}

std::string pairOfFamilies(const Request& q) {
    Parser parser('\0', Vars::UV);
    auto read = [&](const std::string& key) {
        const std::string text = q.get(key);
        if (text.find_first_not_of(" \t") == std::string::npos) throw InputError("Fill in " + key + "(u, v).");
        if (text.find('=') != std::string::npos) throw InputError("Type only the right side of " + key + " = ...");
        try {
            return Simplifier::simplify(parser.parseExpression(text));
        } catch (const InputError& e) { throw InputError(key + "(u, v): " + e.what()); }
    };
    const Ptr x = read("x"), y = read("y");
    const Box uv{q.number("umin", "u from", -2), q.number("umax", "u to", 2), q.number("vmin", "v from", -2), q.number("vmax", "v to", 2)};
    if (uv.xmin >= uv.xmax || uv.ymin >= uv.ymax) throw InputError("The ranges of u and v must go from a smaller to a larger number.");
    if (uv.width() > 1000 || uv.height() > 1000) throw InputError("The ranges of u and v may be at most 1000 long.");
    const int n = q.whole("n", "Curves of each family", 2, 40, 13);

    const Ptr xu = Differentiator::partial(x, X), xv = Differentiator::partial(x, Y), yu = Differentiator::partial(y, X), yv = Differentiator::partial(y, Y);
    auto curves = [&](bool alongU) {
        std::vector<Polyline> out;
        for (int k = 0; k < n; ++k) {
            const double fixed = alongU ? uv.ymin + uv.height() * k / (n - 1) : uv.xmin + uv.width() * k / (n - 1);
            Polyline p;
            p.c = fixed;
            auto finish = [&] { if (p.size() > 1) out.push_back(p); p.pts.clear(); };
            for (int i = 0; i <= 240; ++i) {
                const double s = i / 240.0;
                Env at(alongU ? uv.xmin + uv.width() * s : fixed, alongU ? fixed : uv.ymin + uv.height() * s, 0);
                double px = x->eval(at), py = y->eval(at);
                if (std::isfinite(px) && std::isfinite(py) && std::fabs(px) < 1e7 && std::fabs(py) < 1e7) p.add(px, py);
                else finish();
            }
            finish();
        }
        return out;
    };

    std::string dot, dotTex, hu, hv, huTex, hvTex;
    bool proved = false;
    try {
        Ptr d = Simplifier::simplify(E::add(E::mul(xu, xv), E::mul(yu, yv)));
        dot = d->str(); dotTex = d->tex();
        proved = E::isNum(d, 0);
        Ptr a = Simplifier::simplify(E::add(E::mul(xu, xu), E::mul(yu, yu))), b = Simplifier::simplify(E::add(E::mul(xv, xv), E::mul(yv, yv)));
        hu = a->str(); huTex = a->tex(); hv = b->str(); hvTex = b->tex();
    } catch (const InputError&) { /* too long to print: the numbers below still decide */ }

    int points = 0;
    double worst = 0;
    bool equalScales = true;
    for (int i = 1; i <= 200; ++i) {
        Env at(uv.xmin + halton(i, 2) * uv.width(), uv.ymin + halton(i, 3) * uv.height(), 0);
        double a = xu->eval(at), b = yu->eval(at), c = xv->eval(at), d = yv->eval(at), la = std::hypot(a, b), lb = std::hypot(c, d);
        if (!std::isfinite(la * lb) || la < 1e-9 || lb < 1e-9) continue;
        ++points;
        worst = std::max(worst, std::fabs(a * c + b * d) / (la * lb));
        equalScales = equalScales && std::fabs(la - lb) < 1e-9 * (la + lb);
    }
    if (points < 8) throw InputError("These functions have no usable derivatives in this range of u and v.");
    return J().yes("ok", true).raw("alongU", jsonList(curves(true), jsonCurve)).raw("alongV", jsonList(curves(false), jsonCurve))
        .yes("proved", proved).yes("orthogonal", worst < 1e-9).yes("conformal", worst < 1e-9 && equalScales).num("points", points)
        .num("worstAngle", std::acos(std::min(1.0, worst)) * 180 / kPi).str("dot", dot).str("dotTex", dotTex)
        .str("hu2", hu).str("hu2Tex", huTex).str("hv2", hv).str("hv2Tex", hvTex).done();
}

}  // namespace ot
