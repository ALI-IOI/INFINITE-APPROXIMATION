// ParametricFamily.h - families given by x = x(t, c), y = y(t, c).
//
// Every curve has its own c, and t runs along it. A trajectory is found as a relation between c and t:
// moving by (dt, dc) moves the point by (x_t dt + x_c dc, y_t dt + y_c dc), and this must make the wanted angle
// with the tangent (x_t, y_t). With E = x_t² + y_t², B = x_t x_c + y_t y_c and J = x_t y_c - y_t x_c:
//      90 degrees:  dc/dt = -E / B            angle α, T = tan α:  dc/dt = E T / (J - B T)
#pragma once
#include <string>
#include <vector>

#include "Family.h"

namespace ot {

class ParametricFamily : public Family {
public:
    // text: "x = c cos(t), y = c sin(t)" (a comma or a semicolon between the two parts).
    ParametricFamily(const std::string& text, char paramName, double angle, double tMin, double tMax);

    bool locate(double x, double y, Local& s) const override;
    bool locateOn(double x, double y, Local& s) const override;
    std::vector<Local> members(double x, double y) const override;
    bool normal(double x, double y, const Local& s, double& gx, double& gy) const override;
    double changeWithC(double x, double y, const Local& s) const override;
    void member(double c, const Box& area, std::vector<Polyline>& out) const override;
    bool anywhere() const override { return false; }
    bool tracked() const override { return true; }
    Box sampleBox(const Box&) const override { return Box{t0_ + 0.013, t1_ - 0.017, -2.9, 3.1}; }
    double value(double, double, double) const override { return NAN; }   // there is no equation in x and y
    double valueC(double, double, double) const override { return NAN; }

    // The point with these t and c.
    void point(const Local& s, double& x, double& y) const;
    double tMin() const { return t0_; }
    double tMax() const { return t1_; }

private:
    Ptr x_, y_, xt_, yt_, xc_, yc_;
    double t0_, t1_;
};

}  // namespace ot
