// Tracer.h - follows one trajectory numerically.
//
//  * RK4 with a fixed step: the classical 4th-order Runge-Kutta method. The default.
//  * Adaptive: the Dormand-Prince pair of orders 5 and 4. The difference of the two answers estimates the error of a
//    step; the step shrinks where the estimate is large and grows where it is small.
//    (J. R. Dormand, P. J. Prince, "A family of embedded Runge-Kutta formulae", J. Comput. Appl. Math. 6 (1980) 19-26.)
//  * Euler and midpoint, for the method race.
// The variable is the arc length, so "a step of h" is a step of length h along the curve.
#pragma once
#include <vector>

#include "Family.h"
#include "Types.h"

namespace ot {

enum class Method { Euler, Midpoint, RK4 };

class Tracer {
public:
    // bounds: stop when leaving this box.   h: step length (the longest step when adaptive).
    Tracer(const Family& fa, const Box& bounds, double h, bool adaptive = false, double tolerance = 1e-8);

    // Traces the trajectory through (x0, y0) in both directions.
    Polyline trace(double x0, double y0, const Local& start) const;

    // One step of length h with the given method, moving on from the direction (px, py). False at a singular point or a corner.
    bool step(Method m, double h, double& x, double& y, Local& s, double& px, double& py) const;

    double minTurn = 0.77;  // a step may turn by at most acos(minTurn), about 40 degrees

    // Adaptive only: the sum of the estimated errors of all steps, the number of steps and of refused steps.
    mutable double errorSum = 0;
    mutable int steps = 0, refused = 0;

private:
    const Family& fa_;
    Box bounds_;
    double h_;
    bool adaptive_;
    double tol_;
    // Direction at (x, y), turned to agree with the previous direction (px, py).
    bool field(double x, double y, const Local& s, double px, double py, double& dx, double& dy) const;
    bool adaptiveStep(double& h, double& x, double& y, Local& s, double& px, double& py) const;
    bool finishStep(double nx, double ny, double& x, double& y, Local& s, double& px, double& py) const;
    void traceOneWay(double x0, double y0, Local s, double sign, Polyline& out, bool& closed) const;
};

}  // namespace ot
