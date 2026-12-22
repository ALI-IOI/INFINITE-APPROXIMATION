// Envelope.cpp - the envelope of a family: the curve that touches every member.
//
// On the envelope both F(x, y, c) = 0 and ∂F/∂c = 0 hold. For every value of c the program follows the member and looks
// for the points where ∂F/∂c changes sign or comes closest to 0, then improves them with Newton's method. When F is of
// degree 2 in c, the parameter is also eliminated by hand: b² - 4ac = 0. Both equations also hold where the member itself
// is singular (a cusp, a point where it crosses itself: Fx = Fy = 0), so those points are left out. The direction of the
// envelope is compared with the direction of the member, because "touches" is a claim that can be tested.
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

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

double median(std::vector<double> v) {
    if (v.empty()) return NAN;
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

// "Is it 0 here?" needs a scale: the middle size of f on a small circle round the point.
double sizeAround(const std::function<double(double, double)>& f, double x, double y, double radius) {
    std::vector<double> sizes;
    for (int i = 0; i < 8; ++i) {
        double a = 0.3 + i * 0.7853981633974483, v = std::fabs(f(x + radius * std::cos(a), y + radius * std::sin(a)));
        if (std::isfinite(v)) sizes.push_back(v);
    }
    return median(sizes);
}

// Newton's method for g(t) = 0 with a numerical derivative; t moves at most by reach.
double rootNear(const std::function<double(double)>& g, double t, double e, double reach) {
    const double start = t;
    for (int it = 0; it < 40; ++it) {
        double slope = (g(t + e) - g(t - e)) / (2 * e), step = g(t) / slope;
        if (!std::isfinite(step) || std::fabs(t - step - start) > reach) break;
        t -= step;
        if (std::fabs(step) < 1e-13 * (1 + std::fabs(t))) break;
    }
    return t;
}

// Where the envelope moves fast, the next point is far away but lies along both tangents.
bool follows(const Touch& a, const Touch& b, double d) {
    double ex = (b.x - a.x) / d, ey = (b.y - a.y) / d;
    return std::fabs(ex * a.dy - ey * a.dx) < 0.35 && std::fabs(ex * b.dy - ey * b.dx) < 0.35;
}

// Joins the points found for neighbouring values of c into curves.
std::vector<std::vector<Touch>> join(const std::vector<std::vector<Touch>>& rows, double reach) {
    std::vector<std::vector<Touch>> open, done;
    for (const std::vector<Touch>& row : rows) {
        std::vector<bool> used(row.size(), false);
        std::vector<std::vector<Touch>> next;
        for (std::vector<Touch>& line : open) {
            int best = -1;
            double least = 4 * reach;
            for (size_t i = 0; i < row.size(); ++i) {
                double d = std::hypot(row[i].x - line.back().x, row[i].y - line.back().y);
                if (!used[i] && d < least && (d < reach || follows(line.back(), row[i], d))) { least = d; best = static_cast<int>(i); }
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

// x and y taken out of a sum as far as every term has them: x^2 - x^2 y  ->  x, 1 - y
std::vector<Ptr> factorsOf(TermList terms) {
    std::vector<Ptr> out;
    for (const char* name : {"x", "y"}) {
        double least = 1e9;
        for (const Term& t : terms) { auto f = t.factors.find(name); least = std::min(least, f == t.factors.end() ? 0 : f->second.power); }
        if (!(least > 0)) continue;
        for (Term& t : terms) {
            auto f = t.factors.find(name);
            f->second.power -= least;
            if (f->second.power == 0) t.factors.erase(f);
        }
        out.push_back(var(name[0] == 'x' ? X : Y, name));
    }
    Ptr rest = Simplifier::simplify(Simplifier::fromTerms(terms));
    if (rest->dependsOn(X) || rest->dependsOn(Y)) out.push_back(rest);
    return out;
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
    std::unique_ptr<TermList> discriminant;

    auto none = [&](const std::string& why) {
        return J().yes("ok", true).yes("found", false).str("why", why).raw("steps", "[]").raw("curves", "[]").done();
    };

    std::vector<double> cs = p.settings.cValues;
    double lo = *std::min_element(cs.begin(), cs.end()), hi = *std::max_element(cs.begin(), cs.end());
    if (hi - lo < 1e-9) { lo -= 1; hi += 1; }
    const double small = std::min(p.settings.view.width(), p.settings.view.height()), reach = 0.12 * small, ring = 0.01 * small;

    std::vector<std::vector<Touch>> rows;
    if (auto* par = dynamic_cast<const ParametricFamily*>(&fa)) {
        // x_t y_c - y_t x_c = 0: neighbouring members do not move apart there
        Box tc{par->tMin(), par->tMax(), lo, hi};
        const double dt = 0.01 * tc.width(), e = 1e-4 * tc.width();
        auto J = [&](double t, double c) { return par->changeWithC(0, 0, {c, t}); };
        auto dJ = [&](double t, double c) { return J(t + e, c) - J(t - e, c); };
        auto speed = [&](double t, double c) { double a, b; return par->normal(0, 0, {c, t}, a, b) ? std::hypot(a, b) : NAN; };
        auto around = [&](const std::function<double(double, double)>& g, double t, double c) {
            std::vector<double> v;
            for (double d : {-dt, -dt / 2, dt / 2, dt}) { double a = std::fabs(g(t + d, c)); if (std::isfinite(a)) v.push_back(a); }
            return median(v);
        };
        // J changes sign, or only touches 0 (there its derivative changes sign)
        for (const std::function<double(double, double)>& g : {std::function<double(double, double)>(J), std::function<double(double, double)>(dJ)}) {
            std::vector<Polyline> found;
            contour(g, tc, 160, NAN, found);
            for (const Polyline& f : found) {
                std::vector<std::vector<Touch>> line;
                for (size_t i = 0; i < f.size(); ++i) {
                    const double c = f.y(i), t = rootNear([&](double u) { return g(u, c); }, f.x(i), e, dt);
                    if (!(std::fabs(J(t, c)) <= 1e-6 * around(J, t, c)) || speed(t, c) < 1e-3 * around(speed, t, c)) continue;
                    Touch k{0, 0, c, 0, 0};
                    Local s{c, t};
                    par->point(s, k.x, k.y);
                    if (par->familyDirection(k.x, k.y, s, k.dx, k.dy) && p.area.contains(k.x, k.y)) line.push_back({k});
                }
                for (auto& l : join(line, reach)) rows.push_back(l);
            }
            if (!rows.empty()) break;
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
                    discriminant = std::make_unique<TermList>(D);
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
            double largest = 0;   // of ∂F/∂c on this member
            for (const Polyline& f : curve)
                for (size_t i = 0; i < f.size(); ++i) {
                    double v = std::fabs(fa.changeWithC(f.x(i), f.y(i), f.at.empty() ? Local{c, NAN} : f.at[i]));
                    if (std::isfinite(v)) largest = std::max(largest, v);
                }
            for (const Polyline& f : curve)
                for (size_t i = 0; i + 1 < f.size(); ++i) {
                    auto fcAt = [&](double x, double y, size_t j) { return fa.changeWithC(x, y, f.at.empty() ? Local{c, NAN} : f.at[j]); };
                    double u = fcAt(f.x(i), f.y(i), i), v = fcAt(f.x(i + 1), f.y(i + 1), i + 1);
                    if (!std::isfinite(u) || !std::isfinite(v)) continue;
                    const bool crosses = (u > 0) != (v > 0);
                    if (!crosses) {   // closest to 0 at i, without a change of sign
                        if (fa.polar || i == 0 || !(std::fabs(u) <= std::fabs(v))) continue;
                        double before = fcAt(f.x(i - 1), f.y(i - 1), i - 1);
                        if (!(std::fabs(u) < std::fabs(before)) || (before > 0) != (u > 0)) continue;
                    }
                    double s = crosses ? u / (u - v) : 0, x = f.x(i) + s * (f.x(i + 1) - f.x(i)), y = f.y(i) + s * (f.y(i + 1) - f.y(i));
                    if (!fa.polar) {   // Newton in x and y on F = 0, ∂F/∂c = 0, with numerical derivatives of ∂F/∂c
                        const double e = 1e-5 * (1 + std::fabs(x) + std::fabs(y));
                        bool ok = true;
                        for (int it = 0; it < 60 && ok; ++it) {   // at a double zero every step only halves the error
                            double f0 = fa.value(x, y, c), g0 = fa.valueC(x, y, c), gx, gy;
                            if (!fa.normal(x, y, {c, NAN}, gx, gy)) { ok = false; break; }
                            double hx = (fa.valueC(x + e, y, c) - fa.valueC(x - e, y, c)) / (2 * e), hy = (fa.valueC(x, y + e, c) - fa.valueC(x, y - e, c)) / (2 * e);
                            double det = gx * hy - gy * hx;
                            if (!std::isfinite(det)) ok = false;
                            if (!ok || std::fabs(det) < 1e-14 * std::hypot(gx, gy) * std::hypot(hx, hy) || det == 0) break;
                            double sx = (f0 * hy - g0 * gy) / det, sy = (gx * g0 - hx * f0) / det;
                            if (std::hypot(sx, sy) > reach) { ok = false; break; }
                            x -= sx; y -= sy;
                            if (std::hypot(sx, sy) < 1e-12) break;
                        }
                        auto F = [&](double a, double b) { return fa.value(a, b, c); };
                        auto Fc = [&](double a, double b) { return fa.valueC(a, b, c); };
                        if (!ok || !(std::fabs(F(x, y)) <= 1e-6 * sizeAround(F, x, y, ring)) || !(std::fabs(Fc(x, y)) <= 1e-6 * sizeAround(Fc, x, y, ring))) continue;
                        if (sizeAround(Fc, x, y, ring) < 1e-10 * largest) continue;   // it only fades away, as e^x does on the left
                    }
                    const Local here{c, f.at.empty() ? NAN : f.at[i].t};
                    auto steep = [&](double a, double b) { double gx, gy; return fa.normal(a, b, here, gx, gy) ? std::hypot(gx, gy) : NAN; };
                    if (steep(x, y) < 1e-3 * sizeAround(steep, x, y, ring)) continue;   // the member is singular here
                    Touch t{x, y, c, 0, 0};
                    if (fa.familyDirection(x, y, here, t.dx, t.dy)) row.push_back(t);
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
        // sin of the angle between the envelope and the member at every point; NAN at the ends and at a cusp of the envelope,
        // where it turns round and the line through the two neighbours says nothing about its direction
        std::vector<double> off(line.size(), NAN);
        int measured = 0, bad = 0;
        for (size_t i = 1; i + 1 < line.size(); ++i) {
            double ax = line[i].x - line[i - 1].x, ay = line[i].y - line[i - 1].y, bx = line[i + 1].x - line[i].x, by = line[i + 1].y - line[i].y;
            double n = std::hypot(ax + bx, ay + by);
            if (n < 1e-9 || ax * bx + ay * by < 0.5 * std::hypot(ax, ay) * std::hypot(bx, by)) continue;
            off[i] = std::fabs((ax + bx) * line[i].dy - (ay + by) * line[i].dx) / n;
            ++measured;
            bad += off[i] > 0.35;
        }
        if (measured < 2 || 4 * bad > measured) continue;   // it crosses the members instead of touching them: not an envelope
        // the line is drawn whole, cusps included; only a wrong join cuts it
        Polyline curve;
        auto finish = [&]() {
            if (curve.size() >= 4) { points += static_cast<int>(curve.size()); curves.push_back(curve); }
            curve.pts.clear();
        };
        for (size_t i = 0; i < line.size(); ++i) {
            if (off[i] > 0.35) { finish(); continue; }
            if (off[i] > 0) worst = std::max(worst, std::asin(std::min(1.0, off[i])) * 180 / 3.14159265358979323846);
            curve.add(line[i].x, line[i].y);
        }
        finish();
    }
    if (curves.empty())
        return none("This method found no curve that touches the members, for " + cn + " from " + formatNumber(lo) + " to " + formatNumber(hi) + " in this view.");
    if (discriminant) {
        // x and y can be factors of the discriminant; a factor that is 0 nowhere on the envelope is not part of it
        std::vector<Ptr> parts = factorsOf(*discriminant), kept;
        std::string left;
        for (const Ptr& part : parts) {
            auto value = [&](double x, double y) { return part->eval(Env(x, y, 0)); };
            int zero = 0, tried = 0;
            for (const Polyline& f : curves)
                for (size_t i = 0; i < f.size(); i += 5) { ++tried; zero += std::fabs(value(f.x(i), f.y(i))) <= 0.01 * sizeAround(value, f.x(i), f.y(i), ring); }
            if (20 * zero >= tried) kept.push_back(part);
            else left += (left.empty() ? "" : ", ") + part->str() + " = 0";
        }
        if (!left.empty() && !kept.empty()) {
            Ptr e = kept[0];
            for (size_t i = 1; i < kept.size(); ++i) e = mul(e, kept[i]);
            equation = e->str() + " = 0";
            equationTex = e->tex() + " = 0";
            steps.push_back({"Leave out the factor that does not touch the curves", left + " is not part of the envelope   ⇒   " + equation,
                             "\\Rightarrow\\; " + equationTex});
        }
        steps.push_back({"What the discriminant shows", "The discriminant contains the envelope. Its other parts, if there are any, are places where the curves have a cusp, cross themselves or all meet."});
    }
    steps.push_back({"Check", "At " + std::to_string(points) + " points the envelope and the member it touches differ in direction by at most " + jsonNumber(worst) +
                                  " degrees (measured from the drawn points)."});
    return J().yes("ok", true).yes("found", true).str("equation", equation).str("equationTex", equationTex).num("points", points).num("worstAngle", worst)
        .raw("steps", jsonSteps(steps, p.settings.param)).raw("curves", jsonList(curves, jsonCurve)).done();
}

}  // namespace ot
