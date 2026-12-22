// Family.cpp
#include "Family.h"

#include <cmath>

#include "FamilyAnalyzer.h"
#include "ParametricFamily.h"
#include "Parser.h"

namespace ot {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

double tanDegrees(double degrees) {
    double t = std::tan(degrees * kPi / 180);
    return std::fabs(t - std::round(t)) < 1e-12 ? std::round(t) : t;
}

void Family::setAngle(double degrees) {
    angle = degrees;
    cos_ = degrees == 90 ? 0 : std::cos(degrees * kPi / 180);
    sin_ = degrees == 90 ? 1 : std::sin(degrees * kPi / 180);
}

double Family::steepness(double x, double y, const Local& s) const {
    double gx, gy;
    return normal(x, y, s, gx, gy) ? std::hypot(gx, gy) : NAN;
}

bool Family::familyDirection(double x, double y, const Local& s, double& dx, double& dy) const {
    double gx, gy;
    if (!normal(x, y, s, gx, gy)) return false;
    double n = std::hypot(gx, gy);
    if (!std::isfinite(n) || n < 1e-12) return false;  // singular point
    dx = gy / n;
    dy = -gx / n;
    return true;
}

void Family::turn(double tx, double ty, double& dx, double& dy) const {
    dx = tx * cos_ - ty * sin_;
    dy = tx * sin_ + ty * cos_;
}

bool Family::trajectoryDirection(double x, double y, Local& s, double& dx, double& dy) const {
    double tx, ty;
    if (!locate(x, y, s) || !familyDirection(x, y, s, tx, ty)) return false;
    turn(tx, ty, dx, dy);
    return true;
}

std::unique_ptr<Family> makeFamily(const Settings& s, const std::string& equation) {
    if (s.type == Settings::Parametric)
        return std::make_unique<ParametricFamily>(equation, s.param, s.angle, s.tMin, s.tMax);
    if (s.type == Settings::Polar)
        return std::make_unique<PolarFamily>(Parser(s.param, Vars::Polar).parseEquation(equation), s.param, s.angle, s.tMin, s.tMax);
    return std::make_unique<FamilyAnalyzer>(Parser(s.param).parseEquation(equation), s.type == Settings::Explicit, s.param, s.angle);
}

}  // namespace ot
