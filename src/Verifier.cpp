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

constexpr double kTolerance = 0.1;   // accepted |m_family * m_trajectory + 1| in the numeric check
constexpr double kMaxSlope = 5;      // steeper points are skipped: a tiny angle error becomes a large product error
constexpr int kPerTrajectory = 24;
constexpr int kMaxSamples = 240;

// Tries the exact check: simplify(m_family * m_trajectory) must be the number -1.
bool symbolic(const Ptr& mFamily, const Ptr& mTraj, Ptr& product) {
    product = Simplifier::simplify(mul(mFamily, mTraj));
    return isNum(product, -1);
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
            // slope of the trajectory, from the neighbouring points of the drawn curve
            double tx = p.x(i + 1) - p.x(i - 1), ty = p.y(i + 1) - p.y(i - 1);
            // slope of the family through this point, from F (c is found at the point)
            double c = p.cs.size() == n ? p.cs[i] : 0;
            double fx, fy;
            if (!fa.solveC(x, y, c) || !fa.familyDirection(x, y, c, fx, fy) || std::fabs(tx) < 1e-12 || std::fabs(fx) < 1e-12) {
                ++v.skipped;
                continue;
            }
            double mt = ty / tx, mf = fy / fx;
            if (std::fabs(mt) > kMaxSlope || std::fabs(mf) > kMaxSlope) { ++v.skipped; continue; }
            worst = std::max(worst, std::fabs(mf * mt + 1));
            ++v.samples;
        }
    }
    v.maxDeviation = worst;
    v.holds = v.samples > 0 && worst < kTolerance;
    v.note = v.samples == 0 ? "No sample point had slopes between 1/5 and 5, so nothing could be confirmed."
                            : "Measured, not proved: the trajectory slope comes from the drawn points, so a small step-size error is included.";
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
        // 1. against the closed form G(x, y) = k, whose slope is -Gx/Gy
        if (cf.found && cf.G) {
            Ptr mt = Simplifier::simplify(neg(div(Differentiator::partial(cf.G, X), Differentiator::partial(cf.G, Y))));
            if (symbolic(fa.slope, mt, product)) {
                v.method = "symbolic";
                v.against = "the closed form";
                v.trajectorySlope = mt->str();
                v.trajectorySlopeTex = mt->tex();
            }
        }
        // 2. against the orthogonal differential equation dy/dx = -1/m
        if (v.method.empty() && fa.ortho && symbolic(fa.slope, fa.ortho, product)) {
            v.method = "symbolic";
            v.against = "the orthogonal equation";
            v.trajectorySlope = fa.ortho->str();
            v.trajectorySlopeTex = fa.ortho->tex();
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
