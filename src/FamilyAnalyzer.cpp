// FamilyAnalyzer.cpp
#include "FamilyAnalyzer.h"

#include <algorithm>
#include <cmath>

#include "Contour.h"
#include "Differentiator.h"
#include "Simplifier.h"

namespace ot {

using namespace E;

namespace {
constexpr double kPi = 3.14159265358979323846;

// Put brackets around a sum so that "(2x + 1)·dy/dx" reads correctly.
std::string wrap(const Ptr& p) {
    std::string s = p->str();
    return (p->prec() <= P_ADD || p->prec() == P_NEG) ? "(" + s + ")" : s;
}
std::string wrapTex(const Ptr& p) {
    std::string s = p->tex();
    return (p->prec() <= P_ADD || p->prec() == P_NEG) ? "\\left(" + s + "\\right)" : s;
}
const std::string kSo = " \\;\\Rightarrow\\; ";   // the arrow between two parts of one step
bool isZero(const Ptr& p) { return isNum(p, 0); }
}  // namespace

FamilyAnalyzer::FamilyAnalyzer(const Equation& eq, bool isExplicit, char param, double degrees)
    : FamilyAnalyzer(eq, isExplicit, param, degrees, false) {}

FamilyAnalyzer::FamilyAnalyzer(const Equation& eq, bool isExplicit, char param, double degrees, bool isPolar)
    : isExplicit_(isExplicit) {
    paramName = std::string(1, param);
    polar = isPolar;
    if (polar) { xn = "\xCE\xB8"; yn = "r"; }
    setAngle(degrees);
    setUp(eq);
    deriveSymbolically(eq);
}

void FamilyAnalyzer::setUp(const Equation& eq) {
    if (isExplicit_) {
        // y = f(x, c): the left side must be exactly y.
        if (eq.hasEquals && eq.lhsText != yn)
            throw InputError("For the explicit type the left side must be just '" + yn + "' (you typed '" + eq.lhsText +
                             "'). Choose the implicit type F(x, y, c) = 0 for other forms.");
        explicitRhs_ = eq.hasEquals ? eq.rhs : eq.lhs;
        if (explicitRhs_->dependsOn(Y))
            throw InputError("In the explicit type y = f(x, " + paramName +
                             ") the right side must not contain y. Choose the implicit type instead.");
        F = sub(var(Y, yn), explicitRhs_);
    } else {
        if (!eq.hasEquals)
            throw InputError("An implicit equation needs an '=' sign, for example x^2 + y^2 = " + paramName +
                             ". (For F(x, y, " + paramName + ") = 0 type '= 0' at the end.)");
        F = sub(eq.lhs, eq.rhs);
    }
    if (!F->dependsOn(C))
        throw InputError("The equation does not contain the parameter '" + paramName +
                         "', so it is ONE curve, not a family of curves. Example of a family: " +
                         (polar ? "r = " + paramName + "(1 + cos(t))." : "y = " + paramName + "x^2."));
    if (!F->dependsOn(X) && !F->dependsOn(Y))
        throw InputError(polar ? "The equation contains neither r nor t (the angle), so it does not describe curves."
                               : "The equation contains neither x nor y, so it does not describe curves in the xy-plane.");
}

// F times every denominator that contains the parameter.
static Ptr withoutDenominators(const Ptr& F) {
    const TermList T = Simplifier::toTerms(F);
    Ptr out = num(0);
    for (const Term& t : T) {
        Term top = t;
        for (const Term& other : T)
            for (auto& kv : other.factors) {
                if (kv.second.power >= 0 || !kv.second.base->dependsOn(C)) continue;
                double lowest = 0, here = 0;
                for (const Term& o : T) { auto it = o.factors.find(kv.first); if (it != o.factors.end()) lowest = std::min(lowest, it->second.power); }
                auto it = t.factors.find(kv.first);
                if (it != t.factors.end()) here = it->second.power;
                if (std::fabs(here - lowest) < 1e-12) top.factors.erase(kv.first);
                else top.factors[kv.first] = Factor{kv.second.base, here - lowest};
            }
        out = add(out, Simplifier::fromTerm(top));
    }
    return Simplifier::simplify(out);
}

void FamilyAnalyzer::deriveSymbolically(const Equation& eq) {
    const std::string& c = paramName;
    const std::string d = "d" + yn + "/d" + xn;                    // dy/dx or dr/dθ
    const std::string dTex = polar ? "\\frac{dr}{d\\theta}" : "\\frac{dy}{dx}";
    const std::string dFlip = "d" + xn + "/d" + yn;
    Fx = Differentiator::partial(F, X);
    Fy = Differentiator::partial(F, Y);
    Fc = Differentiator::partial(F, C);
    if (isZero(Fc))
        throw InputError("The parameter '" + c + "' cancels out of the equation, so all curves are the same. "
                         "A family needs a parameter that really changes the curve.");
    if (isZero(Fx) && isZero(Fy))
        throw InputError("After simplifying, the equation does not depend on " + std::string(polar ? "r or t." : "x or y."));
    horizontalFamily = isZero(Fx);
    verticalFamily = isZero(Fy);

    // ---- Step 1: the family ----
    if (isExplicit_)
        steps.push_back({"Family of curves (parameter " + c + ")", yn + " = " + Simplifier::simplify(explicitRhs_)->str(),
                         yn + " = " + Simplifier::simplify(explicitRhs_)->tex()});
    else
        steps.push_back({"Family of curves (parameter " + c + ")",
                         Simplifier::simplify(eq.lhs)->str() + " = " + Simplifier::simplify(eq.rhs)->str(),
                         Simplifier::simplify(eq.lhs)->tex() + " = " + Simplifier::simplify(eq.rhs)->tex()});

    // ---- Step 2: differentiate with respect to x (or θ) ----
    const std::string title = "Differentiate with respect to " + xn;
    if (isExplicit_) {
        slopeWithC = Differentiator::partial(explicitRhs_, X);
        steps.push_back({title, d + " = " + slopeWithC->str(), dTex + " = " + slopeWithC->tex()});
    } else if (verticalFamily) {
        steps.push_back({title,
                         "∂F/∂" + yn + " = 0, so every curve is a " + (polar ? "ray θ = constant (dθ/dr = 0)." : "vertical line x = constant (dx/dy = 0)."),
                         polar ? "\\frac{\\partial F}{\\partial r} = 0 \\quad \\Rightarrow \\quad \\theta = \\text{constant}"
                               : "\\frac{\\partial F}{\\partial y} = 0 \\quad \\Rightarrow \\quad x = \\text{constant}"});
    } else {
        slopeWithC = Simplifier::simplify(neg(div(Fx, Fy)));
        steps.push_back({title + " (implicit differentiation)",
                         wrap(Fx) + " + " + wrap(Fy) + "·" + d + " = 0   ⇒   " + d + " = " + slopeWithC->str(),
                         wrapTex(Fx) + " + " + wrapTex(Fy) + " \\, " + dTex + " = 0" + kSo + dTex + " = " + slopeWithC->tex()});
    }

    // ---- Step 3: eliminate the parameter ----
    Ptr G = F, Gc = Fc;
    if (Gc->dependsOn(C)) {   // y = x/(1 + cx) is linear in c after multiplying by 1 + cx
        G = withoutDenominators(F);
        cleared_ = G;
        Gc = Differentiator::partial(G, C);
    }
    linearInC = !Gc->dependsOn(C) && !isZero(Gc);
    if (linearInC) {
        // F = A(x,y) + c·B(x,y) with B = ∂F/∂c, so c = -A/B
        Ptr A = Simplifier::simplify(G->substitute(C, num(0)));
        cExpr = Simplifier::simplify(neg(div(A, Gc)));
        if (verticalFamily) {
            steps.push_back({"Eliminate " + c, c + " = " + cExpr->str() + "   (no slope needed: the curves are " + (polar ? "rays)" : "vertical lines)"),
                             c + " = " + cExpr->tex()});
        } else {
            slope = Simplifier::simplify(slopeWithC->substitute(C, cExpr));
            steps.push_back({"Eliminate " + c + " → differential equation of the family",
                             "From the family: " + c + " = " + cExpr->str() + "   ⇒   " + d + " = " + slope->str(),
                             c + " = " + cExpr->tex() + kSo + dTex + " = " + slope->tex()});
        }
    } else {
        std::string s = slopeWithC ? slopeWithC->str() : "(vertical)";
        steps.push_back({"Eliminate " + c,
                         c + " appears non-linearly, so it cannot be isolated by simple algebra. The program finds " + c +
                             " numerically at every point from F(" + (polar ? "θ, r, " : "x, y, ") + c + ") = 0 (Newton's method) and uses " + d + " = " + s + "."});
    }
    buildTrajectoryEquation();
}

// ---- Step 4: the equation of the trajectories ----
void FamilyAnalyzer::buildTrajectoryEquation() {
    const std::string& c = paramName;
    const std::string d = "d" + yn + "/d" + xn, dFlip = "d" + xn + "/d" + yn;
    const std::string dTex = polar ? "\\frac{dr}{d\\theta}" : "\\frac{dy}{dx}", flipTex = polar ? "\\frac{d\\theta}{dr}" : "\\frac{dx}{dy}";
    trajVertical = horizontalFamily && rightAngle();
    trajHorizontal = verticalFamily && rightAngle();
    if (rightAngle()) {
        const std::string title = polar ? "Orthogonal trajectories: replace dr/dθ by −r²/(dr/dθ)"
                                        : "Orthogonal trajectories: replace dy/dx by −1/(dy/dx)";
        const char* top = polar ? "r²" : "1";
        const char* topTex = polar ? "r^{2}" : "1";
        Ptr minusTop = polar ? neg(E::pow(var(Y, yn), num(2))) : num(-1);
        if (horizontalFamily) {
            steps.push_back({title, d + " = 0 for the family, and −" + top + "/0 is undefined: the trajectories are " +
                                        (polar ? "rays, " : "vertical, ") + dFlip + " = 0.",
                             dTex + " = 0 \\quad \\Rightarrow \\quad " + flipTex + " = 0"});
        } else if (verticalFamily) {
            ortho = num(0);
            steps.push_back({title, polar ? "The family is made of rays (dθ/dr = 0), so the trajectories are circles: dr/dθ = 0."
                                          : "The family is vertical (dx/dy = 0), so the trajectories are horizontal: dy/dx = 0.",
                             flipTex + " = 0 \\quad \\Rightarrow \\quad " + dTex + " = 0"});
        } else if (linearInC) {
            ortho = Simplifier::simplify(div(minusTop, slope));
            steps.push_back({title, d + " = −" + top + "/(" + slope->str() + ")   ⇒   " + d + " = " + ortho->str(),
                             dTex + " = -\\frac{" + topTex + "}{" + slope->tex() + "}" + kSo + dTex + " = " + ortho->tex()});
        } else {
            Ptr o = Simplifier::simplify(div(minusTop, slopeWithC));
            steps.push_back({title, d + " = −" + top + "/(" + slopeWithC->str() + ") = " + o->str() + "   (" + c + " from step 3)",
                             dTex + " = -\\frac{" + topTex + "}{" + slopeWithC->tex() + "} = " + o->tex() + " \\quad \\text{(" + c + " from step 3)}"});
        }
        return;
    }

    // Any other angle α, with T = tan α.
    //   Cartesian: the slope m turns into (m + T) / (1 - m T).
    //   Polar:     p = dr/dθ turns into r (p - r T) / (r + p T).
    const double t = tanDegrees(angle);
    const std::string deg = formatNumber(angle);
    Ptr T = num(t), r = var(Y, yn);
    const std::string title = "Trajectories at " + deg + "°, with T = tan " + deg + "° = " + formatNumber(t);
    const std::string rule = polar ? d + " → r(dr/dθ − rT)/(r + T·dr/dθ)" : d + " → (dy/dx + T)/(1 − T·dy/dx)";
    const std::string ruleTex = polar ? "\\frac{dr}{d\\theta} \\to \\frac{r\\left(\\frac{dr}{d\\theta} - rT\\right)}{r + T\\frac{dr}{d\\theta}}"
                                      : "\\frac{dy}{dx} \\to \\frac{\\frac{dy}{dx} + T}{1 - T\\frac{dy}{dx}}";
    auto turned = [&](const Ptr& m) {
        return Simplifier::simplify(polar ? div(mul(r, sub(m, mul(T, r))), add(r, mul(T, m))) : div(add(m, T), sub(num(1), mul(T, m))));
    };
    if (verticalFamily) ortho = Simplifier::simplify(polar ? div(r, T) : num(-1 / t));
    else if (linearInC) ortho = turned(slope);
    if (ortho) {
        steps.push_back({title, rule + "   ⇒   " + d + " = " + ortho->str(), ruleTex + kSo + dTex + " = " + ortho->tex()});
    } else {
        Ptr o = turned(slopeWithC);
        steps.push_back({title, rule + "   ⇒   " + d + " = " + o->str() + "   (" + c + " from step 3)",
                         ruleTex + kSo + dTex + " = " + o->tex() + " \\quad \\text{(" + c + " from step 3)}"});
    }
}

bool FamilyAnalyzer::solveC(double u, double v, double& c) const {
    Env env(u, v, c);
    if (linearInC) {
        c = cExpr->eval(env);
        return std::isfinite(c);
    }
    // Newton's method on g(c) = F(x, y, c):  c_new = c - g(c) / g'(c)
    for (int it = 0; it < 30; ++it) {
        env.v[C] = c;
        double g = F->eval(env), dg = Fc->eval(env);
        if (!std::isfinite(g) || !std::isfinite(dg) || std::fabs(dg) < 1e-14) return false;
        double step = g / dg;
        double limit = 1.0 + std::fabs(c);
        if (std::fabs(step) > limit) step = (step > 0 ? limit : -limit);  // damping
        c -= step;
        if (std::fabs(step) < 1e-12 * limit) return std::isfinite(c);
    }
    return false;
}

std::vector<double> FamilyAnalyzer::allC(double u, double v) const {
    std::vector<double> out;
    if (linearInC) {
        double c = 0;
        if (solveC(u, v, c)) out.push_back(c);
        return out;
    }
    auto keep = [&](double c) {
        for (double o : out)
            if (std::fabs(o - c) < 1e-6 * (1 + std::fabs(c))) return;
        out.push_back(c);
    };
    // sinh spacing: fine steps near 0, wide steps far away, up to about |c| = 200
    const int N = 400;
    const Ptr& f = cleared_ ? cleared_ : F;   // without poles in c, no root can hide beside one
    double prevC = 0, prevG = NAN;
    for (int i = 0; i <= N; ++i) {
        double c = std::sinh(6.0 * (2.0 * i / N - 1) + 0.0137);
        double g = f->eval(Env(u, v, c));
        if (std::isfinite(g) && std::isfinite(prevG) && (g > 0) != (prevG > 0)) {
            double lo = prevC, hi = c, gl = prevG;
            for (int k = 0; k < 80; ++k) {
                double mid = (lo + hi) / 2, gm = f->eval(Env(u, v, mid));
                if ((gm > 0) == (gl > 0)) { lo = mid; gl = gm; } else hi = mid;
            }
            double at = (lo + hi) / 2;
            if (std::fabs(f->eval(Env(u, v, at))) <= std::fabs(g) + std::fabs(prevG) && std::isfinite(F->eval(Env(u, v, at)))) keep(at);  // a pole is not a root
        }
        prevC = c; prevG = g;
    }
    return out;
}

bool FamilyAnalyzer::locate(double x, double y, Local& s) const { return solveC(x, y, s.c); }

std::vector<Local> FamilyAnalyzer::members(double x, double y) const {
    std::vector<Local> out;
    for (double c : allC(x, y)) out.push_back({c, NAN});
    return out;
}

bool FamilyAnalyzer::normal(double x, double y, const Local& s, double& gx, double& gy) const {
    Env env(x, y, s.c);
    gx = Fx->eval(env);
    gy = Fy->eval(env);
    return std::isfinite(gx) && std::isfinite(gy);
}

double FamilyAnalyzer::changeWithC(double x, double y, const Local& s) const { return Fc->eval(Env(x, y, s.c)); }

void FamilyAnalyzer::member(double c, const Box& area, std::vector<Polyline>& out) const {
    if (!isExplicit_) {
        contour([&](double x, double y) { return value(x, y, c); }, area, 180, c, out);
        return;
    }
    // y = f(x, c): walk along x; start a new piece where the curve leaves the
    // area, is undefined (e.g. ln of a negative number) or jumps (asymptote).
    const int N = 1000;
    Box ext = area.expanded(0.5);
    Polyline cur;
    cur.c = c;
    double prevY = NAN;
    auto finish = [&]() {
        if (cur.size() >= 2) out.push_back(cur);
        cur.pts.clear();
    };
    for (int i = 0; i <= N; ++i) {
        double x = area.xmin + area.width() * i / N;
        double y = explicitRhs_->eval(Env(x, 0, c));
        bool ok = std::isfinite(y) && y > ext.ymin && y < ext.ymax;
        if (ok && cur.size() > 0 && std::fabs(y - prevY) > area.height()) finish();  // jump
        if (ok) cur.add(x, y);
        else finish();
        prevY = y;
    }
    finish();
}

// ======================================================================
//  Polar families
// ======================================================================
namespace {
// r alone on the left (or no '=' at all) and no r on the right: the curve can be drawn directly.
bool polarExplicit(const Equation& eq) {
    if (!eq.hasEquals) return true;
    return eq.lhsText == "r" && !eq.rhs->dependsOn(Y);
}
}  // namespace

PolarFamily::PolarFamily(const Equation& eq, char param, double degrees, double tMin, double tMax)
    : FamilyAnalyzer(eq, polarExplicit(eq), param, degrees, true), t0_(tMin), t1_(tMax) {
    int tested = 0;
    for (int k = 1; k <= 40; ++k) {
        double t = halton(k, 2) * 2 * kPi, r = 0.2 + 3 * halton(k, 3), c = 0.3 + 2 * halton(k, 5);
        double a = F->eval(Env(t, r, c)), b = F->eval(Env(t + 2 * kPi, r, c));
        if (!std::isfinite(a) || !std::isfinite(b)) continue;
        ++tested;
        if (std::fabs(a - b) > 1e-7 * (1 + std::fabs(a))) { periodic_ = false; break; }
    }
    if (!tested) periodic_ = false;
}

bool PolarFamily::polarOf(double x, double y, double t, double& theta, double& r) const {
    r = std::hypot(x, y);
    if (r < 1e-9) return false;
    double at = std::atan2(y, x);
    if (std::isnan(t)) {
        theta = at + 2 * kPi * std::ceil((t0_ - at) / (2 * kPi) - 1e-12);
    } else {
        double half = std::round((t - at) / kPi);
        theta = at + half * kPi;
        if (std::fmod(half, 2) != 0) r = -r;
    }
    return periodic_ || (theta >= t0_ - 1e-9 && theta <= t1_ + 1e-9);
}

bool PolarFamily::locate(double x, double y, Local& s) const {
    double theta, r;
    if (!polarOf(x, y, s.t, theta, r) || !solveC(theta, r, s.c)) return false;
    s.t = theta;
    return true;
}

std::vector<Local> PolarFamily::members(double x, double y) const {
    std::vector<Local> out;
    double theta, r;
    if (!polarOf(x, y, NAN, theta, r)) return out;
    for (; theta <= std::max(t1_, t0_ + 2 * kPi) + 1e-9 && out.size() < 12; theta += 2 * kPi) {
        for (double c : allC(theta, r)) out.push_back({c, theta});
        if (periodic_) break;  // another turn gives the same members again
    }
    return out;
}

bool PolarFamily::normal(double x, double y, const Local& s, double& gx, double& gy) const {
    double t, r;
    if (!polarOf(x, y, s.t, t, r)) return false;
    Env env(t, r, s.c);
    double along = Fy->eval(env), across = Fx->eval(env) / r;  // parts along the radius and across it
    gx = along * std::cos(t) - across * std::sin(t);
    gy = along * std::sin(t) + across * std::cos(t);
    return std::isfinite(gx) && std::isfinite(gy);
}

double PolarFamily::changeWithC(double x, double y, const Local& s) const {
    double t, r;
    return polarOf(x, y, s.t, t, r) ? Fc->eval(Env(t, r, s.c)) : NAN;
}

double PolarFamily::value(double x, double y, double c) const {
    double t, r;
    return polarOf(x, y, NAN, t, r) ? F->eval(Env(t, r, c)) : NAN;
}
double PolarFamily::valueC(double x, double y, double c) const {
    double t, r;
    return polarOf(x, y, NAN, t, r) ? Fc->eval(Env(t, r, c)) : NAN;
}

Box PolarFamily::sampleBox(const Box& view) const {
    double far = std::hypot(std::max(std::fabs(view.xmin), std::fabs(view.xmax)), std::max(std::fabs(view.ymin), std::fabs(view.ymax)));
    return Box{t0_ + 0.01, t0_ + std::min(t1_ - t0_, 2 * kPi) - 0.01, 0.02 * far, far};
}

void PolarFamily::member(double c, const Box& area, std::vector<Polyline>& out) const {
    size_t first = out.size();
    if (!isExplicit_) {
        contour([&](double x, double y) { return value(x, y, c); }, area, 180, c, out);
        for (size_t k = first; k < out.size(); ++k)
            for (size_t i = 0; i < out[k].size(); ++i) {
                double t = NAN, r;
                polarOf(out[k].x(i), out[k].y(i), NAN, t, r);
                out[k].at.push_back({c, t});
            }
        return;
    }
    const int N = 1600;
    Box ext = area.expanded(0.5);
    Polyline cur;
    cur.c = c;
    auto finish = [&]() {
        if (cur.size() >= 2) out.push_back(cur);
        cur.pts.clear();
        cur.at.clear();
    };
    double prevR = NAN;
    for (int i = 0; i <= N; ++i) {
        double t = t0_ + (t1_ - t0_) * i / N, r = explicitRhs_->eval(Env(t, 0, c));
        double x = r * std::cos(t), y = r * std::sin(t);
        bool ok = std::isfinite(r) && ext.contains(x, y);
        if (ok && cur.size() > 0 && std::fabs(r - prevR) > area.height() / 2) finish();  // jump
        if (ok) { cur.add(x, y); cur.at.push_back({c, t}); }
        else finish();
        prevR = r;
    }
    finish();
}

}  // namespace ot
