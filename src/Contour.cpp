// Contour.cpp
#include "Contour.h"

#include <array>
#include <cmath>

namespace ot {

// MARCHING SQUARES: evaluate F on a grid; wherever F changes sign along a
// grid edge the curve F = 0 crosses that edge (position by linear
// interpolation). Inside each cell the crossings are joined by a segment,
// and the segments are then chained into long polylines.
void contour(const std::function<double(double, double)>& f, const Box& area, int cells, double c, std::vector<Polyline>& out) {
    const int N = cells;
    const double dx = area.width() / N, dy = area.height() / N;
    // The grid is shifted by an "odd" fraction of a cell so that grid points
    // do not fall exactly on nice values such as x = 0 (where F may be exactly 0).
    const double x0 = area.xmin - 0.3719 * dx, y0 = area.ymin - 0.2853 * dy;
    std::vector<double> v((N + 1) * (N + 1));
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) v[j * (N + 1) + i] = f(x0 + i * dx, y0 + j * dy);
    auto val = [&](int i, int j) { return v[j * (N + 1) + i]; };

    // Edge numbering: horizontal edges first, then vertical edges.
    const int HCOUNT = N * (N + 1), TOTAL = HCOUNT + (N + 1) * N;
    auto hId = [&](int i, int j) { return j * N + i; };              // (i,j)-(i+1,j)
    auto vId = [&](int i, int j) { return HCOUNT + j * (N + 1) + i; };  // (i,j)-(i,j+1)
    std::vector<double> ex(TOTAL, NAN), ey(TOTAL, NAN);

    auto crossing = [&](int id, double xa, double ya, double va, double xb, double yb, double vb) {
        if (!std::isfinite(va) || !std::isfinite(vb) || (va > 0) == (vb > 0)) return;
        double t = va / (va - vb);
        double px = xa + t * (xb - xa), py = ya + t * (yb - ya);
        double fp = f(px, py);
        // A sign change across a pole (e.g. 1/x) is not a real crossing: F stays large there.
        if (!std::isfinite(fp)) return;
        if (std::fabs(fp) > 0.05 * (std::fabs(va) + std::fabs(vb))) {   // far from a straight line: halve the interval instead
            double lo = 0, hi = 1, m = t;
            for (int k = 0; k < 40; ++k) {
                m = (lo + hi) / 2;
                fp = f(xa + m * (xb - xa), ya + m * (yb - ya));
                if (!std::isfinite(fp)) return;
                if ((fp > 0) == (va > 0)) lo = m; else hi = m;
            }
            if (std::fabs(fp) > 1e-3 * (std::fabs(va) + std::fabs(vb))) return;
            px = xa + m * (xb - xa); py = ya + m * (yb - ya);
        }
        ex[id] = px; ey[id] = py;
    };
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) {
            double x = x0 + i * dx, y = y0 + j * dy;
            if (i < N) crossing(hId(i, j), x, y, val(i, j), x + dx, y, val(i + 1, j));
            if (j < N) crossing(vId(i, j), x, y, val(i, j), x, y + dy, val(i, j + 1));
        }

    // Segments inside each cell
    std::vector<std::array<int, 2>> segs;
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            int bottom = hId(i, j), top = hId(i, j + 1), left = vId(i, j), right = vId(i + 1, j);
            std::vector<int> e;
            for (int id : {bottom, right, top, left})
                if (!std::isnan(ex[id])) e.push_back(id);
            if (e.size() == 2) segs.push_back({e[0], e[1]});
            else if (e.size() == 4) {  // saddle cell: use the centre value to decide
                double centre = f(x0 + (i + 0.5) * dx, y0 + (j + 0.5) * dy);
                if ((centre > 0) == (val(i, j) > 0)) { segs.push_back({bottom, right}); segs.push_back({top, left}); }
                else { segs.push_back({bottom, left}); segs.push_back({right, top}); }
            }
        }

    // Chain segments that share an edge into polylines.
    std::vector<std::array<int, 2>> adj(TOTAL, {-1, -1});
    for (int s = 0; s < static_cast<int>(segs.size()); ++s)
        for (int id : segs[s]) (adj[id][0] < 0 ? adj[id][0] : adj[id][1]) = s;
    std::vector<bool> used(segs.size(), false);
    auto walk = [&](int seg, int edge, std::vector<int>& chain) {  // follow from 'edge' away from 'seg'
        while (true) {
            int next = adj[edge][0] == seg ? adj[edge][1] : adj[edge][0];
            if (next < 0 || used[next]) return;
            used[next] = true;
            edge = segs[next][0] == edge ? segs[next][1] : segs[next][0];
            chain.push_back(edge);
            seg = next;
        }
    };
    for (int s = 0; s < static_cast<int>(segs.size()); ++s) {
        if (used[s]) continue;
        used[s] = true;
        std::vector<int> fwd{segs[s][1]}, back;
        walk(s, segs[s][1], fwd);
        walk(s, segs[s][0], back);
        Polyline p;
        p.c = c;
        for (auto it = back.rbegin(); it != back.rend(); ++it) p.add(ex[*it], ey[*it]);
        p.add(ex[segs[s][0]], ey[segs[s][0]]);
        for (int id : fwd) p.add(ex[id], ey[id]);
        if (p.size() >= 3) out.push_back(p);
    }
}

}  // namespace ot
