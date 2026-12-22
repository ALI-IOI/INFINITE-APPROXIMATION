// CurveGenerator.cpp
#include "CurveGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace ot {

CurveGenerator::CurveGenerator(const Family& fa, const Box& view, const Box& area, bool adaptive)
    : fa_(fa), view_(view), area_(area), adaptive_(adaptive) {
    h_ = std::min(view.width(), view.height()) / 250.0;
}

std::vector<Polyline> CurveGenerator::family(const std::vector<double>& cValues) const {
    std::vector<Polyline> out;
    for (double c : cValues) fa_.member(c, area_, out);
    return out;
}

// ----------------------------------------------------------------------
//  Orthogonal trajectories
// ----------------------------------------------------------------------
std::vector<Polyline> CurveGenerator::trajectories(const std::vector<Polyline>& fam, int count) const {
    struct Seed { double x, y; Local at; };
    std::vector<Seed> seeds;

    // 1) seeds on the family curves (every trajectory must cross them),
    //    taken in a spread-out order and alternating between curves
    std::vector<std::vector<Seed>> perCurve;
    for (const Polyline& p : fam) {
        std::vector<Seed> s;
        for (size_t i = 0; i < p.size(); i += 3)
            if (view_.contains(p.x(i), p.y(i))) s.push_back({p.x(i), p.y(i), p.at.empty() ? Local{p.c, NAN} : p.at[i]});
        // reorder: middle first, then quarters, then eighths, ...
        std::vector<Seed> spread;
        for (int k = 1; k <= static_cast<int>(s.size()); ++k) {
            size_t idx = static_cast<size_t>(halton(k, 2) * s.size());
            spread.push_back(s[idx]);
        }
        perCurve.push_back(spread);
    }
    for (size_t k = 0;; ++k) {
        bool any = false;
        for (auto& v : perCurve)
            if (k < v.size()) { seeds.push_back(v[k]); any = true; }
        if (!any) break;
    }
    // 2) evenly spread extra points (only when c has a formula c = c(x, y))
    if (fa_.anywhere())
        for (int k = 1; k <= 400; ++k)
            seeds.push_back({view_.xmin + halton(k, 2) * view_.width(), view_.ymin + halton(k, 3) * view_.height(), Local{}});

    // Keep trajectories apart: a seed closer than 'sep' to an existing
    // trajectory is skipped.  A grid of buckets makes this check fast.
    const double sep = std::sqrt(view_.width() * view_.height() / std::max(count, 1)) * 0.42;
    std::unordered_map<long long, std::vector<std::pair<double, double>>> grid;
    auto key = [&](long long gx, long long gy) { return gx * 1000003LL + gy; };
    auto cell = [&](double v, double lo) { return static_cast<long long>(std::floor((v - lo) / sep)); };
    auto tooClose = [&](double x, double y, double d) {  // d <= sep
        long long gx = cell(x, area_.xmin), gy = cell(y, area_.ymin);
        for (long long a = gx - 1; a <= gx + 1; ++a)
            for (long long b = gy - 1; b <= gy + 1; ++b) {
                auto it = grid.find(key(a, b));
                if (it == grid.end()) continue;
                for (auto& q : it->second)
                    if (std::hypot(q.first - x, q.second - y) < d) return true;
            }
        return false;
    };

    // A closed trajectory (circle, ellipse, ...) should be seen whole, not cut
    // by the edge of the view.
    Box inner = view_.expanded(-0.02);
    auto fitsInView = [&](const Polyline& p) {
        for (size_t i = 0; i < p.size(); ++i)
            if (!inner.contains(p.x(i), p.y(i))) return false;
        return true;
    };

    Tracer tracer(fa_, area_, h_, adaptive_);
    std::vector<Polyline> out;
    bool allowCut = false;
    auto tryAdd = [&](const Seed& s, double d) {
        if (!view_.contains(s.x, s.y) || tooClose(s.x, s.y, d)) return false;
        Polyline p = tracer.trace(s.x, s.y, s.at);
        if (p.size() < 5 || (p.closed && !allowCut && !fitsInView(p))) return false;
        for (size_t i = 0; i < p.size(); ++i)
            grid[key(cell(p.x(i), area_.xmin), cell(p.y(i), area_.ymin))].push_back({p.x(i), p.y(i)});
        if (p.closed && p.size() < 60) return false;  // a speck round a singular point, not a curve worth drawing
        out.push_back(std::move(p));
        return true;
    };
    std::vector<std::array<double, 4>> mirrors = symmetries();
    for (int pass = 0; pass < 2 && out.empty(); ++pass) {
        allowCut = pass == 1;  // second pass only if nothing fitted (e.g. zoomed in on one big ellipse)
        for (const Seed& s : seeds) {
            if (static_cast<int>(out.size()) >= count) break;
            if (!tryAdd(s, sep)) continue;
            // When the trajectories are symmetric, draw the mirror images too,
            // so the picture is as symmetric as the mathematics.  A mirror image
            // is skipped only if it lands on a trajectory already drawn (for
            // example a curve that is its own mirror image).
            for (auto& m : mirrors) tryAdd({m[0] * s.x + m[1] * s.y, m[2] * s.x + m[3] * s.y, fa_.polar ? Local{} : s.at}, 4 * h_);
        }
    }
    return out;
}

// Which mirror images (and quarter turns) map the orthogonal trajectories onto
// themselves?  Tested on sample points: the direction at the mapped point must
// be the mapped direction.  A map (a, b, c, d) sends (x, y) to (ax + by, cx + dy).
std::vector<std::array<double, 4>> CurveGenerator::symmetries() const {
    const std::array<std::array<double, 4>, 7> candidates{{
        {-1, 0, 0, 1}, {1, 0, 0, -1}, {-1, 0, 0, -1},  // mirror in the y-axis, in the x-axis, through the origin
        {0, 1, 1, 0}, {0, -1, -1, 0},                   // mirror in y = x, in y = -x
        {0, -1, 1, 0}, {0, 1, -1, 0}}};                 // quarter turns
    std::vector<std::array<double, 4>> found;
    if (fa_.parametric) return found;  // a point alone does not say which curve passes through it
    // the view must be centred on the origin, or the mapped seeds fall outside it
    double tol = 0.02 * std::max(view_.width(), view_.height());
    bool centredX = std::fabs(view_.xmin + view_.xmax) <= tol, centredY = std::fabs(view_.ymin + view_.ymax) <= tol;
    for (auto& m : candidates) {
        bool flipsX = m[0] < 0 || m[1] != 0, flipsY = m[3] < 0 || m[2] != 0;
        if ((flipsX && !centredX) || (flipsY && !centredY)) continue;
        int tested = 0;
        bool same = true;
        for (int k = 1; k <= 60 && same; ++k) {
            double x = view_.xmin + halton(k, 2) * view_.width(), y = view_.ymin + halton(k, 3) * view_.height();
            Local c1{1, NAN}, c2{1, NAN};  // starting guess when c is found numerically
            double dx1, dy1, dx2, dy2;
            if (!fa_.trajectoryDirection(x, y, c1, dx1, dy1) ||
                !fa_.trajectoryDirection(m[0] * x + m[1] * y, m[2] * x + m[3] * y, c2, dx2, dy2))
                continue;
            ++tested;
            double mx = m[0] * dx1 + m[1] * dy1, my = m[2] * dx1 + m[3] * dy1;
            same = std::fabs(mx * dy2 - my * dx2) < 1e-6;  // parallel (either way round)
        }
        if (same && tested >= 20) found.push_back(m);
    }
    return found;
}

// ----------------------------------------------------------------------
//  Numerical check: is the angle at every crossing the wanted one?
// ----------------------------------------------------------------------
OrthoCheck CurveGenerator::checkOrthogonality(const std::vector<Polyline>& fam, const std::vector<Polyline>& traj) const {
    // Tangent of a polyline at the point a fraction t along segment i.
    // At each end of the segment the tangent is a central difference that allows for
    // unequal neighbouring segments (lengths h1, h2):  d1·h2/h1 + d2·h1/h2,  which is
    // second-order accurate even where one step is short (e.g. where a loop closes).
    // The two end tangents are blended by t, so the tangent is taken at the crossing
    // itself and not at the middle of the segment; on a tightly curved trajectory (a
    // small circle) the middle can be off by half the segment's turn.
    // 'bend' = angle between the neighbouring segments; a large bend means the
    // polyline is too coarse there to give a reliable tangent.
    auto tangent = [](const Polyline& p, size_t i, double t, double& tx, double& ty, double& bend) {
        const size_t n = p.size();
        // a closed trajectory (an ellipse, a circle) ends on its first point: wrap round its seam
        const bool closed = n > 3 && p.x(0) == p.x(n - 1) && p.y(0) == p.y(n - 1);
        size_t a = i > 0 ? i - 1 : (closed ? n - 2 : i);
        size_t b = i + 2 < n ? i + 2 : (closed ? i + 2 - (n - 1) : n - 1);
        // unit tangent at vertex j, with neighbours pj (before) and nj (after)
        auto at = [&](size_t pj, size_t j, size_t nj, double& ox, double& oy) {
            double d1x = p.x(j) - p.x(pj), d1y = p.y(j) - p.y(pj), d2x = p.x(nj) - p.x(j), d2y = p.y(nj) - p.y(j);
            double h1 = std::hypot(d1x, d1y), h2 = std::hypot(d2x, d2y);
            if (h1 > 0 && h2 > 0) { ox = d1x * h2 / h1 + d2x * h1 / h2; oy = d1y * h2 / h1 + d2y * h1 / h2; }
            else if (h2 > 0) { ox = d2x; oy = d2y; }
            else { ox = d1x; oy = d1y; }
            double m = std::hypot(ox, oy);
            if (m > 0) { ox /= m; oy /= m; }
        };
        double t0x, t0y, t1x, t1y;
        at(a, i, i + 1, t0x, t0y);   // tangent at point i
        at(i, i + 1, b, t1x, t1y);   // tangent at point i+1
        tx = (1 - t) * t0x + t * t1x; ty = (1 - t) * t0y + t * t1y;
        if (tx == 0 && ty == 0) { tx = p.x(b) - p.x(a); ty = p.y(b) - p.y(a); }
        double ux = p.x(i + 1) - p.x(a), uy = p.y(i + 1) - p.y(a), vx = p.x(b) - p.x(i), vy = p.y(b) - p.y(i);
        double nu = std::hypot(ux, uy), nv = std::hypot(vx, vy);
        bend = (nu > 0 && nv > 0) ? std::acos(std::clamp((ux * vx + uy * vy) / (nu * nv), -1.0, 1.0)) : 0;
    };
    struct Seg { int curve; size_t i; };
    std::vector<Seg> famSegs;
    for (int k = 0; k < static_cast<int>(fam.size()); ++k) {
        const Polyline& p = fam[k];
        for (size_t i = 0; i + 1 < p.size(); ++i)
            if (view_.contains(p.x(i), p.y(i)) && view_.contains(p.x(i + 1), p.y(i + 1)) &&
                std::hypot(p.x(i + 1) - p.x(i), p.y(i + 1) - p.y(i)) > 1e-12)
                famSegs.push_back({k, i});
    }

    // Buckets of family segments (64 x 64 grid over the view)
    const int G = 64;
    auto gxOf = [&](double x) { return std::clamp(static_cast<int>((x - view_.xmin) / view_.width() * G), 0, G - 1); };
    auto gyOf = [&](double y) { return std::clamp(static_cast<int>((y - view_.ymin) / view_.height() * G), 0, G - 1); };
    std::vector<std::vector<int>> bucket(G * G);
    for (int s = 0; s < static_cast<int>(famSegs.size()); ++s) {
        const Polyline& p = fam[famSegs[s].curve];
        size_t i = famSegs[s].i;
        for (int a = gxOf(std::min(p.x(i), p.x(i + 1))); a <= gxOf(std::max(p.x(i), p.x(i + 1))); ++a)
            for (int b = gyOf(std::min(p.y(i), p.y(i + 1))); b <= gyOf(std::max(p.y(i), p.y(i + 1))); ++b)
                bucket[b * G + a].push_back(s);
    }

    struct Hit { double cosv, grad, fc; bool coarse; double x = 0, y = 0, ux = 0, uy = 0; };
    std::vector<Hit> hits;
    std::vector<int> stamp(famSegs.size(), -1);
    int trajSegId = 0, otherBranch = 0;
    for (const Polyline& p : traj)
        for (size_t i = 0; i + 1 < p.size(); ++i, ++trajSegId) {
            double ax = p.x(i), ay = p.y(i), bx = p.x(i + 1), by = p.y(i + 1);
            if (!view_.contains(ax, ay) || !view_.contains(bx, by)) continue;
            for (int a = gxOf(std::min(ax, bx)); a <= gxOf(std::max(ax, bx)); ++a)
                for (int b = gyOf(std::min(ay, by)); b <= gyOf(std::max(ay, by)); ++b)
                    for (int s : bucket[b * G + a]) {
                        if (stamp[s] == trajSegId) continue;  // already tested this pair
                        stamp[s] = trajSegId;
                        const Polyline& f = fam[famSegs[s].curve];
                        size_t j = famSegs[s].i;
                        // Solve A + t (B - A) = F1 + u (F2 - F1) for the crossing point
                        double rx = bx - ax, ry = by - ay, sx = f.x(j + 1) - f.x(j), sy = f.y(j + 1) - f.y(j);
                        double den = rx * sy - ry * sx;
                        if (std::fabs(den) < 1e-300) continue;
                        double t = ((f.x(j) - ax) * sy - (f.y(j) - ay) * sx) / den;
                        double u = ((f.x(j) - ax) * ry - (f.y(j) - ay) * rx) / den;
                        if (t < 0 || t >= 1 || u < 0 || u >= 1) continue;
                        // Trajectory tangent: measured from the traced points (numerical).
                        // Family tangent: exact, from the family's own equation with its own c.
                        double tx1, ty1, b1, tx2, ty2;
                        tangent(p, i, t, tx1, ty1, b1);
                        double px = ax + t * rx, py = ay + t * ry;
                        Local on{f.c, f.at.empty() ? NAN : f.at[u < 0.5 ? j : j + 1].t};
                        if (!p.at.empty()) {
                            // Several members may pass through one point.
                            // Only the member the trajectory follows (same c) is tested.
                            double ct = p.at[i].c;
                            if (std::fabs(ct - f.c) > 0.05 * (1 + std::fabs(f.c))) { ++otherBranch; continue; }
                            if (fa_.parametric) { on = p.at[t < 0.5 ? i : i + 1]; on.c = f.c; fa_.locateOn(px, py, on); }
                        }
                        if (!fa_.familyDirection(px, py, on, tx2, ty2)) { hits.push_back({1, 0, 0, false}); continue; }
                        // how far the measured angle is from the wanted one: |sin(difference)|, which is |cos| for 90 degrees
                        double wx, wy;
                        fa_.turn(tx2, ty2, wx, wy);
                        double off = std::fabs(tx1 * wy - ty1 * wx) / std::hypot(tx1, ty1);
                        hits.push_back({off, fa_.steepness(px, py, on), std::fabs(fa_.changeWithC(px, py, on)), b1 > 0.15, px, py, tx2, ty2});
                    }
        }

    OrthoCheck r;
    r.otherBranch = otherBranch;
    if (hits.empty()) return r;
    auto median = [&](double Hit::*field) {
        std::vector<double> v;
        for (const Hit& h : hits) v.push_back(h.*field);
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    };
    // Typical size of |dF/dc| over the whole view (not only at the crossings).
    std::vector<double> fcSample;
    for (int k = 1; k <= 200 && !fam.empty(); ++k) {
        const Polyline& f = fam[k % fam.size()];
        double sx = view_.xmin + halton(k, 2) * view_.width(), sy = view_.ymin + halton(k, 3) * view_.height();
        Local at{f.c, NAN};
        if (fa_.parametric) {  // only the points of the curves have a known t
            size_t i = static_cast<size_t>(halton(k, 2) * f.size());
            sx = f.x(i); sy = f.y(i); at = f.at[i];
        }
        double v = std::fabs(fa_.changeWithC(sx, sy, at));
        if (std::isfinite(v)) fcSample.push_back(v);
    }
    std::sort(fcSample.begin(), fcSample.end());
    const double medGrad = median(&Hit::grad);
    const double medFc = fcSample.empty() ? median(&Hit::fc) : fcSample[fcSample.size() / 2];
    double sum = 0;
    std::vector<const Hit*> good;
    for (const Hit& h : hits) {
        // Skipped crossings:
        //  (1) the gradient (Fx, Fy) almost vanishes: the slope is undefined there;
        //  (2) dF/dc almost vanishes: (nearly) every curve of the family passes
        //      through this point (e.g. the origin for y = cx^2), so c and the
        //      direction of the trajectory are not determined there;
        //  (3) sharp bend: the drawn polyline is too coarse to measure a tangent.
        bool singular = !(h.grad > 1e-3 * medGrad) || !(h.fc > 0.02 * medFc);
        if (singular || h.coarse) { ++r.skippedSingular; continue; }
        ++r.crossings;
        sum += h.cosv;
        r.maxAbsCos = std::max(r.maxAbsCos, h.cosv);
        good.push_back(&h);
    }
    if (r.crossings > 0) r.meanAbsCos = sum / r.crossings;

    // Right-angle marks at every tested crossing.  (A crossing found twice,
    // where it falls on the end of a segment, gets one mark.)
    double same = 0.002 * std::min(view_.width(), view_.height());
    for (const Hit* h : good) {
        bool repeat = false;
        for (size_t k = 0; k < r.marks.size() && !repeat; k += 4)
            repeat = std::hypot(r.marks[k] - h->x, r.marks[k + 1] - h->y) < same;
        if (!repeat) r.marks.insert(r.marks.end(), {h->x, h->y, h->ux, h->uy});
    }
    return r;
}

}  // namespace ot
