// Family.h - what the solver, the tracer and the checks need to know about a one-parameter family of curves.
//
// Three kinds of family share this interface:
//   FamilyAnalyzer    y = f(x, c)  or  F(x, y, c) = 0
//   PolarFamily       r = f(θ, c)  or  F(θ, r, c) = 0
//   ParametricFamily  x = x(t, c), y = y(t, c)
//
// The trajectories cross every member at one fixed angle. 90 degrees gives the orthogonal trajectories.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "Expr.h"
#include "Types.h"
#include "Validator.h"

namespace ot {

class Family {
public:
    virtual ~Family() = default;

    // ----- symbolic results -----
    std::string paramName;
    std::vector<Step> steps;            // derivation text for the page
    bool linearInC = false;             // c can be isolated: c = cExpr
    Ptr slope;                          // dy/dx (or dr/dθ) of the family with c eliminated, or null
    Ptr ortho;                          // the trajectories' own equation d(yn)/d(xn) = ortho, or null
    bool trajVertical = false;          // the trajectories are xn = constant
    bool trajHorizontal = false;        // the trajectories are yn = constant
    bool polar = false, parametric = false;
    double angle = 90;                  // crossing angle in degrees, measured from the family counterclockwise
    std::string xn = "x", yn = "y";     // the names of the two variables of ortho

    bool rightAngle() const { return angle == 90; }

    // ----- numeric helpers (x and y are always the plane's own coordinates) -----
    // Finds the member through (x, y). s holds the starting guess and receives the answer.
    virtual bool locate(double x, double y, Local& s) const = 0;
    // The same, when t is already almost right (parametric curves only need this at a crossing).
    virtual bool locateOn(double, double, Local&) const { return true; }
    // Every member through (x, y) that a scan can find.
    virtual std::vector<Local> members(double x, double y) const = 0;
    // A vector perpendicular to the member s at (x, y).
    virtual bool normal(double x, double y, const Local& s, double& gx, double& gy) const = 0;
    // How fast the equation changes when c changes: 0 where all members meet.
    virtual double changeWithC(double x, double y, const Local& s) const = 0;
    // Adds the pieces of the member c inside the area.
    virtual void member(double c, const Box& area, std::vector<Polyline>& out) const = 0;
    // True when a point alone is enough to find its member (no starting guess needed).
    virtual bool anywhere() const { return linearInC; }
    // True when c and t have to be carried along a trajectory.
    virtual bool tracked() const { return !linearInC; }
    // Where the two variables of ortho are sampled when a closed form is checked.
    virtual Box sampleBox(const Box& view) const { return view; }
    // The equation as a function on the plane: 0 on the member c.
    virtual double value(double x, double y, double c) const = 0;
    virtual double valueC(double x, double y, double c) const = 0;  // its derivative with respect to c

    double steepness(double x, double y, const Local& s) const;
    // Unit tangent of the member s at (x, y).
    bool familyDirection(double x, double y, const Local& s, double& dx, double& dy) const;
    // Unit direction of the trajectory through (x, y): the tangent turned by the angle.
    bool trajectoryDirection(double x, double y, Local& s, double& dx, double& dy) const;
    void turn(double tx, double ty, double& dx, double& dy) const;

protected:
    void setAngle(double degrees);

private:
    double cos_ = 0, sin_ = 1;
};

// Builds the right kind of family from the checked settings. Throws InputError when the equation is not usable.
std::unique_ptr<Family> makeFamily(const Settings& s, const std::string& equation);

// tan(angle) as a number that prints well (exactly 1 for 45 degrees).
double tanDegrees(double degrees);

}  // namespace ot
