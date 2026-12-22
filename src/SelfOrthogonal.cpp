// SelfOrthogonal.cpp
#include "SelfOrthogonal.h"

#include <cmath>
#include <complex>
#include <vector>

#include "Expr.h"

namespace ot {

SelfOrthogonal findSelfOrthogonal(const Family& fa, const Box& view) {
    SelfOrthogonal r;
    if (fa.linearInC || fa.parametric) return r;   // one member through each point, or no equation to scan
    using Complex = std::complex<double>;
    struct Sample { Complex z, turn; };             // the point, and e^(-2iφ) for one direction φ there
    std::vector<Sample> got;
    for (int i = 1; i <= 24; ++i) {
        // shrunk a little off centre: on the axes two members can fall together (a flat ellipse, a double line)
        double x = view.xmin + (0.0137 + 0.97 * halton(i, 2)) * view.width(), y = view.ymin + (0.0091 + 0.97 * halton(i, 3)) * view.height();
        std::vector<Local> m = fa.members(x, y);
        std::vector<Complex> dirs;                  // direction doubled, so φ and φ + 180° are the same
        for (const Local& s : m) {
            double dx, dy;
            if (fa.familyDirection(x, y, s, dx, dy)) dirs.push_back(Complex(dx, dy) * Complex(dx, dy));
        }
        if (dirs.empty()) continue;
        for (const Complex& d : dirs) {             // turning by 90° changes the sign of the doubled direction
            bool partner = false;
            for (const Complex& o : dirs) partner = partner || std::abs(d + o) < 1e-6;
            if (!partner) return r;
        }
        got.push_back({Complex(x, y), std::conj(dirs[0])});
    }
    if (got.size() < 6) return r;
    r.found = true;
    r.points = static_cast<int>(got.size());
    const std::string own = "At " + std::to_string(r.points) + " test points the members of the family through the point cross each other at right angles, so the family is its own set of orthogonal trajectories.";

    // Confocal parabolas with focus w: Im((z - w) e^(-2iφ)) = 0. Two points give w, the others must agree.
    auto agree = [&](auto expression) {
        for (const Sample& s : got) {
            Complex e = expression(s.z) * s.turn;
            if (std::fabs(e.imag()) > 1e-5 * (1 + std::abs(e))) return false;
        }
        return true;
    };
    {
        const Sample &a = got[0], &b = got[1];
        // Im(z t) = Im(w t) = wx ty + wy tx
        double det = a.turn.imag() * b.turn.real() - b.turn.imag() * a.turn.real();
        if (std::fabs(det) > 1e-9) {
            double p = (a.z * a.turn).imag(), q = (b.z * b.turn).imag();
            Complex w((p * b.turn.real() - q * a.turn.real()) / det, (a.turn.imag() * q - b.turn.imag() * p) / det);
            if (agree([&](Complex z) { return z - w; })) {
                r.name = "Confocal parabolas";
                r.text = own + " These are confocal parabolas: they all share the focus (" + formatNumber(std::round(w.real() * 1e6) / 1e6) + ", " +
                         formatNumber(std::round(w.imag() * 1e6) / 1e6) + ").";
                return r;
            }
        }
    }
    // Ellipses and hyperbolas with foci ±f: Im((z² - f²) e^(-2iφ)) = 0, where f² is a real number.
    for (const Sample& s : got) {
        if (std::fabs(s.turn.imag()) < 1e-3) continue;
        double w = (s.z * s.z * s.turn).imag() / s.turn.imag();
        if (std::fabs(w) > 1e-6 && agree([&](Complex z) { return z * z - w; })) {
            const std::string f = formatNumber(std::round(std::sqrt(std::fabs(w)) * 1e6) / 1e6);
            r.name = "Confocal ellipses and hyperbolas";
            r.text = own + " These are confocal ellipses and hyperbolas: they all share the foci " +
                     (w > 0 ? "(−" + f + ", 0) and (" + f + ", 0)." : "(0, −" + f + ") and (0, " + f + ").");
        }
        break;
    }
    if (r.name.empty()) r.text = own;
    return r;
}

}  // namespace ot
