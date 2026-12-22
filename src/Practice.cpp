// Practice.cpp - checks what a student typed, and writes derivations with one wrong line.
//
// An answer is judged by its directions, not by its spelling: "x^2 + 2y^2 = k" and "y^2 = k - x^2/2" are the same
// curves, so at every point they have the same tangent as the true trajectory.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>

#include "FamilyAnalyzer.h"
#include "Json.h"
#include "Request.h"
#include "Solver.h"
#include "Tokenizer.h"

namespace ot {

using namespace E;

namespace {

constexpr int kPoints = 90;          // points tried; the ones where something is undefined are left out
constexpr double kSame = 1e-6;       // two directions agree when |sin| of the angle between them is below this

Box viewOf(const Problem& p) { return p.settings.view; }

void pointIn(const Box& v, int i, double& x, double& y) {
    x = v.xmin + halton(i, 2) * v.width();
    y = v.ymin + halton(i, 3) * v.height();
}

bool anyMember(const Family& fa, double x, double y, Local& s) {
    if (fa.anywhere() && !fa.polar) { s = Local{}; return fa.locate(x, y, s); }
    std::vector<Local> all = fa.members(x, y);
    if (all.empty()) return false;
    s = all[0];
    return true;
}

std::string pointText(double x, double y) {
    char buf[80];
    std::snprintf(buf, sizeof buf, "(%.3g, %.3g)", x, y);
    return buf;
}

std::string slopeText(double dx, double dy) {
    if (std::fabs(dx) < 1e-9 * std::fabs(dy)) return "vertical";
    if (std::fabs(dy) < 1e-9 * std::fabs(dx)) return "0";
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.4g", dy / dx);
    return buf;
}

std::string verdict(bool right, const std::string& code, const std::string& text, int points) {
    return J().yes("ok", true).yes("right", right).str("code", code).str("text", text).num("points", points).done();
}

// The equation of an answer. The student may call the constant what he likes: the letter is looked for.
// Returns false when the equation has no constant in it.
bool parseAnswer(const std::string& text, bool polar, Equation& eq, char& letter) {
    std::string tried;
    std::string firstProblem;
    for (char ch : text) {
        if (!std::isalpha(static_cast<unsigned char>(ch)) || tried.find(ch) != std::string::npos) continue;
        tried += ch;
        if (ch == 'x' || ch == 'y' || ch == 'e' || (polar && (ch == 't' || ch == 'r'))) continue;
        try {
            Equation got = Parser(ch, polar ? Vars::Polar : Vars::XY).parseEquation(text);
            if (!got.hasEquals) throw InputError("Write an equation with an = sign, for example x^2 + y^2 = k.");
            if (got.lhs->dependsOn(C) || got.rhs->dependsOn(C)) { eq = got; letter = ch; return true; }
        } catch (const InputError& e) {
            if (firstProblem.empty() && std::string(e.what()).find("Unknown symbol") != 0) firstProblem = e.what();
        }
    }
    if (!firstProblem.empty()) throw InputError(firstProblem);
    // No letter works: the equation has no constant, or it cannot be read. This call throws the message in the second case.
    eq = Parser('\0', polar ? Vars::Polar : Vars::XY).parseEquation(text);
    if (!eq.hasEquals) throw InputError("Write an equation with an = sign, for example x^2 + y^2 = k.");
    return false;
}

}  // namespace

std::string checkAnswer(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    const std::string text = q.get("answer");
    if (text.find_first_not_of(" \t") == std::string::npos) throw InputError("Type your answer first.");
    // a polar family may be answered in r and θ; if the text has an r it is read that way
    const bool polar = fa.polar && text.find('r') != std::string::npos;
    Equation eq;
    char letter = 'k';
    if (!parseAnswer(text, polar, eq, letter))
        return verdict(false, "no-constant", "There is no constant in your answer. One equation without a constant is a single curve; the answer is a whole family, so it needs a constant such as k.", 0);
    const bool isExplicit = eq.lhsText == (polar ? "r" : "y") && !eq.rhs->dependsOn(Y);
    std::unique_ptr<FamilyAnalyzer> mine;
    if (polar) mine = std::make_unique<PolarFamily>(eq, letter, 90, p.settings.tMin, p.settings.tMax);
    else mine = std::make_unique<FamilyAnalyzer>(eq, isExplicit, letter, 90);

    int points = 0, same = 0, asFamily = 0, noMinus = 0, noFlip = 0, otherWay = 0;
    std::string example, strayExample;
    int stray = 0;   // points where one of the student's curves is not a trajectory, although another one is
    for (int i = 1; i <= kPoints; ++i) {
        double x, y, fx, fy, tx, ty;
        pointIn(viewOf(p), i, x, y);
        Local s;
        if (!anyMember(fa, x, y, s) || !fa.familyDirection(x, y, s, fx, fy)) continue;
        fa.turn(fx, fy, tx, ty);
        std::vector<Local> all;
        Local m;
        if (mine->anywhere() && !polar) { if (mine->locate(x, y, m)) all.push_back(m); }
        else all = mine->members(x, y);
        // The closest curve through the point decides what kind of answer it is; for "Correct" every other one must be a
        // trajectory as well (a family with several members through a point has several trajectories there).
        std::vector<std::pair<double, double>> trajectories{{tx, ty}};
        if (!fa.anywhere() || fa.polar)
            for (const Local& o : fa.members(x, y)) {
                double ux, uy, wx, wy;
                if (fa.familyDirection(x, y, o, ux, uy)) { fa.turn(ux, uy, wx, wy); trajectories.push_back({wx, wy}); }
            }
        bool strays = false;
        double best = 2, ax = 0, ay = 0;
        for (const Local& o : all) {
            double dx, dy;
            if (!mine->familyDirection(x, y, o, dx, dy)) continue;
            double off = std::fabs(dx * ty - dy * tx);
            if (off < best) { best = off; ax = dx; ay = dy; }
            bool known = false;
            for (const auto& [wx, wy] : trajectories) known = known || std::fabs(dx * wy - dy * wx) < kSame;
            if (!known && !strays) {
                strays = true;
                if (strayExample.empty()) strayExample = " At " + pointText(x, y) + " one of them has slope " + slopeText(dx, dy) + ", and the trajectory has slope " + slopeText(tx, ty) + ".";
            }
        }
        if (best > 1) continue;
        ++points;
        auto near = [&](double ux, double uy) { return std::fabs(ax * uy - ay * ux) < kSame * std::hypot(ux, uy); };
        same += best < kSame;
        stray += best < kSame && strays;
        asFamily += near(fx, fy);
        noMinus += near(fy, fx);     // dy/dx = 1/m instead of -1/m
        noFlip += near(fx, -fy);     // dy/dx = -m
        double c = fx * tx + fy * ty, sn = fx * ty - fy * tx;   // turned by the angle the other way round
        otherWay += !fa.rightAngle() && near(c * fx + sn * fy, c * fy - sn * fx);
        if (best >= kSame && example.empty())
            example = " At " + pointText(x, y) + " the trajectory has slope " + slopeText(tx, ty) + ", and your curve has slope " + slopeText(ax, ay) + ".";
    }
    if (points < 8)
        return verdict(false, "too-few", "Your equation could be compared with the family at only " + std::to_string(points) + " points of this view, which is too few to decide.", points);
    const std::string at = std::to_string(points) + " test points";
    if (same == points && stray > 0)
        return verdict(false, "extra", "Your equation contains the trajectories, but also curves that are not trajectories." + strayExample, points);
    if (same == points) return verdict(true, "right", "Correct. At " + at + " your curves have the same direction as the trajectories.", points);
    auto most = [&](int n) { return n >= points - points / 20; };
    if (most(same)) return verdict(false, "almost", "Your answer agrees at " + std::to_string(same) + " of " + at + ", but not at all of them." + example, points);
    if (most(asFamily)) return verdict(false, "family", "These are the curves of the family itself. Replace dy/dx by −1/(dy/dx) before you integrate." + example, points);
    if (most(noMinus)) return verdict(false, "minus", "The minus sign was lost: your curves have slope 1/m, but the trajectories have slope −1/m." + example, points);
    if (most(noFlip)) return verdict(false, "reciprocal", "The slope was not turned upside down: your curves have slope −m, but the trajectories have slope −1/m." + example, points);
    if (most(otherWay)) return verdict(false, "other-way", "Your curves cross at the right angle but on the other side: the angle is measured counterclockwise from the family." + example, points);
    return verdict(false, "wrong", "Not yet." + example, points);
}

std::string checkSlope(const Request& q) {
    Problem p(q.inputs());
    const Family& fa = *p.family;
    if (fa.parametric) throw InputError("Slopes can be checked for equations in x and y, and for polar equations.");
    const std::string text = q.get("slope");
    if (text.find_first_not_of(" \t") == std::string::npos) throw InputError("Type the slope first.");
    const bool ofTrajectory = q.get("of") == "trajectory";
    if (text.find('=') != std::string::npos) throw InputError("Type only the right side: the expression that " + std::string(fa.polar ? "dr/dθ" : "dy/dx") + " equals.");
    Ptr mine = Parser(p.settings.param, fa.polar ? Vars::Polar : Vars::XY).parseExpression(text);
    const FamilyAnalyzer& eq = dynamic_cast<const FamilyAnalyzer&>(fa);
    const std::string slope = fa.polar ? "dr/dθ" : "dy/dx";
    int points = 0, same = 0, asOther = 0, minus = 0, flip = 0, negated = 0;
    std::string example;
    const Box box = fa.sampleBox(viewOf(p));
    for (int i = 1; i <= kPoints; ++i) {
        double u, v;
        pointIn(box, i, u, v);
        double x = u, y = v;
        if (fa.polar) { if (std::fabs(v) < 1e-3) continue; x = v * std::cos(u); y = v * std::sin(u); }
        Local s;
        s.t = fa.polar ? u : NAN;
        if (fa.anywhere()) { if (!fa.locate(x, y, s)) continue; }
        else if (!anyMember(fa, x, y, s)) continue;
        Env at(u, v, s.c);
        double m = -eq.Fx->eval(at) / eq.Fy->eval(at);            // slope of the family
        double T = fa.rightAngle() ? NAN : tanDegrees(fa.angle);
        double k = fa.polar ? v * v : 1;                          // polar: the perpendicular slope is -r²/m
        double t = fa.rightAngle() ? -k / m : fa.polar ? v * (m + v * T) / (v - m * T) : (m + T) / (1 - m * T);
        double want = ofTrajectory ? t : m, other = ofTrajectory ? m : t, got = mine->eval(at);
        if (!std::isfinite(want) || !std::isfinite(got) || std::fabs(want) > 1e8) continue;
        ++points;
        auto near = [&](double a) { return std::fabs(got - a) <= kSame * (1 + std::fabs(a)); };
        same += near(want); asOther += near(other); minus += near(k / m); flip += near(-m); negated += near(-want);
        if (!near(want) && example.empty()) {
            char buf[160];
            std::snprintf(buf, sizeof buf, " At %s = %.3g, %s = %.3g the slope is %.4g, and yours gives %.4g.", fa.polar ? "θ" : "x", u, fa.polar ? "r" : "y", v, want, got);
            example = buf;
        }
    }
    if (points < 8) return verdict(false, "too-few", "Your expression has a value at only " + std::to_string(points) + " test points, which is too few to decide.", points);
    const std::string c(1, p.settings.param);
    if (same == points) {
        if (mine->dependsOn(C)) return verdict(false, "has-c", "The value is right, but " + c + " is still in it. Solve the equation of the family for " + c + " and put that in, so that " + slope + " depends only on the point.", points);
        return verdict(true, "right", "Correct at " + std::to_string(points) + " test points.", points);
    }
    if (asOther == points)
        return ofTrajectory ? verdict(false, "family", "This is the slope of the family itself. The trajectories need −1/(slope)." + example, points)
                            : verdict(false, "trajectory", "This is already the slope of the trajectories. Here the slope of the family is asked." + example, points);
    if (ofTrajectory && minus == points) return verdict(false, "minus", "The reciprocal is there, but the minus sign is missing." + example, points);
    if (ofTrajectory && flip == points) return verdict(false, "reciprocal", "The minus sign is there, but the slope was not turned upside down." + example, points);
    if (negated == points) return verdict(false, "sign", "Only the sign is wrong." + example, points);
    return verdict(false, "wrong", "Not yet." + example, points);
}

// ---------- find the mistake ----------
namespace {

struct Line { std::string title, text, tex; };

const char* const kMistakes[] = {"minus", "reciprocal", "power", "eliminate", "integral"};

// x^2 + 2y^2  ->  x^2 - 2y^2   and   y/x  ->  xy : the constant of the answer after one slip in the integration
Ptr slipInResult(const Ptr& k) {
    TermList t = Simplifier::toTerms(k);
    if (t.size() >= 2) { t.back().coef = -t.back().coef; return Simplifier::fromTerms(t); }
    if (t.size() == 1)
        for (auto& f : t[0].factors)
            if (f.second.base->dependsOn(X)) { f.second.power = -f.second.power; return Simplifier::fromTerms(t); }
    return nullptr;
}

// Do two expressions differ at most points of the view?
bool differ(const Ptr& a, const Ptr& b, const Box& v) {
    int n = 0, d = 0;
    for (int i = 1; i <= 40; ++i) {
        double x, y;
        pointIn(v, i, x, y);
        double p = a->eval(Env(x, y, 1)), q = b->eval(Env(x, y, 1));
        if (!std::isfinite(p) || !std::isfinite(q)) continue;
        ++n;
        d += std::fabs(p - q) > 1e-6 * (1 + std::fabs(p) + std::fabs(q));
    }
    return n >= 8 && d > n / 2;
}

}  // namespace

std::string mistake(const Request& q) {
    Problem p(q.inputs());
    const FamilyAnalyzer* fa = dynamic_cast<const FamilyAnalyzer*>(p.family.get());
    if (!fa || fa->polar || !fa->rightAngle() || !fa->linearInC || !fa->slope || !fa->ortho || !fa->slopeWithC || fa->trajVertical || fa->trajHorizontal)
        throw InputError("This family cannot be used for 'find the mistake'. Choose one whose parameter can be eliminated.");
    const std::string c(1, p.settings.param);
    const Box& view = p.settings.view;
    auto lines = [&](const Ptr& withC, const Ptr& cIs, const Ptr& slope, const Ptr& ortho) {
        std::vector<Line> l;
        l.push_back({"Differentiate", "dy/dx = " + withC->str(), "\\frac{dy}{dx} = " + withC->tex()});
        if (withC->dependsOn(C)) {
            l.push_back({"Solve the family for " + c, c + " = " + cIs->str(), c + " = " + cIs->tex()});
            l.push_back({"Eliminate " + c, "dy/dx = " + slope->str(), "\\frac{dy}{dx} = " + slope->tex()});
        }
        l.push_back({"Slope of the trajectories", "dy/dx = " + ortho->str(), "\\frac{dy}{dx} = " + ortho->tex()});
        ClosedForm cf = ClosedFormSolver().solve(Ode{ortho, "x", "y", view});
        if (cf.found) l.push_back({"Solve", cf.result, cf.resultTex});
        return l;
    };
    const Ptr w = fa->slopeWithC, m = fa->slope, o = fa->ortho, ce = fa->cExpr;
    const std::vector<Line> right = lines(w, ce, m, o);
    const bool usesC = w->dependsOn(C);
    const size_t orthoLine = usesC ? 3 : 1;
    const int first = q.whole("kind", "kind", 0, 4, 0);
    for (int turn = 0; turn < 5; ++turn) {
        const std::string kind = kMistakes[(first + turn) % 5];
        std::vector<Line> wrong;
        size_t at = 0;
        std::string why;
        try {
            if (kind == "minus" || kind == "reciprocal") {
                Ptr bad = Simplifier::simplify(kind == "minus" ? E::div(num(1), m) : E::neg(m));
                if (!differ(bad, o, view)) continue;
                wrong = lines(w, ce, m, bad);
                at = orthoLine;
                why = kind == "minus" ? "The slopes of perpendicular curves multiply to −1. This line has 1/m where it needs −1/m: the minus sign was lost."
                                      : "Perpendicular slopes are −1/m. This line only changed the sign and did not turn the slope upside down.";
            } else if (kind == "power") {      // the exponent did not come down in front
                TermList t = Simplifier::toTerms(w);
                if (t.size() != 1 || std::fabs(std::fabs(t[0].coef) - 1) < 1e-9) continue;
                t[0].coef = t[0].coef < 0 ? -1 : 1;
                Ptr bad = Simplifier::fromTerms(t), slope = Simplifier::simplify(bad->substitute(C, ce));
                if (!differ(slope, m, view)) continue;
                wrong = lines(bad, ce, slope, Simplifier::simplify(E::div(num(-1), slope)));
                at = 0;
                why = "A factor was lost in the derivative: the right line is dy/dx = " + w->str() + ".";
            } else if (kind == "eliminate") {  // c put in upside down
                if (!usesC) continue;
                Ptr bad = Simplifier::simplify(w->substitute(C, E::div(num(1), ce)));
                if (bad->dependsOn(C) || !differ(bad, m, view)) continue;
                wrong = lines(w, ce, bad, Simplifier::simplify(E::div(num(-1), bad)));
                at = 2;
                why = "The line above says " + c + " = " + ce->str() + ", but here its reciprocal was put in. The right line is dy/dx = " + m->str() + ".";
            } else {                           // the last integration went wrong
                ClosedForm cf = ClosedFormSolver().solve(Ode{o, "x", "y", view});
                if (!cf.found || !cf.k) continue;
                Ptr bad = slipInResult(cf.k);
                if (!bad || !bad->dependsOn(X) || !bad->dependsOn(Y)) continue;
                Ptr slope = Simplifier::simplify(E::neg(E::div(bad->derive(X), bad->derive(Y))));
                if (!differ(slope, o, view)) continue;
                wrong = right;
                wrong.back() = {"Solve", bad->str() + " = k", bad->tex() + " = k"};
                at = wrong.size() - 1;
                why = "Differentiating this answer gives dy/dx = " + slope->str() + ", which is not the line above. The right answer is " + cf.result + ".";
            }
        } catch (const InputError&) {
            continue;   // the wrong expression became too large to print
        }
        if (at >= wrong.size() || at >= right.size() || wrong[at].text == right[at].text) continue;
        return J().yes("ok", true).str("kind", kind).num("wrong", static_cast<double>(at)).str("why", why)
            .str("right", right[at].text).str("rightTex", right[at].tex)
            .raw("lines", jsonList(wrong, [](const Line& l) { return J().str("title", l.title).str("math", l.text).str("tex", l.tex).done(); })).done();
    }
    throw InputError("No believable mistake could be made for this family. Choose another one.");
}

}  // namespace ot
