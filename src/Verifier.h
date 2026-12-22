// Verifier.h - verification by substitution.
//
// Two curves cross at a right angle exactly when their slopes multiply to -1:
//        m_family(x, y) * m_trajectory(x, y) = -1.
// The engine checks this directly, in the strongest way it can:
//   "symbolic": there is a closed form: substitute the two slopes, simplify the product, and get the number -1.
//   "numeric" : otherwise, measure the angle between the family (direction exact, from F) and the drawn
//               trajectory (direction from its points) at sample points along the trajectories and
//               report the largest |cos(angle)|, which is 0 at a right angle. A measurement, not a proof.
//   "axes"    : families of horizontal or vertical lines. A slope of 0 times an undefined slope has no
//               product, so the check is the direct statement "horizontal is perpendicular to vertical".
// Method of the check: https://mathworld.wolfram.com/OrthogonalTrajectory.html (the text here is our own).
#pragma once
#include <string>
#include <vector>

#include "FamilyAnalyzer.h"
#include "Solver.h"
#include "Types.h"

namespace ot {

struct Verification {
    std::string method;   // "symbolic", "numeric" or "axes"
    std::string against;  // what the trajectory slope was taken from (closed form or drawn curves)
    bool holds = false;
    std::string familySlope, trajectorySlope, product;                 // plain text ("" when not applicable)
    std::string familySlopeTex, trajectorySlopeTex, productTex;        // the same as LaTeX
    std::string equationTex;     // symbolic only: (m_family)(m_trajectory) = product, as LaTeX
    std::string say;             // symbolic only: the same equation in words
    int samples = 0;            // numeric only: points where the angle was measured
    int skipped = 0;             // numeric only: points left out (singular points and sharp bends)
    double maxDeviation = NAN;   // numeric only: largest |cos(angle)| between the two directions
    double tolerance = NAN;      // numeric only: the |cos(angle)| the engine accepts
    std::string note;            // one sentence for the page
};

// traj: the drawn trajectories (used for the numeric check only).
Verification verifyBySubstitution(const FamilyAnalyzer& fa, const ClosedForm& cf, const std::vector<Polyline>& traj,
                                  const Box& view);

}  // namespace ot
