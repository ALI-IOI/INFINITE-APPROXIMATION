// Solver.cpp
#include "Solver.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "Differentiator.h"
#include "Integrator.h"
#include "Tokenizer.h"  // InputError

namespace ot {

using namespace E;

namespace {

const std::string kSo = " \\;\\Rightarrow\\; ";
const std::string kRk4 = "Solved numerically with the 4th-order Runge–Kutta method (RK4).";

// An answer the way a textbook would write it, and its constant k as a function of the point.
struct Nice { std::string text, tex; Ptr k; };

std::string texName(const std::string& n) { return n == "\xCE\xB8" ? "\\theta" : n; }
std::string br(const Ptr& p) { return p->prec() <= P_ADD ? "(" + p->str() + ")" : p->str(); }
std::string brTex(const Ptr& p) { return p->prec() <= P_ADD ? "\\left(" + p->tex() + "\\right)" : p->tex(); }
// "2y dy", "-dx", "(x + 1) dx"
std::string withD(const Ptr& p, const std::string& v) {
    return isNum(p, 1) ? "d" + v : isNum(p, -1) ? "-d" + v : br(p) + " d" + v;
}
std::string withDTex(const Ptr& p, const std::string& v) {
    const std::string d = "d" + texName(v);
    return isNum(p, 1) ? d : isNum(p, -1) ? "-" + d : brTex(p) + " \\, " + d;
}

// Everything one method needs, and what it leaves behind.
class Work {
public:
    explicit Work(const Ode& o) : f(o.f), xn(o.xn), yn(o.yn), kn(o.yn == "k" ? "C" : "k"), box(o.box), x(var(X, xn)), y(var(Y, yn)) {}

    Ptr f;
    std::string xn, yn, kn;  // kn: the constant of the answer
    Box box;
    Ptr x, y;

    std::vector<Step> steps;
    std::string why;     // the reason the method stopped
    Ptr G;               // the answer G = K
    Nice nice;           // set when the method has its own best way to write the answer

    bool separable();
    bool linear(int dep);
    bool bernoulli(int dep);
    bool homogeneous();
    bool exact(bool factor);
    int verify(const Ptr& g) const;
    Nice niceForm(const Ptr& g) const;

private:
    const std::string& name(int v) const { return v == X ? xn : yn; }
    Ptr variable(int v) const { return v == X ? x : y; }
    std::string ratio(int dep) const { return "d" + name(dep) + "/d" + name(1 - dep); }
    std::string ratioTex(int dep) const { return "\\frac{d" + texName(name(dep)) + "}{d" + texName(name(1 - dep)) + "}"; }
    bool fail(const std::string& reason) { why = reason; return false; }
    std::string noIntegral(const Ptr& e, int v) const { return "it needs ∫ " + withD(e, name(v)) + ", which is outside the program's integration rules."; }
    template <class Test> int samples(Test test) const;   // how many sample points pass; 0 as soon as one fails
    Ptr rightSide(int dep) const { return dep == Y ? f : Simplifier::simplify(div(num(1), f)); }
    bool exactSolve(const Ptr& M, const Ptr& N);
};

template <class Test>
int Work::samples(Test test) const {
    int good = 0;
    for (int i = 1; i <= 80; ++i) {
        double u = box.xmin + halton(i, 2) * box.width(), v = box.ymin + halton(i, 3) * box.height();
        int r = test(u, v);
        if (r < 0) return 0;
        good += r;
    }
    return good;
}

// Is -Gx/Gy equal to f at the sample points?
int Work::verify(const Ptr& g) const {
    Ptr gx = Differentiator::partial(g, X), gy = Differentiator::partial(g, Y);
    int good = samples([&](double u, double v) {
        Env env(u, v, 0);
        double o = f->eval(env), s = -gx->eval(env) / gy->eval(env);
        if (!std::isfinite(o) || !std::isfinite(s) || std::fabs(o) > 1e6) return 0;
        return std::fabs(o - s) > 1e-6 * (1 + std::fabs(o)) ? -1 : 1;
    });
    return good >= 5 ? good : 0;
}

// e^I with the logarithms taken out: I = 2 ln|x| + 3x gives x² e^(3x)
Ptr expOf(const Ptr& I) {
    Ptr out = num(1), left = num(0);
    for (const Term& t : Simplifier::toTerms(I)) {
        if (t.factors.size() == 1) {
            const Factor& q = t.factors.begin()->second;
            if (q.power == 1 && q.base->kind() == Kind::Func && static_cast<const Func&>(*q.base).name == "ln") {
                Ptr in = static_cast<const Func&>(*q.base).a;
                if (in->kind() == Kind::Func && static_cast<const Func&>(*in).name == "abs") in = static_cast<const Func&>(*in).a;
                out = mul(out, pow(in, num(t.coef)));
                continue;
            }
        }
        left = add(left, Simplifier::fromTerm(t));
    }
    return Simplifier::simplify(mul(out, func("exp", left)));
}

// Works out every part that has no variable in it: cos(1) + 1 becomes 1.5403
Ptr numbersOnly(const Ptr& e) {
    if (e->kind() == Kind::Num || e->kind() == Kind::Var) return e;
    if (!e->dependsOn(X) && !e->dependsOn(Y) && !e->dependsOn(C)) return num(e->eval(Env()));
    if (e->kind() == Kind::Neg) return neg(numbersOnly(static_cast<const Neg&>(*e).a));
    if (e->kind() == Kind::Func) return func(static_cast<const Func&>(*e).name, numbersOnly(static_cast<const Func&>(*e).a));
    const Binary& b = static_cast<const Binary&>(*e);
    const Ptr l = numbersOnly(b.l), r = numbersOnly(b.r);
    switch (e->kind()) {
        case Kind::Add: return add(l, r);
        case Kind::Sub: return sub(l, r);
        case Kind::Mul: return mul(l, r);
        case Kind::Div: return div(l, r);
        default: return pow(l, r);
    }
}

// ----------------------------------------------------------------------
//  dy/dx = P(x) Q(y)
// ----------------------------------------------------------------------
bool Work::separable() {
    TermList T = Simplifier::toTerms(f);
    Ptr P, inv;   // inv = 1/Q
    if (T.size() == 1) {
        Term p, q;
        p.coef = T[0].coef;
        bool mixed = false;
        for (auto& kv : T[0].factors) {
            bool dx = kv.second.base->dependsOn(X), dy = kv.second.base->dependsOn(Y);
            mixed |= dx && dy;
            if (dy) q.factors[kv.first] = Factor{kv.second.base, -kv.second.power};
            else p.factors[kv.first] = kv.second;
        }
        if (!mixed) { P = Simplifier::fromTerm(p); inv = Simplifier::fromTerm(q); }
    }
    if (!P) {
        // every term may share its x-part or its y-part: r/sin θ + r cos θ/sin θ = r · (1/sin θ + cos θ/sin θ)
        for (int common : {Y, X}) {
            TermList rest;
            Term shared;
            std::string first;
            bool fits = !T.empty();
            for (const Term& t : T) {
                Term same, other;
                other.coef = t.coef;
                for (auto& kv : t.factors) {
                    fits = fits && !(kv.second.base->dependsOn(X) && kv.second.base->dependsOn(Y));
                    (kv.second.base->dependsOn(common) ? same : other).factors[kv.first] = kv.second;
                }
                std::string key;
                for (auto& kv : same.factors) key += kv.first + "^" + formatNumber(kv.second.power) + ";";
                if (rest.empty()) { first = key; shared = same; }
                fits = fits && key == first;
                rest.push_back(other);
            }
            if (!fits) continue;
            Ptr s = Simplifier::fromTerm(shared), r = Simplifier::fromTerms(rest);
            P = common == Y ? r : s;
            inv = Simplifier::simplify(div(num(1), common == Y ? s : r));
            break;
        }
    }
    if (!P) {
        // a sum can still be a product, such as (x² + 1)/(2xy): test f(x,y) f(a,b) = f(x,b) f(a,y)
        for (double a : {1.0, 2.0, 0.5, 3.0}) {
            for (double b : {1.0, 2.0, 0.5, 3.0}) {
                double base = f->eval(Env(a, b, 0));
                if (!std::isfinite(base) || std::fabs(base) < 1e-9) continue;
                int good = samples([&](double u, double v) {
                    double l = f->eval(Env(u, v, 0)) * base, r = f->eval(Env(u, b, 0)) * f->eval(Env(a, v, 0));
                    if (!std::isfinite(l) || !std::isfinite(r)) return 0;
                    return std::fabs(l - r) > 1e-8 * (1 + std::fabs(l)) ? -1 : 1;
                });
                if (good < 5) return fail("the right side is not a product of a function of " + xn + " and a function of " + yn + ".");
                P = numbersOnly(f->substitute(Y, num(b)));
                inv = numbersOnly(div(num(base), f->substitute(X, num(a))));
                const TermList lead = Simplifier::toTerms(P);
                if (!lead.empty()) {      // share the numbers so that the first one of P is 1
                    const Ptr s = num(1 / lead[0].coef);
                    P = Simplifier::simplify(mul(s, P));
                    inv = Simplifier::simplify(mul(s, inv));
                }
                break;
            }
            if (P) break;
        }
        if (!P) return fail("the right side is not a product of a function of " + xn + " and a function of " + yn + ".");
    }
    steps.push_back({"Separate the variables", withD(inv, yn) + " = " + withD(P, xn), withDTex(inv, yn) + " = " + withDTex(P, xn)});
    Ptr Iy = Integrator(Y, yn).integrate(inv);
    if (!Iy) return fail("the variables separate, but " + noIntegral(inv, Y));
    Ptr Ix = Integrator(X, xn).integrate(P);
    if (!Ix) return fail("the variables separate, but " + noIntegral(P, X));
    steps.push_back({"Integrate both sides", "∫ " + withD(inv, yn) + " = ∫ " + withD(P, xn) + "   ⇒   " + Iy->str() + " = " + Ix->str() + " + K",
                     "\\int " + withDTex(inv, yn) + " = \\int " + withDTex(P, xn) + kSo + Iy->tex() + " = " + Ix->tex() + " + K"});
    G = Simplifier::simplify(sub(Iy, Ix));
    return true;
}

// ----------------------------------------------------------------------
//  du/dw = A(w) u + B(w), where u is y (or x) and w the other variable
// ----------------------------------------------------------------------
bool Work::linear(int dep) {
    const int ind = 1 - dep;
    const std::string u = name(dep);
    Ptr g = rightSide(dep), A, B, v = variable(dep);
    if (!freeOf(Differentiator::partial(g, dep), dep, A) || !freeOf(Simplifier::simplify(sub(g, mul(A, v))), dep, B))
        return fail(ratio(dep) + " is not of the form A(" + name(ind) + ")·" + u + " + B(" + name(ind) + ").");
    if (isNum(A, 0) || isNum(B, 0)) return fail("it is already covered by separating the variables.");
    Ptr I = Integrator(ind, name(ind)).integrate(neg(A));
    if (!I) return fail("it is linear in " + u + ", but " + noIntegral(neg(A), ind));
    Ptr mu = expOf(I), right = Simplifier::simplify(mul(mu, B));
    Ptr J = Integrator(ind, name(ind)).integrate(right);
    if (!J) return fail("it is linear in " + u + ", but " + noIntegral(right, ind));
    Ptr minusA = Simplifier::simplify(neg(A));
    const std::string ut = texName(u);
    steps.push_back({"Linear equation in " + u, ratio(dep) + " + (" + minusA->str() + ")·" + u + " = " + B->str(),
                     ratioTex(dep) + " + \\left(" + minusA->tex() + "\\right) " + ut + " = " + B->tex()});
    steps.push_back({"Integrating factor", "μ = e^(∫ " + withD(minusA, name(ind)) + ") = " + mu->str(),
                     "\\mu = e^{\\int " + withDTex(minusA, name(ind)) + "} = " + mu->tex()});
    steps.push_back({"Multiply by μ: the left side is the derivative of μ" + u + ". Integrate",
                     br(mu) + "·" + u + " = ∫ " + withD(right, name(ind)) + "   ⇒   " + br(mu) + "·" + u + " = " + J->str() + " + K",
                     brTex(mu) + " \\, " + ut + " = \\int " + withDTex(right, name(ind)) + kSo + brTex(mu) + " \\, " + ut + " = " + J->tex() + " + K"});
    G = Simplifier::simplify(sub(mul(mu, v), J));
    Ptr k = Simplifier::simplify(div(var(C, kn), mu)), rest = Simplifier::simplify(div(J, mu));
    Ptr all = add(rest, k);
    nice = {u + " = " + all->str(), ut + " = " + all->tex(), G};
    return true;
}

// ----------------------------------------------------------------------
//  du/dw = A(w) u + B(w) u^n
// ----------------------------------------------------------------------
bool Work::bernoulli(int dep) {
    const int ind = 1 - dep;
    const std::string u = name(dep), w = name(ind), ut = texName(u);
    const std::string no = ratio(dep) + " is not of the form A(" + w + ")·" + u + " + B(" + w + ")·" + u + "^n.";
    Ptr g = rightSide(dep);
    std::vector<std::pair<double, Ptr>> groups;   // power of u, coefficient
    for (Term t : Simplifier::toTerms(g)) {
        double n = 0;
        for (auto it = t.factors.begin(); it != t.factors.end();) {
            if (it->second.base->kind() == Kind::Var && it->second.base->dependsOn(dep)) { n = it->second.power; it = t.factors.erase(it); }
            else if (it->second.base->dependsOn(dep)) return fail(no);
            else ++it;
        }
        Ptr c = Simplifier::fromTerm(t);
        auto at = std::find_if(groups.begin(), groups.end(), [&](auto& q) { return q.first == n; });
        if (at == groups.end()) groups.push_back({n, c});
        else at->second = add(at->second, c);
    }
    if (groups.size() != 2 || (groups[0].first != 1 && groups[1].first != 1)) return fail(no);
    if (groups[0].first != 1) std::swap(groups[0], groups[1]);
    double n = groups[1].first, m = 1 - n;
    if (n == 0) return fail("n would be 0, which is the linear case.");
    Ptr A = Simplifier::simplify(groups[0].second), B = Simplifier::simplify(groups[1].second);
    Ptr mA = Simplifier::simplify(mul(num(-m), A)), mB = Simplifier::simplify(mul(num(m), B));
    Ptr I = Integrator(ind, w).integrate(mA);
    if (!I) return fail("it is a Bernoulli equation in " + u + ", but " + noIntegral(mA, ind));
    Ptr mu = expOf(I), right = Simplifier::simplify(mul(mu, mB));
    Ptr J = Integrator(ind, w).integrate(right);
    if (!J) return fail("it is a Bernoulli equation in " + u + ", but " + noIntegral(right, ind));
    Ptr power = pow(variable(dep), num(m));
    const std::string nt = formatNumber(n), dw = "\\frac{dw}{d" + texName(w) + "}";
    steps.push_back({"Bernoulli equation in " + u + ", with n = " + nt,
                     ratio(dep) + " = (" + A->str() + ")·" + u + " + (" + B->str() + ")·" + u + "^(" + nt + ")",
                     ratioTex(dep) + " = \\left(" + A->tex() + "\\right) " + ut + " + \\left(" + B->tex() + "\\right) " + ut + "^{" + nt + "}"});
    steps.push_back({"Substitute w = " + u + "^(1 − n): the equation becomes linear", "w = " + power->str() + "   ⇒   dw/d" + w + " + (" + mA->str() + ")·w = " + mB->str(),
                     "w = " + power->tex() + kSo + dw + " + \\left(" + mA->tex() + "\\right) w = " + mB->tex()});
    steps.push_back({"Integrating factor", "μ = e^(∫ " + withD(mA, w) + ") = " + mu->str(), "\\mu = e^{\\int " + withDTex(mA, w) + "} = " + mu->tex()});
    steps.push_back({"Multiply by μ and integrate", br(mu) + "·w = ∫ " + withD(right, w) + "   ⇒   " + br(mu) + "·w = " + J->str() + " + K",
                     brTex(mu) + " \\, w = \\int " + withDTex(right, w) + kSo + brTex(mu) + " \\, w = " + J->tex() + " + K"});
    G = Simplifier::simplify(sub(mul(mu, power), J));
    Ptr all = add(Simplifier::simplify(div(J, mu)), Simplifier::simplify(div(var(C, kn), mu)));
    nice = {power->str() + " = " + all->str(), power->tex() + " = " + all->tex(), G};
    return true;
}

// ----------------------------------------------------------------------
//  f depends on y/x only: y = v x
// ----------------------------------------------------------------------
bool Work::homogeneous() {
    int good = samples([&](double u, double v) {
        double a = f->eval(Env(u, v, 0)), b = f->eval(Env(2 * u, 2 * v, 0)), c = f->eval(Env(0.7 * u, 0.7 * v, 0));
        if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) return 0;
        return std::fabs(a - b) > 1e-8 * (1 + std::fabs(a)) || std::fabs(a - c) > 1e-8 * (1 + std::fabs(a)) ? -1 : 1;
    });
    if (good < 5) return fail("the right side changes when " + xn + " and " + yn + " are scaled together, so it is not a function of " + yn + "/" + xn + ".");
    Ptr v = var(Y, "v");
    Ptr g = Simplifier::simplify(f->substitute(X, num(1))->substitute(Y, v));
    Ptr diff = Simplifier::simplify(sub(g, v));
    if (isNum(diff, 0)) return fail("v does not change along the solutions, so they are straight lines through the origin.");
    Ptr H = Simplifier::simplify(div(num(1), diff));
    Ptr I = Integrator(Y, "v").integrate(H);
    if (!I) return fail("y = vx separates it, but it needs ∫ " + withD(H, "v") + ", which is outside the program's integration rules.");
    const std::string xt = texName(xn), yt = texName(yn);
    steps.push_back({"Homogeneous equation: substitute " + yn + " = v" + xn,
                     "d" + yn + "/d" + xn + " = v + " + xn + "·dv/d" + xn + " = " + g->str() + "   ⇒   " + xn + "·dv/d" + xn + " = " + diff->str(),
                     "\\frac{d" + yt + "}{d" + xt + "} = v + " + xt + " \\frac{dv}{d" + xt + "} = " + g->tex() + kSo + xt + " \\frac{dv}{d" + xt + "} = " + diff->tex()});
    steps.push_back({"Separate and integrate", "∫ " + withD(H, "v") + " = ∫ d" + xn + "/" + xn + "   ⇒   " + I->str() + " = ln|" + xn + "| + K",
                     "\\int " + withDTex(H, "v") + " = \\int \\frac{d" + xt + "}{" + xt + "}" + kSo + I->tex() + " = \\ln\\left|" + xt + "\\right| + K"});
    steps.push_back({"Put v = " + yn + "/" + xn + " back", "v = " + yn + "/" + xn, "v = \\frac{" + yt + "}{" + xt + "}"});
    G = sub(I->substitute(Y, div(y, x)), lnAbs(x));
    return true;
}

// ----------------------------------------------------------------------
//  M dx + N dy = 0
// ----------------------------------------------------------------------
bool Work::exactSolve(const Ptr& M, const Ptr& N) {
    // G = ∫ M dx + h(y); differentiating in y and comparing with N gives h
    for (int first : {X, Y}) {
        const int second = 1 - first;
        const Ptr& a = first == X ? M : N;
        const Ptr& b = first == X ? N : M;
        Ptr H = Integrator(first, name(first)).integrate(a), rest;
        if (!H || !freeOf(Simplifier::simplify(sub(b, Differentiator::partial(H, second))), first, rest)) continue;
        Ptr h = isNum(rest, 0) ? num(0) : Integrator(second, name(second)).integrate(rest);
        if (!h) continue;
        const std::string s = name(second), st = texName(s);
        steps.push_back({"Integrate in " + name(first), "G = ∫ " + withD(a, name(first)) + " = " + H->str() + " + h(" + s + ")",
                         "G = \\int " + withDTex(a, name(first)) + " = " + H->tex() + " + h(" + st + ")"});
        steps.push_back({"Find h by differentiating in " + s, "h'(" + s + ") = " + rest->str() + "   ⇒   h(" + s + ") = " + h->str(),
                         "h'(" + st + ") = " + rest->tex() + kSo + "h(" + st + ") = " + h->tex()});
        G = Simplifier::simplify(add(H, h));
        return true;
    }
    return fail("the integrals of M and N are outside the program's integration rules.");
}

bool Work::exact(bool factor) {
    // f = top/bottom, so -top dx + bottom dy = 0
    Term down;
    for (const Term& t : Simplifier::toTerms(f))
        for (auto& kv : t.factors)
            if (kv.second.power < 0) {
                double& p = down.factors.emplace(kv.first, Factor{kv.second.base, 0}).first->second.power;
                p = std::max(p, -kv.second.power);
            }
    Ptr N = Simplifier::simplify(Simplifier::fromTerm(down));
    Ptr M = Simplifier::simplify(neg(mul(f, N)));
    if (M->kind() == Kind::Neg) { M = Simplifier::simplify(neg(M)); N = Simplifier::simplify(neg(N)); }
    Ptr My = Differentiator::partial(M, Y), Nx = Differentiator::partial(N, X);
    Ptr gap = Simplifier::simplify(sub(My, Nx));
    int good = samples([&](double u, double v) {
        double a = My->eval(Env(u, v, 0)), b = Nx->eval(Env(u, v, 0));
        if (!std::isfinite(a) || !std::isfinite(b)) return 0;
        return std::fabs(a - b) > 1e-8 * (1 + std::fabs(a)) ? -1 : 1;
    });
    const std::string form = "(" + M->str() + ") d" + xn + " + (" + N->str() + ") d" + yn + " = 0";
    const std::string formTex = "\\left(" + M->tex() + "\\right) d" + texName(xn) + " + \\left(" + N->tex() + "\\right) d" + texName(yn) + " = 0";
    const std::string pd = "∂M/∂" + yn + " = " + My->str(), qd = "∂N/∂" + xn + " = " + Nx->str();
    const std::string test = "\\frac{\\partial M}{\\partial " + texName(yn) + "} = " + My->tex() + ", \\; \\frac{\\partial N}{\\partial " + texName(xn) + "} = " + Nx->tex();
    const bool isExact = good >= 5;
    if (!factor) {
        if (!isExact) return fail("written as M d" + xn + " + N d" + yn + " = 0, " + pd + " but " + qd + ": not equal.");
        steps.push_back({"Exact equation", form + "   with   " + pd + ", " + qd + ": equal", formTex + " \\quad " + test});
        return exactSolve(M, N);
    }
    if (isExact) return fail("the equation is already exact, and its integrals were not found.");
    for (int v : {X, Y}) {
        // μ(x) works when (My - Nx)/N has no y in it; μ(y) when (Nx - My)/M has no x in it
        Ptr r = Simplifier::simplify(v == X ? div(gap, N) : neg(div(gap, M))), only;
        if (!freeOf(r, 1 - v, only)) continue;
        Ptr I = Integrator(v, name(v)).integrate(only);
        if (!I) { why = "an integrating factor in " + name(v) + " exists, but " + noIntegral(only, v); continue; }
        Ptr mu = expOf(I), m = Simplifier::simplify(mul(mu, M)), n = Simplifier::simplify(mul(mu, N));
        std::vector<Step> before = steps;
        steps.push_back({"Not exact yet", form + "   with   " + pd + ", " + qd, formTex + " \\quad " + test});
        steps.push_back({"Integrating factor that depends on " + name(v) + " only",
                         "μ = e^(∫ " + withD(only, name(v)) + ") = " + mu->str() + "   ⇒   (" + m->str() + ") d" + xn + " + (" + n->str() + ") d" + yn + " = 0 is exact",
                         "\\mu = e^{\\int " + withDTex(only, name(v)) + "} = " + mu->tex() + kSo + "\\left(" + m->tex() + "\\right) d" + texName(xn) +
                             " + \\left(" + n->tex() + "\\right) d" + texName(yn) + " = 0"});
        if (exactSolve(m, n)) return true;
        steps = before;
    }
    return fail(why.empty() ? "no integrating factor that depends on " + xn + " alone or on " + yn + " alone." : why);
}

// ----------------------------------------------------------------------
//  Writing the answer
// ----------------------------------------------------------------------
// num/den = k is nicer as num = k·den
Nice cleared(const Ptr& e, const std::string& kn) {
    TermList T = Simplifier::toTerms(e);
    Term down;
    for (const Term& t : T)
        for (auto& kv : t.factors)
            if (kv.second.power < 0) {
                double& p = down.factors.emplace(kv.first, Factor{kv.second.base, 0}).first->second.power;
                p = std::max(p, -kv.second.power);
            }
    Ptr D = Simplifier::fromTerm(down), top = num(0);
    for (Term t : T) {                                                     // whole factors cancel before anything is expanded
        for (auto& kv : down.factors) {
            double& p = t.factors.emplace(kv.first, Factor{kv.second.base, 0}).first->second.power;
            p += kv.second.power;
            if (std::fabs(p) < 1e-12) t.factors.erase(kv.first);
        }
        top = add(top, Simplifier::fromTerm(t));
    }
    top = Simplifier::simplify(top);
    if (top->kind() == Kind::Neg) top = Simplifier::simplify(neg(top));   // the constant takes the sign
    TermList S = Simplifier::toTerms(top);
    double big = 0;                                                        // and any common number
    for (const Term& t : S) big = big == 0 ? std::fabs(t.coef) : std::min(big, std::fabs(t.coef));
    bool whole = big > 0;
    for (const Term& t : S) whole = whole && std::fabs(t.coef / big - std::round(t.coef / big)) < 1e-9;
    if (whole) for (Term& t : S) t.coef /= big;
    top = Simplifier::fromTerms(S);
    if (S.size() == 1 && S[0].factors.size() == 1 && S[0].factors.begin()->second.base->kind() == Kind::Var) {
        const TermList bottom = Simplifier::toTerms(D);
        if (bottom.size() > 1) {     // y = k(x² + y²) is written x² + y² = ky
            Ptr low = Simplifier::fromTerms(bottom), other = Simplifier::simplify(mul(var(C, kn), top));
            return {low->str() + " = " + other->str(), low->tex() + " = " + other->tex(), Simplifier::simplify(div(low, top))};
        }
    }
    Ptr right = Simplifier::simplify(mul(var(C, kn), D));
    return {top->str() + " = " + right->str(), top->tex() + " = " + right->tex(), Simplifier::simplify(div(top, D))};
}

// 2 ln|x| + ln(1 + y²/x²) = ln(x² + y²)
void joinLogs(TermList& T, const Ptr& x) {
    auto inside = [](const Term& t) -> Ptr {
        if (t.factors.size() != 1) return nullptr;
        const Factor& q = t.factors.begin()->second;
        if (q.power != 1 || q.base->kind() != Kind::Func || static_cast<const Func&>(*q.base).name != "ln") return nullptr;
        Ptr in = static_cast<const Func&>(*q.base).a;
        return in->kind() == Kind::Func && static_cast<const Func&>(*in).name == "abs" ? static_cast<const Func&>(*in).a : in;
    };
    for (size_t i = 0; i < T.size(); ++i) {
        Ptr u = inside(T[i]);
        if (!u || u->kind() != Kind::Var || !u->dependsOn(X)) continue;
        for (size_t j = 0; j < T.size(); ++j) {
            Ptr v = inside(T[j]);
            if (j == i || !v || !v->dependsOn(Y) || v->kind() == Kind::Var) continue;
            const double m = T[i].coef / T[j].coef;
            if (std::fabs(m - 2) > 1e-9) continue;
            TermList whole = Simplifier::toTerms(mul(v, pow(x, num(2))));
            for (const Term& t : whole)
                for (auto& kv : t.factors) if (kv.second.power < 0) return;
            T[j].factors.clear();
            Ptr l = func("ln", Simplifier::fromTerms(whole));
            T[j].factors[l->str()] = Factor{l, 1};
            T.erase(T.begin() + static_cast<long>(i));
            return;
        }
    }
}

Nice Work::niceForm(const Ptr& g) const {
    TermList T = Simplifier::toTerms(g);

    // Case 1: only logarithms, Σ a ln|u| = K
    struct Log { double a; Ptr u; };
    std::vector<Log> logs;
    bool onlyLogs = !T.empty();
    for (const Term& t : T) {
        if (t.factors.size() != 1) { onlyLogs = false; break; }
        const Factor& q = t.factors.begin()->second;
        if (q.power != 1 || q.base->kind() != Kind::Func || static_cast<const Func&>(*q.base).name != "ln") { onlyLogs = false; break; }
        Ptr in = static_cast<const Func&>(*q.base).a;
        if (in->kind() == Kind::Func && static_cast<const Func&>(*in).name == "abs") in = static_cast<const Func&>(*in).a;
        logs.push_back({t.coef, Simplifier::simplify(in)});
    }
    if (onlyLogs) {
        double a = 0, b = 0;
        int alone = -1;
        bool simple = true, others = true;   // simple: only ln|x| and ln|y|.  others: y appears nowhere else
        for (size_t i = 0; i < logs.size(); ++i) {
            bool isVar = logs[i].u->kind() == Kind::Var;
            if (isVar && logs[i].u->dependsOn(Y)) { a = logs[i].a; alone = static_cast<int>(i); }
            else { others = others && !logs[i].u->dependsOn(Y); if (isVar) b = logs[i].a; }
            simple = simple && isVar;
        }
        if (simple && a != 0 && b != 0) {    // a ln|y| + b ln|x| = K   ⇒   y = k x^(-b/a)
            double e = -b / a;
            std::string ex = formatNumber(e);
            if (ex.find('/') != std::string::npos || e < 0) ex = "(" + ex + ")";
            std::string power = a == 1 ? "K" : a == -1 ? "(-K)" : "(K/" + formatNumber(a) + ")";
            std::string texPower = a == 1 ? "K" : a == -1 ? "-K" : "\\frac{K}{" + formatNumber(a) + "}";
            return {g->str() + " = K   ⇒   " + yn + " = " + kn + (e == 1 ? xn : xn + "^" + ex) + "   (" + kn + " = ±e^" + power + ", any constant)",
                    g->tex() + " = K" + kSo + texName(yn) + " = " + kn + (e == 1 ? " " + texName(xn) : " " + texName(xn) + "^{" + texNumber(e) + "}") +
                        " \\quad \\left(" + kn + " = \\pm e^{" + texPower + "}, \\text{ any constant}\\right)",
                    div(variable(Y), pow(variable(X), num(e)))};
        }
        Nice end;
        if (alone >= 0 && others) {          // y = k · product of the rest
            Ptr p = var(C, kn);
            for (size_t i = 0; i < logs.size(); ++i)
                if (static_cast<int>(i) != alone) p = mul(p, pow(logs[i].u, num(-logs[i].a / a)));
            p = Simplifier::simplify(p);
            end = {yn + " = " + p->str(), texName(yn) + " = " + p->tex(), div(y, Simplifier::simplify(p->substitute(C, num(1))))};
        } else {                             // product of the powers = k, with whole powers when possible
            double least = 0;
            for (const Log& l : logs) least = least == 0 ? std::fabs(l.a) : std::min(least, std::fabs(l.a));
            double scale = 1 / least;
            for (int m = 1; m <= 6; ++m) {
                bool whole = true;
                for (const Log& l : logs) whole = whole && std::fabs(l.a * m / least - std::round(l.a * m / least)) < 1e-9;
                if (whole) { scale = m / least; break; }
            }
            Ptr p = num(1);
            for (const Log& l : logs) p = mul(p, pow(l.u, num(std::round(l.a * scale * 1e9) / 1e9)));
            end = cleared(Simplifier::simplify(p), kn);
        }
        return {g->str() + " = K   ⇒   " + end.text, g->tex() + " = K" + kSo + end.tex, end.k};
    }

    joinLogs(T, x);
    // Case 2: y in a denominator and nothing but powers: clear it
    bool algebraic = true, under = false;
    for (const Term& t : T)
        for (auto& kv : t.factors) {
            algebraic = algebraic && kv.second.base->kind() != Kind::Func;
            under = under || (kv.second.power < 0 && kv.second.base->dependsOn(Y));
        }
    if (algebraic && under && T.size() > 1) return cleared(g, kn);

    // Case 3: clear fractions, x-terms first, first coefficient positive.
    long long L = 1;
    for (const Term& t : T) {
        bool found = false;
        for (long long q = 1; q <= 100 && !found; ++q)
            if (std::fabs(t.coef * q - std::round(t.coef * q)) < 1e-9) { L = std::lcm(L, q); found = true; }
        if (!found || L > 10000) { L = 1; break; }
    }
    std::stable_sort(T.begin(), T.end(), [](const Term& p, const Term& q) {
        auto rank = [](const Term& t) {
            bool hasX = false, hasY = false;
            for (auto& kv : t.factors) { hasX |= kv.second.base->dependsOn(X); hasY |= kv.second.base->dependsOn(Y); }
            return hasY ? (hasX ? 1 : 2) : 0;
        };
        return rank(p) < rank(q);
    });
    double sign = (!T.empty() && T[0].coef < 0) ? -1 : 1;
    for (Term& t : T) t.coef *= sign * static_cast<double>(L);
    Ptr tidy = Simplifier::fromTerms(T);
    return {tidy->str() + " = " + kn, tidy->tex() + " = " + kn, tidy};
}

}  // namespace

ClosedForm ClosedFormSolver::solve(const Ode& ode) const {
    ClosedForm r;
    struct Method { std::string name; std::function<bool(Work&)> run; };
    const std::vector<Method> methods = {
        {"Separable", [](Work& w) { return w.separable(); }},
        {"Linear in " + ode.yn, [](Work& w) { return w.linear(Y); }},
        {"Linear in " + ode.xn, [](Work& w) { return w.linear(X); }},
        {"Exact", [](Work& w) { return w.exact(false); }},
        {"Homogeneous (" + ode.yn + " = v" + ode.xn + ")", [](Work& w) { return w.homogeneous(); }},
        {"Bernoulli in " + ode.yn, [](Work& w) { return w.bernoulli(Y); }},
        {"Bernoulli in " + ode.xn, [](Work& w) { return w.bernoulli(X); }},
        {"Integrating factor", [](Work& w) { return w.exact(true); }},
    };
    for (const Method& m : methods) {
        Work w(ode);
        std::string why;
        try {
            if (!m.run(w)) why = w.why;
            else if (const int points = w.verify(w.G)) {
                Nice nice = w.nice.text.empty() ? w.niceForm(w.G) : w.nice;
                r.found = true;
                r.method = m.name;
                r.G = w.G;
                r.result = nice.text;
                r.resultTex = nice.tex;
                r.k = nice.k;
                r.steps = w.steps;
                r.steps.push_back({"Solution (closed form)", r.result, r.resultTex});
                r.steps.push_back({"Check", "Differentiating the answer gives back the equation at " + std::to_string(points) +
                                                " test points (checked by the program)."});
                r.attempts.push_back({m.name, "Solved."});
                return r;
            } else why = "the answer did not pass the program's own check, so it is not shown.";
        } catch (const InputError&) {
            why = "the expressions became too large to work with.";
        }
        r.attempts.push_back({m.name, why});
    }
    r.steps.push_back({"No closed form found", "None of the " + std::to_string(r.attempts.size()) + " methods solves this equation; the list below says where each one stopped. " + kRk4});
    return r;
}

ClosedForm ClosedFormSolver::solve(const Family& fa, const Box& view) const {
    ClosedForm r;
    const std::string xt = texName(fa.xn), yt = texName(fa.yn);
    if (fa.trajVertical) {
        const std::string kind = fa.polar ? "rays from the origin" : fa.parametric ? "each trajectory joins the points with the same t" : "vertical lines";
        r.found = true;
        r.method = "Direct";
        r.result = fa.xn + " = k";
        r.resultTex = xt + " = k";
        r.k = var(X, fa.xn);
        r.steps.push_back({"Solve", "d" + fa.xn + "/d" + fa.yn + " = 0   ⇒   " + fa.xn + " = k   (" + kind + ")",
                           "\\frac{d" + xt + "}{d" + yt + "} = 0" + kSo + xt + " = k \\quad \\left(\\text{" + kind + "}\\right)"});
        return r;
    }
    if (fa.trajHorizontal) {
        const std::string kind = fa.polar ? "circles around the origin" : "horizontal lines";
        r.found = true;
        r.method = "Direct";
        r.result = fa.yn + " = k";
        r.resultTex = yt + " = k";
        r.k = var(Y, fa.yn);
        r.steps.push_back({"Solve", "d" + fa.yn + "/d" + fa.xn + " = 0   ⇒   " + fa.yn + " = k   (" + kind + ")",
                           "\\frac{d" + yt + "}{d" + xt + "} = 0" + kSo + yt + " = k \\quad \\left(\\text{" + kind + "}\\right)"});
        return r;
    }
    if (!fa.ortho) {
        const std::string why = fa.paramName + " was not eliminated symbolically, so there is no equation in " + fa.xn + " and " + fa.yn + " alone to solve.";
        r.attempts.push_back({"All methods", why});
        r.steps.push_back({"No closed form attempted", why + " " + kRk4});
        return r;
    }
    r = solve(Ode{fa.ortho, fa.xn, fa.yn, fa.sampleBox(view)});
    return r;
}

}  // namespace ot
