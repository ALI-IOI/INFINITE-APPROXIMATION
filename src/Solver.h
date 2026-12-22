// Solver.h - closed-form solutions of a first-order equation dy/dx = f(x, y).
//
// Methods, in the order they are tried:
//   separable · linear (in y, then in x) · exact · homogeneous (y = v x) · Bernoulli (in y, then in x) · integrating factor
// Each one that works leaves its steps and a function G(x, y); the solutions are the level curves G = k. The answer is
// then CHECKED by differentiating it again: -Gx/Gy must equal f at the test points, otherwise it is not shown.
// Each one that does not work leaves the reason it stopped (ClosedForm::attempts).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Expr.h"
#include "Family.h"
#include "Simplifier.h"
#include "Types.h"

namespace ot {

struct Attempt {
    std::string method;   // "Separable", "Linear in y", ...
    std::string outcome;  // where it stopped, or "Solved."
};

struct ClosedForm {
    bool found = false;
    std::string method;    // the method that worked
    std::vector<Step> steps;
    std::string result;    // e.g. "x^2 + 2y^2 = k"
    std::string resultTex; // the same as LaTeX
    Ptr k;                 // the constant k of the result, written as a function of the point
    Ptr G;                 // the trajectories are the level curves G(x, y) = k (set when found, except for lines)
    std::vector<Attempt> attempts;
};

// dy/dx = f. xn and yn are the printed names of the variables; box is where f is sampled.
struct Ode {
    Ptr f;
    std::string xn = "x", yn = "y";
    Box box{-5, 5, -5, 5};
};

class ClosedFormSolver {
public:
    ClosedForm solve(const Family& fa, const Box& view) const;
    ClosedForm solve(const Ode& ode) const;
};

}  // namespace ot
