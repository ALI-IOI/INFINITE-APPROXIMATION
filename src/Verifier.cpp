// Verifier.cpp
#include "Verifier.h"

#include <algorithm>
#include <cmath>

#include "Differentiator.h"
#include "Reading.h"
#include "Simplifier.h"
#include "Tokenizer.h"  // InputError

namespace ot {

using namespace E;

namespace {

constexpr double kTolerance = 0.02;  // accepted |sin(difference)| in the numeric check: within about 1.1 degrees of the wanted angle
constexpr double kMinBend = 0.995;   // where the drawn curve turns by more than about 5.7 degrees at one point it has no single direction
constexpr int kPerTrajectory = 24;
constexpr int kMaxSamples = 240;

// False where the family itself has a corner (for example y = |x| + c at x = 0): there is no tangent to measure against.
bool smoothHere(const Family& fa, const Polyline& p, size_t i, const Local& at, double fx, double fy) {
    for (size_t j : {i - 1, i + 1}) {
        Local near = at;
        double gx, gy;
        if (!fa.locate(p.x(j), p.y(j), near) || !fa.familyDirection(p.x(j), p.y(j), near, gx, gy)) return false;
        if (std::fabs(gx * fx + gy * fy) < kMinBend) return false;
    }
    return true;
}

void numeric(const Family& fa, const std::vector<Polyline>& traj, const Box& view, Verification& v) {
    v.method = "numeric";
    v.against = "the drawn trajectories";
    v.tolerance = kTolerance;
    double worst = 0;
    for (const Polyline& p : traj) {
        if (v.samples + v.skipped >= kMaxSamples) break;
        const size_t n = p.size();
        if (n < 5) continue;
        const size_t stride = std::max<size_t>(1, (n - 2) / kPerTrajectory);
        for (size_t i = 1; i + 1 < n; i += stride) {
            double x = p.x(i), y = p.y(i);
            if (!view.contains(x, y)) continue;
            // direction of the trajectory, from the neighbouring points of the drawn curve
            double ax = p.x(i) - p.x(i - 1), ay = p.y(i) - p.y(i - 1), bx = p.x(i + 1) - p.x(i), by = p.y(i + 1) - p.y(i);
            // (three-point derivative: the unit steps, each weighted by the other's length, because the steps are not equal)
            double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
            if (la < 1e-12 || lb < 1e-12) { ++v.skipped; continue; }
            double tx = ax / la * lb + bx / lb * la, ty = ay / la * lb + by / lb * la, tn = std::hypot(tx, ty);
            // direction of the family through this point, from its equation (c is found at the point)
            Local at = p.at.size() == n ? p.at[i] : Local{};
            double fx, fy;
            if (!fa.locate(x, y, at) || !fa.familyDirection(x, y, at, fx, fy) || tn < 1e-12 || ax * bx + ay * by < kMinBend * la * lb || !smoothHere(fa, p, i, at, fx, fy)) {
                ++v.skipped;
                continue;
            }
            // the sine of the difference from the wanted direction, not the product of the slopes: a product is unstable
            // near vertical and undefined at it
            double wx, wy;
            fa.turn(fx, fy, wx, wy);
            worst = std::max(worst, std::fabs(wx * ty - wy * tx) / tn);
            ++v.samples;
        }
    }
    v.maxDeviation = worst;
    v.holds = v.samples > 0 && worst < kTolerance;
    v.note = v.samples == 0 ? "No point of the drawn trajectories could be measured, so nothing could be confirmed."
                            : "Measured, not proved: the trajectory direction comes from the drawn points, so a small step-size error is included.";
}

}  // namespace

Verification verifyBySubstitution(const Family& fa, const ClosedForm& cf, const std::vector<Polyline>& traj,
                                  const Box& view) {
    Verification v;
    if (!fa.parametric && (fa.trajVertical || fa.trajHorizontal)) {
        v.method = "axes";
        v.against = "the direction of the lines";
        v.holds = true;
        if (fa.polar)
            v.note = fa.trajVertical ? "The family is circles around the origin and the trajectories are rays from it. A ray meets every circle around its start at a right angle."
                                     : "The family is rays from the origin and the trajectories are circles around it. A ray meets every circle around its start at a right angle.";
        else
            v.note = fa.trajVertical
                     ? "The family is horizontal (slope 0) and the trajectories are vertical (slope undefined), so there is no product to compute. A horizontal and a vertical line are perpendicular."
                     : "The family is vertical (slope undefined) and the trajectories are horizontal (slope 0), so there is no product to compute. A vertical and a horizontal line are perpendicular.";
        return v;
    }
    // Against the closed form G(x, y) = k, whose slope is -Gx/Gy. Without one there is nothing to prove: the slope
    // of the trajectories' equation is built from m by definition, so the test would pass whatever the curves do.
    if (!fa.parametric && fa.slope && cf.found && cf.G) try {
        const Ptr& m = fa.slope;
        Ptr mt = Simplifier::simplify(neg(div(Differentiator::partial(cf.G, X), Differentiator::partial(cf.G, Y))));
        Ptr r = var(Y, fa.yn), result;
        const std::string ms = m->str(), ts = mt->str(), mx = m->tex(), tx = mt->tex();
        double wanted = -1;
        if (fa.rightAngle()) {
            result = mul(m, mt);
            if (fa.polar) result = div(result, pow(r, num(2)));
        } else {
            wanted = tanDegrees(fa.angle);
            result = fa.polar ? div(mul(r, sub(m, mt)), add(pow(r, num(2)), mul(m, mt))) : div(sub(mt, m), add(num(1), mul(m, mt)));
        }
        result = Simplifier::simplify(result);
        if (isNum(result) && std::fabs(static_cast<const Num&>(*result).value - wanted) < 1e-9 * (1 + std::fabs(wanted))) {
            v.method = "symbolic";
            v.against = "the closed form";
            v.holds = true;
            v.familySlope = ms; v.familySlopeTex = mx;
            v.trajectorySlope = ts; v.trajectorySlopeTex = tx;
            v.product = result->str();
            v.productTex = result->tex();
            const std::string both = "\\left(" + mx + "\\right)\\left(" + tx + "\\right)", plain = "(" + ms + ")·(" + ts + ")";
            std::string text;
            if (fa.rightAngle() && !fa.polar) { v.equationTex = both + " = " + v.productTex; text = plain + " = " + v.product; }
            else if (fa.rightAngle()) { v.equationTex = "\\frac{1}{r^{2}}" + both + " = " + v.productTex; text = "(1/r^2)·" + plain + " = " + v.product; }
            else if (fa.polar) {
                v.equationTex = "\\tan\\alpha = \\frac{r\\left(m_1 - m_2\\right)}{r^{2} + m_1 m_2} = " + v.productTex + ", \\quad m_1 = " + mx + ", \\; m_2 = " + tx;
                text = "tan α = r(m1 − m2)/(r^2 + m1·m2) = " + v.product;
            } else {
                v.equationTex = "\\tan\\alpha = \\frac{m_2 - m_1}{1 + m_1 m_2} = " + v.productTex + ", \\quad m_1 = " + mx + ", \\; m_2 = " + tx;
                text = "tan α = (m2 − m1)/(1 + m1·m2) = " + v.product;
            }
            v.equation = text;
            v.say = plainEnglish(text);
            v.note = "Exact: the two slopes were put together and simplified to " + v.product + " with no sample points.";
            return v;
        }
    } catch (const InputError&) { /* too large to simplify: measure instead */ }
    numeric(fa, traj, view, v);
    return v;
}

}  // namespace ot
