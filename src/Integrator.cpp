// Integrator.cpp
#include "Integrator.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "Differentiator.h"
#include "Types.h"

namespace ot {

using namespace E;

Ptr lnAbs(const Ptr& u) { return func("ln", func("abs", u)); }

namespace {

// Sample values for the numeric tests: ordinary numbers that hit no special point.
const double kAt[] = {0.37, 0.91, 1.43, 2.17, -0.58, 3.1, -1.27, 0.12};
Env sample(int var, double v, double other) { return var == X ? Env(v, other, 0.7) : Env(other, v, 0.7); }

bool same(double a, double b, double tol = 1e-8) { return std::fabs(a - b) <= tol * (1e-6 + std::fmax(std::fabs(a), std::fabs(b))); }

// ---------- polynomials with number coefficients, lowest power first ----------
using Poly = std::vector<double>;
constexpr size_t kMaxDegree = 12;

void trim(Poly& p) {
    double big = 0;
    for (double a : p) big = std::fmax(big, std::fabs(a));
    while (!p.empty() && std::fabs(p.back()) <= 1e-10 * big) p.pop_back();
}
Poly plus(const Poly& a, const Poly& b, double s = 1) {
    Poly r(std::max(a.size(), b.size()), 0.0);
    for (size_t i = 0; i < a.size(); ++i) r[i] += a[i];
    for (size_t i = 0; i < b.size(); ++i) r[i] += s * b[i];
    trim(r);
    return r;
}
Poly times(const Poly& a, const Poly& b) {
    if (a.empty() || b.empty()) return {};
    Poly r(a.size() + b.size() - 1, 0.0);
    for (size_t i = 0; i < a.size(); ++i)
        for (size_t j = 0; j < b.size(); ++j) r[i + j] += a[i] * b[j];
    trim(r);
    return r;
}
double at(const Poly& p, double v) {
    double r = 0;
    for (size_t i = p.size(); i-- > 0;) r = r * v + p[i];
    return r;
}
// a = q b + r
void divide(const Poly& a, const Poly& b, Poly& q, Poly& r) {
    r = a;
    q.assign(a.size() >= b.size() ? a.size() - b.size() + 1 : 0, 0.0);
    for (size_t i = q.size(); i-- > 0;) {
        q[i] = r[i + b.size() - 1] / b.back();
        for (size_t j = 0; j < b.size(); ++j) r[i + j] -= q[i] * b[j];
        r.resize(i + b.size() - 1);
    }
    trim(r);
}

// e = P / Q as polynomials in var; false when e is anything else.
bool fraction(const Ptr& e, int var, Poly& P, Poly& Q) {
    Q = {1};
    if (!e->dependsOn(var)) {
        if (e->dependsOn(X) || e->dependsOn(Y) || e->dependsOn(C)) return false;
        double v = e->eval(Env());
        if (!std::isfinite(v)) return false;
        P = v == 0 ? Poly{} : Poly{v};
        return true;
    }
    if (e->kind() == Kind::Var) { P = {0, 1}; return true; }
    if (e->kind() == Kind::Neg) {
        if (!fraction(static_cast<const Neg&>(*e).a, var, P, Q)) return false;
        for (double& a : P) a = -a;
        return true;
    }
    if (e->kind() == Kind::Func || e->kind() == Kind::Num) return false;
    auto& b = static_cast<const Binary&>(*e);
    Poly p1, q1, p2, q2;
    if (!fraction(b.l, var, p1, q1)) return false;
    if (e->kind() == Kind::Pow) {
        if (!isNum(b.r)) return false;
        double n = static_cast<const Num&>(*b.r).value;
        if (n != std::round(n) || std::fabs(n) > 8) return false;
        P = {1};
        for (int i = 0; i < static_cast<int>(std::fabs(n)); ++i) { P = times(P, p1); Q = times(Q, q1); }
        if (n < 0) std::swap(P, Q);
        return P.size() <= kMaxDegree + 1 && Q.size() <= kMaxDegree + 1 && !Q.empty();
    }
    if (!fraction(b.r, var, p2, q2)) return false;
    if (e->kind() == Kind::Mul) { P = times(p1, p2); Q = times(q1, q2); }
    else if (e->kind() == Kind::Div) { P = times(p1, q2); Q = times(q1, p2); }
    else { P = plus(times(p1, q2), times(p2, q1), e->kind() == Kind::Sub ? -1 : 1); Q = times(q1, q2); }
    return P.size() <= kMaxDegree + 1 && Q.size() <= kMaxDegree + 1 && !Q.empty();
}

// sqrt(v) as a number when it is a nice one, else as √(v)
Ptr rootOf(double v) {
    double r = std::sqrt(v);
    for (int q = 1; q <= 12; ++q)
        if (std::fabs(r * q - std::round(r * q)) < 1e-10) return num(std::round(r * q) / q);
    // √(7/16) = √7/4: whole numbers under the root, square factors in front
    for (int q = 1; q <= 100; ++q) {
        double p = std::round(v * q);
        if (std::fabs(v * q - p) > 1e-10 * p || p * q > 1e6) continue;
        long long in = static_cast<long long>(p) * q, out = 1;
        for (long long s = 2; s * s <= in; ++s)
            while (in % (s * s) == 0) { in /= s * s; out *= s; }
        return mul(num(static_cast<double>(out) / q), func("sqrt", num(static_cast<double>(in))));
    }
    return func("sqrt", num(v));
}
double tidy(double v) {  // 0.33333333331 -> 1/3
    for (int q = 1; q <= 60; ++q)
        if (std::fabs(v * q - std::round(v * q)) < 1e-9) return std::round(v * q) / q;
    return v;
}

void collect(const Ptr& e, int var, std::vector<Ptr>& out, std::set<std::string>& seen) {
    if (!e->dependsOn(var) || e->kind() == Kind::Var || out.size() > 24) return;
    if (seen.insert(e->str()).second) out.push_back(e);
    if (e->kind() == Kind::Neg) collect(static_cast<const Neg&>(*e).a, var, out, seen);
    else if (e->kind() == Kind::Func) {
        auto& f = static_cast<const Func&>(*e);
        if (f.name == "sin" || f.name == "cos")   // 1 ± cos and 1 ± sin often hide behind sin / (1 + cos)
            for (const char* n : {"cos", "sin"})
                for (int s : {-1, 1}) {
                    Ptr u = s < 0 ? sub(num(1), func(n, f.a)) : add(num(1), func(n, f.a));
                    if (seen.insert(u->str()).second) out.push_back(u);
                }
        collect(f.a, var, out, seen);
    } else if (e->kind() != Kind::Num) {
        auto& b = static_cast<const Binary&>(*e);
        collect(b.l, var, out, seen);
        collect(b.r, var, out, seen);
    }
}

}  // namespace

bool freeOf(const Ptr& e, int var, Ptr& out) {
    if (!e->dependsOn(var)) { out = e; return true; }
    int tested = 0;
    for (double other : kAt) {
        double first = NAN;
        for (double v : kAt) {
            double r = e->eval(sample(var, v, other));
            if (!std::isfinite(r)) continue;
            if (std::isnan(first)) { first = r; continue; }
            if (!same(first, r)) return false;
            ++tested;
        }
    }
    if (tested < 8) return false;
    for (double v : {1.0, 2.0, 0.0, 3.0, -1.0}) {
        Ptr r = Simplifier::simplify(e->substitute(var, num(v)));
        int good = 0;
        for (double other : kAt) good += std::isfinite(r->eval(sample(var, 0, other)));
        if (good >= 4) { out = r; return true; }
    }
    return false;
}

Integrator::Integrator(int var, std::string name) : var_(var), v_(E::var(var, name)) {}

double Integrator::linear(const Ptr& base) const {
    Ptr d = Differentiator::partial(base, var_);
    return isNum(d) ? static_cast<const Num&>(*d).value : 0;
}

bool Integrator::checks(const Ptr& e, const Ptr& answer) const {
    Ptr d = Differentiator::partial(answer, var_);
    int good = 0;
    for (double other : kAt)
        for (double v : kAt) {
            Env env = sample(var_, v, other);
            double a = e->eval(env), b = d->eval(env);
            if (!std::isfinite(a) || !std::isfinite(b)) continue;
            if (std::fabs(a - b) > 1e-7 * (1 + std::fabs(a))) return false;
            ++good;
        }
    return good >= 4;
}

Ptr Integrator::integrate(const Ptr& e) const {
    Ptr r = attempt(Simplifier::simplify(e));
    if (!r) return nullptr;
    r = Simplifier::simplify(r);
    return checks(e, r) ? r : nullptr;
}

Ptr Integrator::attempt(const Ptr& e) const {
    if (!e->dependsOn(var_)) return mul(e, v_);
    TermList T = Simplifier::toTerms(e);
    auto sum = [&](auto rule) -> Ptr {
        Ptr s = num(0);
        for (const Term& t : T) {
            Ptr p = rule(t);
            if (!p) return nullptr;
            s = add(s, p);
        }
        return s;
    };
    if (Ptr r = sum([&](const Term& t) { return table(t); })) return r;
    if (Ptr r = substitution(e)) return r;
    if (Ptr r = rational(e)) return r;
    return sum([&](const Term& t) { return term(t, 0); });
}

// ---------- rule 1 ----------
Ptr Integrator::table(const Term& t) const {
    // factors that do not contain the variable are constants
    Ptr outside = num(1);
    Term in;
    in.coef = t.coef;
    for (auto& kv : t.factors) {
        if (kv.second.base->dependsOn(var_)) in.factors[kv.first] = kv.second;
        else outside = mul(outside, pow(kv.second.base, num(kv.second.power)));
    }
    Ptr k = num(t.coef);
    if (in.factors.empty()) return mul(outside, mul(k, v_));        // ∫ k dv = k v
    if (in.factors.size() != 1) return nullptr;
    const Factor& f = in.factors.begin()->second;
    double n = f.power;
    Ptr base = f.base;
    if (base->kind() == Kind::Func && static_cast<const Func&>(*base).name == "sqrt") {  // √u is u^(1/2)
        base = static_cast<const Func&>(*base).a;
        n /= 2;
    }
    Ptr r;
    if (base->kind() == Kind::Var) {
        if (n == -1) r = mul(k, lnAbs(v_));                         // ∫ k/v dv = k ln|v|
        else r = mul(div(k, num(n + 1)), pow(v_, num(n + 1)));      // ∫ k v^n dv = k v^(n+1)/(n+1)
    } else if (base->kind() == Kind::Func) {
        auto& fn = static_cast<const Func&>(*base);
        double a = linear(fn.a);
        if (a == 0) return nullptr;
        Ptr ka = num(t.coef / a);
        if (fn.name == "exp")                                       // ∫ k e^(n u) = k e^(n u) / (n a)
            r = mul(num(t.coef / (n * a)), func("exp", Simplifier::simplify(mul(num(n), fn.a))));
        else if (n == 1 && fn.name == "sin") r = neg(mul(ka, func("cos", fn.a)));
        else if (n == 1 && fn.name == "cos") r = mul(ka, func("sin", fn.a));
        else if (n == 1 && fn.name == "sinh") r = mul(ka, func("cosh", fn.a));
        else if (n == 1 && fn.name == "cosh") r = mul(ka, func("sinh", fn.a));
        else if (n == 1 && fn.name == "tan") r = neg(mul(ka, lnAbs(func("cos", fn.a))));
        else if (n == -2 && fn.name == "cos") r = mul(ka, func("tan", fn.a));
        else if (n == -2 && fn.name == "sin") r = neg(mul(ka, div(func("cos", fn.a), func("sin", fn.a))));
        else if (n == 2 && (fn.name == "sin" || fn.name == "cos")) {  // sin² = (1 - cos 2u)/2
            Ptr s2 = mul(num(t.coef / (4 * a)), func("sin", Simplifier::simplify(mul(num(2), fn.a))));
            Ptr halfV = mul(num(t.coef / 2), v_);
            r = fn.name == "sin" ? sub(halfV, s2) : add(halfV, s2);
        } else return nullptr;
    } else {
        double a = linear(base);                                    // base = a v + b
        if (a == 0) return nullptr;
        if (n == -1) r = mul(div(k, num(a)), lnAbs(base));
        else r = mul(div(k, num((n + 1) * a)), pow(base, num(n + 1)));
    }
    return mul(outside, r);
}

// ---------- rule 2: e = k g(u) u' ----------
Ptr Integrator::substitution(const Ptr& e) const {
    std::vector<Ptr> us;
    std::set<std::string> seen;
    collect(e, var_, us, seen);
    std::stable_sort(us.begin(), us.end(), [](const Ptr& a, const Ptr& b) { return a->nodes < b->nodes; });
    for (const Ptr& u : us) {
        Ptr du = Differentiator::partial(u, var_);
        if (isNum(du, 0)) continue;
        struct Shape { Ptr g, G; };
        std::vector<Shape> shapes;
        for (double n : {-1.0, 1.0, 2.0, 3.0, -2.0, -3.0, 0.5, -0.5, 1.5, -1.5})
            shapes.push_back({pow(u, num(n)), n == -1 ? lnAbs(u) : div(pow(u, num(n + 1)), num(n + 1))});
        shapes.push_back({func("exp", u), func("exp", u)});
        shapes.push_back({func("sin", u), neg(func("cos", u))});
        shapes.push_back({func("cos", u), func("sin", u)});
        for (const Shape& s : shapes) {
            Ptr ratio = div(e, mul(s.g, du)), k;
            // a quick numeric test first: simplifying every candidate would be slow
            double first = NAN;
            int hits = 0;
            bool constant = true;
            for (double v : kAt) {
                double r = ratio->eval(sample(var_, v, 0.83));
                if (!std::isfinite(r)) continue;
                if (std::isnan(first)) first = r;
                else if (!same(first, r)) { constant = false; break; }
                ++hits;
            }
            if (!constant || hits < 3) continue;
            double second = ratio->eval(sample(var_, 0.91, 1.9)), third = ratio->eval(sample(var_, 1.43, 0.31));
            if (same(first, second) && same(first, third)) k = num(tidy(first));
            else if (!freeOf(Simplifier::simplify(ratio), var_, k)) continue;
            return mul(k, s.G);
        }
    }
    return nullptr;
}

// ---------- rule 3 ----------
Ptr Integrator::rational(const Ptr& e) const {
    Poly P, Q;
    if (!fraction(e, var_, P, Q)) return nullptr;
    trim(P); trim(Q);
    if (Q.empty()) return nullptr;
    // cancel common powers of v and common linear factors while looking for the roots of Q
    double lead = Q.back();
    for (double& a : P) a /= lead;
    for (double& a : Q) a /= lead;
    struct Root { double r; int times; };
    std::vector<Root> roots;
    Poly rest = Q;
    auto takeRoot = [&](double r) {
        while (rest.size() > 1) {
            double scale = 0;
            for (size_t i = 0; i < rest.size(); ++i) scale += std::fabs(rest[i]) * std::pow(std::fabs(r), static_cast<double>(i));
            if (std::fabs(at(rest, r)) > 1e-9 * scale) return;
            Poly q, rem;
            divide(rest, {-r, 1}, q, rem);
            rest = q;
            double sp = 0;
            for (size_t i = 0; i < P.size(); ++i) sp += std::fabs(P[i]) * std::pow(std::fabs(r), static_cast<double>(i));
            if (P.size() > 1 && std::fabs(at(P, r)) <= 1e-9 * sp) {   // the same factor on top: cancel it
                divide(P, {-r, 1}, q, rem);
                P = q;
                continue;
            }
            if (!roots.empty() && roots.back().r == r) ++roots.back().times;
            else roots.push_back({r, 1});
        }
    };
    takeRoot(0);
    for (int q = 1; q <= 6 && rest.size() > 1; ++q)
        for (int p = 1; p <= 40 && rest.size() > 1; ++p) { takeRoot(static_cast<double>(p) / q); takeRoot(-static_cast<double>(p) / q); }
    struct Quad { double p, q; };                                    // v² + p v + q without real roots
    std::vector<Quad> quads;
    if (rest.size() == 5 && std::fabs(rest[1]) < 1e-10 && std::fabs(rest[3]) < 1e-10) {  // v⁴ + b v² + d
        double b = rest[2], d = rest[0], disc = b * b - 4 * d;
        if (disc > 1e-9) {
            for (int s : {-1, 1}) {
                double w = (-b + s * std::sqrt(disc)) / 2;
                if (w < 0) quads.push_back({0, -w});
                else { roots.push_back({std::sqrt(w), 1}); roots.push_back({-std::sqrt(w), 1}); }
            }
            rest = {1};
        } else if (disc < -1e-9) {                                   // (v² + s v + m)(v² - s v + m), m² = d
            double m = std::sqrt(d), s = std::sqrt(2 * m - b);
            quads.push_back({s, m});
            quads.push_back({-s, m});
            rest = {1};
        }
    }
    if (rest.size() == 3) {
        double p = rest[1], q = rest[0], disc = p * p - 4 * q;
        if (disc < 0) quads.push_back({p, q});
        else if (disc > 1e-12) { roots.push_back({(-p + std::sqrt(disc)) / 2, 1}); roots.push_back({(-p - std::sqrt(disc)) / 2, 1}); }
        else return nullptr;
        rest = {1};
    }
    if (rest.size() > 1) return nullptr;
    Poly D{1};
    for (const Root& r : roots) for (int i = 0; i < r.times; ++i) D = times(D, {-r.r, 1});
    for (const Quad& q : quads) D = times(D, {q.q, q.p, 1});
    Poly whole, top;
    divide(P, D, whole, top);
    Ptr out = num(0);
    for (size_t i = 0; i < whole.size(); ++i)
        if (whole[i] != 0) out = add(out, mul(num(tidy(whole[i] / (i + 1.0))), pow(v_, num(i + 1.0))));
    // partial fractions: unknown numbers found from a linear system (the identity top = Σ part · D/part at enough points)
    std::vector<Poly> parts;                                         // D divided by the denominator of each part, times its numerator shape
    for (const Root& r : roots) {
        Poly den{1};
        for (int i = 0; i < r.times; ++i) {
            den = times(den, {-r.r, 1});
            Poly q, rem;
            divide(D, den, q, rem);
            parts.push_back(q);
        }
    }
    for (const Quad& k : quads) {
        Poly q, rem;
        divide(D, {k.q, k.p, 1}, q, rem);
        parts.push_back(q);
        parts.push_back(times(q, {0, 1}));
    }
    const size_t n = parts.size();
    std::vector<std::vector<double>> A(n, std::vector<double>(n + 1, 0.0));   // one row per power of v
    for (size_t row = 0; row < n; ++row) {
        for (size_t c = 0; c < n; ++c) A[row][c] = row < parts[c].size() ? parts[c][row] : 0;
        A[row][n] = row < top.size() ? top[row] : 0;
    }
    for (size_t c = 0; c < n; ++c) {                                  // Gauss elimination with pivoting
        size_t best = c;
        for (size_t r = c + 1; r < n; ++r) if (std::fabs(A[r][c]) > std::fabs(A[best][c])) best = r;
        if (std::fabs(A[best][c]) < 1e-12) return nullptr;
        std::swap(A[c], A[best]);
        for (size_t r = 0; r < n; ++r) {
            if (r == c) continue;
            double k = A[r][c] / A[c][c];
            for (size_t j = c; j <= n; ++j) A[r][j] -= k * A[c][j];
        }
    }
    size_t i = 0;
    auto next = [&]() { double k = tidy(A[i][n] / A[i][i]); ++i; return std::fabs(k) < 1e-10 ? 0.0 : k; };
    for (const Root& r : roots) {
        Ptr u = sub(v_, num(tidy(r.r)));
        for (int m = 1; m <= r.times; ++m) {
            double k = next();
            if (k == 0) continue;
            out = add(out, m == 1 ? mul(num(k), lnAbs(u)) : neg(div(num(k / (m - 1.0)), pow(u, num(m - 1.0)))));
        }
    }
    for (const Quad& q : quads) {
        double k0 = next(), k1 = next();
        Ptr square = add(add(pow(v_, num(2)), mul(num(tidy(q.p)), v_)), num(tidy(q.q)));
        if (k1 != 0) out = add(out, mul(num(k1 / 2), func("ln", square)));        // positive everywhere: no bars needed
        double left = tidy(k0 - k1 * q.p / 2), s2 = tidy(q.q - q.p * q.p / 4);
        if (std::fabs(left) > 1e-10) {
            Ptr s = rootOf(s2);
            out = add(out, mul(div(num(left), s), func("atan", div(add(v_, num(tidy(q.p / 2))), s))));
        }
    }
    return out;
}

// ---------- rule 4 ----------
Ptr Integrator::byParts(const Term& t, int depth) const {
    if (depth > 6 || t.factors.size() < 1 || t.factors.size() > 2) return nullptr;
    double n = 0;
    const Factor* other = nullptr;
    for (auto& kv : t.factors) {
        if (kv.second.base->kind() == Kind::Var) n = kv.second.power;
        else other = &kv.second;
    }
    if (!other || other->power != 1 || other->base->kind() != Kind::Func) return nullptr;
    auto& fn = static_cast<const Func&>(*other->base);
    if (fn.name == "ln") {                                           // ∫ v^n ln|v| = v^(n+1)/(n+1) ln|v| - v^(n+1)/(n+1)²
        Ptr in = fn.a;
        if (in->kind() == Kind::Func && static_cast<const Func&>(*in).name == "abs") in = static_cast<const Func&>(*in).a;
        if (in->kind() != Kind::Var || n == -1) return nullptr;
        Ptr up = pow(v_, num(n + 1));
        return mul(num(t.coef), sub(mul(div(up, num(n + 1)), other->base), div(up, num((n + 1) * (n + 1)))));
    }
    if (n < 1 || n != std::round(n) || n > 6) return nullptr;
    if (fn.name != "exp" && fn.name != "sin" && fn.name != "cos") return nullptr;
    Term single;
    single.factors[fn.str()] = Factor{other->base, 1};
    Ptr G = table(single);                                           // ∫ v^n g = v^n G - n ∫ v^(n-1) G
    if (!G) return nullptr;
    Ptr less = attempt(Simplifier::simplify(mul(mul(num(n), pow(v_, num(n - 1))), G)));
    if (!less) return nullptr;
    return mul(num(t.coef), sub(mul(pow(v_, num(n)), G), less));
}

Ptr Integrator::term(const Term& t, int depth) const {
    if (Ptr r = table(t)) return r;
    Ptr outside = num(1);
    Term in;
    in.coef = t.coef;
    for (auto& kv : t.factors) {
        if (kv.second.base->dependsOn(var_)) in.factors[kv.first] = kv.second;
        else outside = mul(outside, pow(kv.second.base, num(kv.second.power)));
    }
    Ptr e = Simplifier::fromTerm(in), r;
    if (in.factors.size() == 1) {                                    // ∫ 1/sin u = ln|tan(u/2)| / a, and the same shifted for 1/cos
        const Factor& f = in.factors.begin()->second;
        if (f.power == -1 && f.base->kind() == Kind::Func) {
            auto& fn = static_cast<const Func&>(*f.base);
            double a = linear(fn.a);
            if (a != 0 && fn.name == "sin") r = mul(num(t.coef / a), lnAbs(func("tan", Simplifier::simplify(div(fn.a, num(2))))));
            if (a != 0 && fn.name == "cos") r = mul(num(t.coef / a), lnAbs(add(div(num(1), func("cos", fn.a)), func("tan", fn.a))));
        }
    }
    if (!r) r = substitution(e);
    if (!r) r = rational(e);
    if (!r) r = byParts(in, depth);
    return r ? mul(outside, r) : nullptr;
}

}  // namespace ot
