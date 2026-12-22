// FamilyAnalyzer.h - the mathematics of a one-parameter family given by an equation.
//
// Input : the parsed equation, e.g.  y = c x^2   or   x^2 + y^2 = c   (PolarFamily: r = c(1 + cos t))
// Output: (1) F(x, y, c) = 0 form,
//         (2) the differential equation of the family   dy/dx = m(x, y)
//             obtained by differentiating and ELIMINATING c,
//         (3) the equation of the trajectories          dy/dx = -1 / m(x, y)   (for a crossing angle of 90 degrees),
//         (4) numeric helpers used for drawing (direction fields).
// In a PolarFamily the angle θ takes the place of x and the radius r the place of y.
#pragma once
#include <string>
#include <vector>

#include "Expr.h"
#include "Family.h"
#include "Parser.h"

namespace ot {

class FamilyAnalyzer : public Family {
public:
    // Throws InputError if the equation is not a usable family of curves.
    FamilyAnalyzer(const Equation& eq, bool isExplicit, char paramName, double angle = 90);

    Ptr F, Fx, Fy, Fc;        // F(x,y,c) and its partial derivatives
    Ptr cExpr;                // c = cExpr(x, y)            (only if linearInC)
    Ptr slopeWithC;           // dy/dx, still containing c
    bool horizontalFamily = false;  // Fx = 0 everywhere: curves are lines y = const
    bool verticalFamily = false;    // Fy = 0 everywhere: curves are lines x = const

    bool locate(double x, double y, Local& s) const override;
    std::vector<Local> members(double x, double y) const override;
    bool normal(double x, double y, const Local& s, double& gx, double& gy) const override;
    double changeWithC(double x, double y, const Local& s) const override;
    void member(double c, const Box& area, std::vector<Polyline>& out) const override;
    double value(double x, double y, double c) const override { return F->eval(Env(x, y, c)); }
    double valueC(double x, double y, double c) const override { return Fc->eval(Env(x, y, c)); }

protected:
    FamilyAnalyzer(const Equation& eq, bool isExplicit, char paramName, double angle, bool isPolar);
    // c of the member with F(u, v, c) = 0; c is the starting guess and receives the answer.
    bool solveC(double u, double v, double& c) const;
    // Every root c that a scan of F(u, v, c) finds.
    std::vector<double> allC(double u, double v) const;
    bool isExplicit_;
    Ptr explicitRhs_;
    Ptr cleared_;   // F times the denominators that contain c (null when F is linear in c)

private:
    void setUp(const Equation& eq);
    void deriveSymbolically(const Equation& eq);
    void buildTrajectoryEquation();
};

// r = f(θ, c) or F(θ, r, c) = 0. θ runs over [tMin, tMax]; when the equation does not repeat after a full turn
// (a spiral), the trajectories are followed only while θ stays in that range.
class PolarFamily : public FamilyAnalyzer {
public:
    PolarFamily(const Equation& eq, char paramName, double angle, double tMin, double tMax);

    bool locate(double x, double y, Local& s) const override;
    std::vector<Local> members(double x, double y) const override;
    bool normal(double x, double y, const Local& s, double& gx, double& gy) const override;
    double changeWithC(double x, double y, const Local& s) const override;
    void member(double c, const Box& area, std::vector<Polyline>& out) const override;
    bool tracked() const override { return true; }
    Box sampleBox(const Box& view) const override;
    double value(double x, double y, double c) const override;
    double valueC(double x, double y, double c) const override;

private:
    double t0_, t1_;
    bool periodic_ = true;
    // θ and r of a point. Without a known θ: the first turn of the range, r > 0. Otherwise the θ nearest to t,
    // where half a turn more means a negative r.
    bool polarOf(double x, double y, double t, double& theta, double& r) const;
};

}  // namespace ot
