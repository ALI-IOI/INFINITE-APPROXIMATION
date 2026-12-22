// Verifier.cpp
#include "Verifier.h"

#include <algorithm>
#include <cmath>

#include "Differentiator.h"
#include "Reading.h"
#include "Simplifier.h"

namespace ot {

using namespace E;

namespace {

constexpr double kTolerance = 0.02;  // accepted |cos(angle)| in the numeric check: within about 1.1 degrees of a right angle
constexpr double kMinBend = 0.995;   // where the drawn curve turns by more than about 5.7 degrees at one point it has no single direction
constexpr int kPerTrajectory = 24;
constexpr int kMaxSamples = 240;

// Tries the exact check: simplify(m_family * m_trajectory) must be the number -1.
bool symbolic(const Ptr& mFamily, const Ptr& mTraj, Ptr& product) {
    product = Simplifier::simplify(mul(mFamily, mTraj));
    return isNum(product, -1);
}

// False where the family itself has a corner (for example y = |x| + c at x = 0): there is no tangent to measure against.
bool smoothHere(const FamilyAnalyzer& fa, const Polyline& p, size_t i, double c, double fx, double fy) {
    for (size_t j : {i - 1, i + 1}) {
        double cj = c, gx, gy;
        if (!fa.solveC(p.x(j), p.y(j), cj) || !fa.familyDirection(p.x(j), p.y(j), cj, gx, gy)) return false;
        if (std::fabs(gx * fx + gy * fy) < kMinBend) return false;
    }
    return true;
}

void numeric(const FamilyAnalyzer& fa, const std::vector<Polyline>& traj, const Box& view, Verification& v) {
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
            // direction of the family through this point, from F (c is found at the point)
            double c = p.cs.size() == n ? p.cs[i] : 0;
            double fx, fy;
            if (!fa.solveC(x, y, c) || !fa.familyDirection(x, y, c, fx, fy) || tn < 1e-12 || ax * bx + ay * by < kMinBend * la * lb || !smoothHere(fa, p, i, c, fx, fy)) {
                ++v.skipped;
                continue;
            }
            // the cosine of the angle, not the product of the slopes: a product is unstable near vertical and undefined at it
            worst = std::max(worst, std::fabs(fx * tx + fy * ty) / tn);
            ++v.samples;
        }
    }
    v.maxDeviation = worst;
    v.holds = v.samples > 0 && worst < kTolerance;
    v.note = v.samples == 0 ? "No point of the drawn trajectories could be measured, so nothing could be confirmed."
                            : "Measured, not proved: the trajectory direction comes from the drawn points, so a small step-size error is included.";
}

}  // namespace

Verification verifyBySubstitution(const FamilyAnalyzer& fa, const ClosedForm& cf, const std::vector<Polyline>& traj,
                                  const Box& view) {
    Verification v;
    if (fa.horizontalFamily || fa.verticalFamily) {
        v.method = "axes";
        v.against = "the direction of the lines";
        v.holds = true;
        v.note = fa.horizontalFamily
                     ? "The family is horizontal (slope 0) and the trajectories are vertical (slope undefined), so there is no product to compute. A horizontal and a vertical line are perpendicular."
                     : "The family is vertical (slope undefined) and the trajectories are horizontal (slope 0), so there is no product to compute. A vertical and a horizontal line are perpendicular.";
        return v;
    }
    if (fa.linearInC && fa.slope) {
        v.familySlope = fa.slope->str();
        v.familySlopeTex = fa.slope->tex();
        Ptr product;
        // Against the closed form G(x, y) = k, whose slope is -Gx/Gy. Without one there is nothing to prove: the slope
        // of the orthogonal equation is -1/m by definition, so m times it is -1 whatever the curves do.
        if (cf.found && cf.G) {
            Ptr mt = Simplifier::simplify(neg(div(Differentiator::partial(cf.G, X), Differentiator::partial(cf.G, Y))));
            if (symbolic(fa.slope, mt, product)) {
                v.method = "symbolic";
                v.against = "the closed form";
                v.trajectorySlope = mt->str();
                v.trajectorySlopeTex = mt->tex();
            }
        }
        if (!v.method.empty()) {
            v.holds = true;
            v.product = product->str();
            v.productTex = product->tex();
            v.equationTex = "\\left(" + v.familySlopeTex + "\\right)\\left(" + v.trajectorySlopeTex + "\\right) = " + v.productTex;
            v.say = plainEnglish("(" + v.familySlope + ")·(" + v.trajectorySlope + ") = " + v.product);
            v.note = "Exact: the two slopes were multiplied and simplified to " + v.product + " with no sample points.";
            return v;
        }
        v.familySlope.clear();
        v.familySlopeTex.clear();
    }
    numeric(fa, traj, view, v);
    return v;
}

}  // namespace ot
