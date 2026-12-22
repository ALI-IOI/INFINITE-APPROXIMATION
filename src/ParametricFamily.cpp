// ParametricFamily.cpp
#include "ParametricFamily.h"

#include <algorithm>
#include <cmath>

#include "Differentiator.h"
#include "Parser.h"

namespace ot {

using namespace E;

namespace {
const std::string kSo = " \\;\\Rightarrow\\; ";

// One half, "x = ...". The rest of the text is blanked out, so error positions stay right.
Ptr half(const std::string& text, size_t from, size_t to, char name, char param) {
    size_t eq = text.find('=', from);
    std::string left = eq < to ? text.substr(from, eq - from) : "";
    left.erase(std::remove_if(left.begin(), left.end(), [](unsigned char ch) { return ch <= ' '; }), left.end());
    if (left != std::string(1, name))
        throw InputError(std::string("Parametric curves need both parts, x first: x = c cos(t), y = c sin(t). The part for '") + name +
                         "' was not found.");
    std::string rest = std::string(eq + 1, ' ') + text.substr(eq + 1, to - eq - 1);
    return Parser(param, Vars::T).parseExpression(rest);
}
}  // namespace

ParametricFamily::ParametricFamily(const std::string& text, char param, double degrees, double tMin, double tMax)
    : t0_(tMin), t1_(tMax) {
    if (text.size() > kMaxInputLength)
        throw InputError("The input is too long: " + std::to_string(text.size()) + " characters, but at most " +
                         std::to_string(kMaxInputLength) + " are allowed.");
    paramName = std::string(1, param);
    parametric = true;
    xn = "t";
    yn = paramName;
    setAngle(degrees);
    size_t cut = text.find_first_of(",;");
    if (cut == std::string::npos)
        throw InputError("Parametric curves need two parts with a comma between them: x = c cos(t), y = c sin(t).");
    x_ = half(text, 0, cut, 'x', param);
    y_ = half(text, cut + 1, text.size(), 'y', param);
    if (!x_->dependsOn(C) && !y_->dependsOn(C))
        throw InputError("The equations do not contain the parameter '" + paramName + "', so they give ONE curve, not a family of curves.");
    if (!x_->dependsOn(X) && !y_->dependsOn(X))
        throw InputError("The equations do not contain t, so they give single points, not curves.");
    xt_ = Differentiator::partial(x_, X); yt_ = Differentiator::partial(y_, X);
    xc_ = Differentiator::partial(x_, C); yc_ = Differentiator::partial(y_, C);

    const std::string& c = paramName;
    steps.push_back({"Family of curves (parameter " + c + ", t runs along each curve)", "x = " + x_->str() + ",   y = " + y_->str(),
                     "x = " + x_->tex() + ", \\quad y = " + y_->tex()});
    steps.push_back({"Differentiate along the curve (t) and from curve to curve (" + c + ")",
                     "dx/dt = " + xt_->str() + ",   dy/dt = " + yt_->str() + ",   dx/d" + c + " = " + xc_->str() + ",   dy/d" + c + " = " + yc_->str(),
                     "x_t = " + xt_->tex() + ", \\; y_t = " + yt_->tex() + ", \\; x_{" + c + "} = " + xc_->tex() + ", \\; y_{" + c + "} = " + yc_->tex()});

    // The trajectory as c(t). The parameter becomes the second variable of the equation.
    Ptr v = var(Y, c);
    auto inC = [&](const Ptr& p) { return Simplifier::simplify(p->substitute(C, v)); };
    Ptr a = inC(xt_), b = inC(yt_), p = inC(xc_), q = inC(yc_);
    Ptr along = Simplifier::simplify(add(pow(a, num(2)), pow(b, num(2))));
    Ptr dot = Simplifier::simplify(add(mul(a, p), mul(b, q)));
    Ptr cross = Simplifier::simplify(sub(mul(a, q), mul(b, p)));
    if (isNum(cross, 0))
        throw InputError("The curves for different values of " + c + " lie on top of each other, so they do not cover the plane as a family.");
    linearInC = false;
    if (rightAngle()) {
        const std::string title = "Orthogonal trajectories: the step along (dt, d" + c + ") must be perpendicular to the curve";
        const std::string rule = "E dt + B d" + c + " = 0,   E = " + along->str() + ",   B = " + dot->str();
        const std::string ruleTex = "E\\,dt + B\\,d" + c + " = 0, \\quad E = " + along->tex() + ", \\quad B = " + dot->tex();
        if (isNum(dot, 0)) {
            trajVertical = true;
            steps.push_back({title, rule + "   ⇒   dt = 0", ruleTex + kSo + "dt = 0"});
        } else {
            ortho = Simplifier::simplify(neg(div(along, dot)));
            steps.push_back({title, rule + "   ⇒   d" + c + "/dt = " + ortho->str(), ruleTex + kSo + "\\frac{d" + c + "}{dt} = " + ortho->tex()});
        }
    } else {
        Ptr T = num(tanDegrees(angle));
        const std::string deg = formatNumber(angle);
        ortho = Simplifier::simplify(div(mul(along, T), sub(cross, mul(dot, T))));
        steps.push_back({"Trajectories at " + deg + "°, with T = tan " + deg + "° = " + T->str(),
                         "E = " + along->str() + ",   B = " + dot->str() + ",   J = " + cross->str() + "   ⇒   d" + c + "/dt = ET/(J − BT) = " + ortho->str(),
                         "E = " + along->tex() + ", \\; B = " + dot->tex() + ", \\; J = " + cross->tex() + kSo + "\\frac{d" + c +
                             "}{dt} = \\frac{ET}{J - BT} = " + ortho->tex()});
    }
}

void ParametricFamily::point(const Local& s, double& x, double& y) const {
    Env env(s.t, 0, s.c);
    x = x_->eval(env);
    y = y_->eval(env);
}

// Newton's method in two unknowns: x(t, c) = x, y(t, c) = y.
bool ParametricFamily::locate(double x, double y, Local& s) const {
    if (std::isnan(s.t)) return false;
    double t = s.t, c = s.c;
    for (int it = 0; it < 30; ++it) {
        Env env(t, 0, c);
        double fx = x_->eval(env) - x, fy = y_->eval(env) - y;
        double a = xt_->eval(env), b = xc_->eval(env), d = yt_->eval(env), e = yc_->eval(env), J = a * e - b * d;
        if (!std::isfinite(fx) || !std::isfinite(fy) || !std::isfinite(J) || std::fabs(J) < 1e-12) return false;
        double dt = (fx * e - fy * b) / J, dc = (fy * a - fx * d) / J;
        double big = std::max(std::fabs(dt), std::fabs(dc) / (1 + std::fabs(c)));
        double damp = big > 0.5 ? 0.5 / big : 1;
        t -= damp * dt;
        c -= damp * dc;
        if (big < 1e-11) {
            if (t < t0_ - 1e-6 || t > t1_ + 1e-6) {
                // the curve goes on past the end of its range only when the range closes it (a full circle)
                double span = t1_ - t0_, other = t < t0_ ? t + span : t - span;
                if (other < t0_ - 1e-6 || other > t1_ + 1e-6) return false;
                Env again(other, 0, c);
                if (std::hypot(x_->eval(again) - x, y_->eval(again) - y) > 1e-7 * (1 + std::hypot(x, y))) return false;
                t = other;
            }
            s.t = t; s.c = c;
            return true;
        }
    }
    return false;
}

bool ParametricFamily::locateOn(double x, double y, Local& s) const {
    Local tried = s;
    if (!locate(x, y, tried)) return false;
    s = tried;
    return true;
}

std::vector<Local> ParametricFamily::members(double x, double y) const {
    std::vector<Local> out;
    const int N = 48;
    std::vector<double> d((N + 1) * (N + 1));
    auto tAt = [&](int i) { return t0_ + (t1_ - t0_) * i / N; };
    auto cAt = [&](int j) { return std::sinh(3.5 * (2.0 * j / N - 1) + 0.011); };
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) {
            Env env(tAt(i), 0, cAt(j));
            double h = std::hypot(x_->eval(env) - x, y_->eval(env) - y);
            d[j * (N + 1) + i] = std::isfinite(h) ? h : 1e300;
        }
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) {
            double h = d[j * (N + 1) + i];
            bool lowest = h < 1e299;
            for (int a = -1; a <= 1 && lowest; ++a)
                for (int b = -1; b <= 1 && lowest; ++b)
                    if (j + a >= 0 && j + a <= N && i + b >= 0 && i + b <= N) lowest = h <= d[(j + a) * (N + 1) + i + b];
            if (!lowest) continue;
            Local s{cAt(j), tAt(i)};
            if (!locate(x, y, s)) continue;
            bool known = false;
            for (const Local& o : out) known |= std::fabs(o.c - s.c) < 1e-6 * (1 + std::fabs(s.c)) && std::fabs(o.t - s.t) < 1e-6;
            if (!known) out.push_back(s);
        }
    return out;
}

bool ParametricFamily::normal(double, double, const Local& s, double& gx, double& gy) const {
    if (std::isnan(s.t)) return false;
    Env env(s.t, 0, s.c);
    gx = -yt_->eval(env);  // perpendicular to the tangent (x_t, y_t)
    gy = xt_->eval(env);
    return std::isfinite(gx) && std::isfinite(gy);
}

double ParametricFamily::changeWithC(double, double, const Local& s) const {
    if (std::isnan(s.t)) return NAN;
    Env env(s.t, 0, s.c);
    return xt_->eval(env) * yc_->eval(env) - yt_->eval(env) * xc_->eval(env);
}

void ParametricFamily::member(double c, const Box& area, std::vector<Polyline>& out) const {
    const int N = 1600;
    Box ext = area.expanded(0.5);
    Polyline cur;
    cur.c = c;
    auto finish = [&]() {
        if (cur.size() >= 2) out.push_back(cur);
        cur.pts.clear();
        cur.at.clear();
    };
    double px = 0, py = 0;
    for (int i = 0; i <= N; ++i) {
        double t = t0_ + (t1_ - t0_) * i / N;
        Env env(t, 0, c);
        double x = x_->eval(env), y = y_->eval(env);
        bool ok = std::isfinite(x) && std::isfinite(y) && ext.contains(x, y);
        if (ok && cur.size() > 0 && std::hypot(x - px, y - py) > std::min(area.width(), area.height()) / 3) finish();  // jump
        if (ok) { cur.add(x, y); cur.at.push_back({c, t}); }
        else finish();
        px = x; py = y;
    }
    finish();
}

}  // namespace ot
