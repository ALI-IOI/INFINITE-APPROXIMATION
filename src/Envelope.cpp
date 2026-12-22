// Envelope.cpp - the envelope of a family: the curve that touches every member.
//
// On the envelope both F(x, y, c) = 0 and ∂F/∂c = 0 hold. For every value of c the program follows the member and looks
// for the points where ∂F/∂c changes sign, then improves them with Newton's method. When F is of degree 2 in c, the
// parameter is also eliminated by hand: b² - 4ac = 0. Points where the member itself is singular are left out, and the
// direction of the envelope is compared with the direction of the member, because "touches" is a claim that can be tested.
#include <algorithm>
#include <cmath>

#include "Contour.h"
#include "Differentiator.h"
#include "FamilyAnalyzer.h"
#include "Json.h"
#include "ParametricFamily.h"
#include "Request.h"
#include "Tokenizer.h"

namespace ot {

using namespace E;

namespace {

struct Touch { double x, y, c, dx, dy; };   // a point of the envelope and the tangent of its member

// Joins the points found for neighbouring values of c into curves.
std::vector<std::vector<Touch>> join(const std::vector<std::vector<Touch>>& rows, double reach) {
    std::vector<std::vector<Touch>> open, done;
    for (const std::vector<Touch>& row : rows) {
        std::vector<bool> used(row.size(), false);
        std::vector<std::vector<Touch>> next;
        for (std::vector<Touch>& line : open) {
            int best = -1;
            double least = reach;
            for (size_t i = 0; i < row.size(); ++i) {
                double d = std::hypot(row[i].x - line.back().x, row[i].y - line.back().y);
                if (!used[i] && d < least) { least = d; best = static_cast<int>(i); }
            }
            if (best < 0) { done.push_back(line); continue; }
            used[best] = true;
            line.push_back(row[best]);
            next.push_back(line);
        }
        for (size_t i = 0; i < row.size(); ++i) if (!used[i]) next.push_back({row[i]});
        open = next;
    }
    done.insert(done.end(), open.begin(), open.end());
    return done;
}

}  // namespace

std::string envelope(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    const std::string& cn = fa.paramName;
    std::vector<Step> steps;
    std::vector<Polyline> curves;
    std::string equation, equationTex;
    double worst = 0;   // largest angle (degrees) between the envelope and the member it touches
    int points = 0;

    auto none = [&](const std::string& why) {
        return J().yes("ok", true).yes("found", false).str("why", why).raw("steps", "[]").raw("curves", "[]").done();
    };

    std::vector<double> cs = p.settings.cValues;
    double lo = *std::min_element(cs.begin(), cs.end()), hi = *std::max_element(cs.begin(), cs.end());
    if (hi - lo < 1e-9) { lo -= 1; hi += 1; }
    const double reach = 0.12 * std::min(p.settings.view.width(), p.settings.view.height());

    std::vector<std::vector<Touch>> rows;
    if (auto* par = dynamic_cast<const ParametricFamily*>(&fa)) {
        // x_t y_c - y_t x_c = 0: neighbouring members do not move apart there
        Box tc{par->tMin(), par->tMax(), lo, hi};
        std::vector<Polyline> found;
        contour([&](double t, double c) { return par->changeWithC(0, 0, {c, t}); }, tc, 160, NAN, found);
        for (const Polyline& f : found) {
            std::vector<std::vector<Touch>> line;
            for (size_t i = 0; i < f.size(); ++i) {
                Touch k{0, 0, f.y(i), 0, 0};
                Local s{f.y(i), f.x(i)};
                par->point(s, k.x, k.y);
                if (par->familyDirection(k.x, k.y, s, k.dx, k.dy) && p.area.contains(k.x, k.y)) line.push_back({k});
            }
            for (auto& l : join(line, reach)) rows.push_back(l);
        }
        steps.push_back({"Where neighbouring curves meet", "x_t·y_" + cn + " − y_t·x_" + cn + " = 0"});
    } else {
        if (fa.linearInC)
            return none("The equation is linear in " + cn + ", so exactly one curve passes through each ordinary point. Neighbouring curves do not touch a common curve, and there is no envelope.");
        const FamilyAnalyzer& eq = dynamic_cast<const FamilyAnalyzer&>(fa);
        steps.push_back({"The family", "F = " + eq.F->str() + " = 0", "F = " + eq.F->tex() + " = 0"});
        steps.push_back({"Differentiate with respect to " + cn + " and set it to 0", "∂F/∂" + cn + " = " + eq.Fc->str() + " = 0",
                         "\\frac{\\partial F}{\\partial " + cn + "} = " + eq.Fc->tex() + " = 0"});
        try {
            Ptr Fcc = Differentiator::partial(eq.Fc, C);
            if (!Fcc->dependsOn(C)) {   // F = a c² + b c + d
                Ptr a = Simplifier::simplify(div(Fcc, num(2))), b = Simplifier::simplify(eq.Fc->substitute(C, num(0))), d = Simplifier::simplify(eq.F->substitute(C, num(0)));
                TermList D = Simplifier::toTerms(sub(E::pow(b, num(2)), mul(num(4), mul(a, d))));
                double least = 0;
                for (const Term& t : D) least = least == 0 ? std::fabs(t.coef) : std::min(least, std::fabs(t.coef));
                for (Term& t : D) t.coef /= least;
                if (!D.empty()) {
                    Ptr e = Simplifier::fromTerms(D);
                    equation = e->str() + " = 0";
                    equationTex = e->tex() + " = 0";
                    steps.push_back({"F is of degree 2 in " + cn + ": both equations hold when the discriminant is 0",
                                     "(" + b->str() + ")^2 − 4·(" + a->str() + ")·(" + d->str() + ") = 0   ⇒   " + equation,
                                     "\\left(" + b->tex() + "\\right)^{2} - 4 \\left(" + a->tex() + "\\right)\\left(" + d->tex() + "\\right) = 0 \\;\\Rightarrow\\; " + equationTex});
                }
            }
        } catch (const InputError&) { /* too large: the numerical envelope is still drawn */ }
        const int N = 120;
        for (int k = 0; k <= N; ++k) {
            double c = lo + (hi - lo) * k / N;
            std::vector<Polyline> curve;
            if (fa.polar) fa.member(c, p.area, curve);
            else contour([&](double x, double y) { return fa.value(x, y, c); }, p.area, 80, c, curve);
            std::vector<Touch> row;
            for (const Polyline& f : curve)
                for (size_t i = 0; i + 1 < f.size(); ++i) {
                    auto fcAt = [&](double x, double y, size_t j) { return fa.changeWithC(x, y, f.at.empty() ? Local{c, NAN} : f.at[j]); };
                    double u = fcAt(f.x(i), f.y(i), i), v = fcAt(f.x(i + 1), f.y(i + 1), i + 1);
                    if (!std::isfinite(u) || !std::isfinite(v) || (u > 0) == (v > 0)) continue;
                    double s = u / (u - v), x = f.x(i) + s * (f.x(i + 1) - f.x(i)), y = f.y(i) + s * (f.y(i + 1) - f.y(i));
                    if (!fa.polar) {   // Newton in x and y on F = 0, ∂F/∂c = 0, with numerical derivatives of ∂F/∂c
                        const double e = 1e-5 * (1 + std::fabs(x) + std::fabs(y));
                        bool ok = true;
                        for (int it = 0; it < 12 && ok; ++it) {
                            double f0 = fa.value(x, y, c), g0 = fa.valueC(x, y, c), gx, gy;
                            if (!fa.normal(x, y, {c, NAN}, gx, gy)) { ok = false; break; }
                            double hx = (fa.valueC(x + e, y, c) - fa.valueC(x - e, y, c)) / (2 * e), hy = (fa.valueC(x, y + e, c) - fa.valueC(x, y - e, c)) / (2 * e);
                            double det = gx * hy - gy * hx;
                            if (!std::isfinite(det) || std::fabs(det) < 1e-12) { ok = false; break; }
                            double sx = (f0 * hy - g0 * gy) / det, sy = (gx * g0 - hx * f0) / det;
                            if (std::hypot(sx, sy) > reach) { ok = false; break; }
                            x -= sx; y -= sy;
                            if (std::hypot(sx, sy) < 1e-12) break;
                        }
                        if (!ok || !(std::fabs(fa.valueC(x, y, c)) < 1e-6 * (1 + std::fabs(u) + std::fabs(v)))) continue;
                    }
                    Touch t{x, y, c, 0, 0};
                    if (fa.familyDirection(x, y, {c, f.at.empty() ? NAN : f.at[i].t}, t.dx, t.dy)) row.push_back(t);
                }
            // the same point can be found twice, at the end of a segment
            std::vector<Touch> once;
            for (const Touch& t : row) {
                bool again = false;
                for (const Touch& o : once) again = again || std::hypot(o.x - t.x, o.y - t.y) < 1e-6 * reach;
                if (!again) once.push_back(t);
            }
            rows.push_back(once);
        }
        rows = join(rows, reach);
    }

    for (const std::vector<Touch>& line : rows) {
        if (line.size() < 4) continue;
        Polyline curve;
        double off = 0;
        int measured = 0;
        for (size_t i = 0; i < line.size(); ++i) {
            curve.add(line[i].x, line[i].y);
            if (i == 0 || i + 1 == line.size()) continue;
            double ex = line[i + 1].x - line[i - 1].x, ey = line[i + 1].y - line[i - 1].y, n = std::hypot(ex, ey);
            if (n < 1e-9) continue;
            ++measured;
            off = std::max(off, std::fabs(ex * line[i].dy - ey * line[i].dx) / n);
        }
        if (measured < 2 || off > 0.35) continue;   // it crosses the members instead of touching them: not an envelope
        worst = std::max(worst, std::asin(std::min(1.0, off)) * 180 / 3.14159265358979323846);
        points += static_cast<int>(line.size());
        curves.push_back(curve);
    }
    if (curves.empty())
        return none("No curve that touches the members was found for " + cn + " from " + formatNumber(lo) + " to " + formatNumber(hi) + " in this view.");
    steps.push_back({"Check", "At " + std::to_string(points) + " points the envelope and the member it touches differ in direction by at most " + jsonNumber(worst) +
                                  " degrees (measured from the drawn points)."});
    return J().yes("ok", true).yes("found", true).str("equation", equation).str("equationTex", equationTex).num("points", points).num("worstAngle", worst)
        .raw("steps", jsonSteps(steps, p.settings.param)).raw("curves", jsonList(curves, jsonCurve)).done();
}

}  // namespace ot
