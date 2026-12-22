// CurveGenerator.h - turns the mathematics into points that can be drawn.
//
//  * family curves: each kind of family draws its own members (Family::member)
//  * trajectories: Tracer started from well spread seed points
//  * angle check: finds where the two families cross and measures the angle between the tangents
//    (for orthogonal trajectories cos θ should be ≈ 0).
#pragma once
#include <array>
#include <vector>

#include "Family.h"
#include "Tracer.h"
#include "Types.h"

namespace ot {

struct OrthoCheck {
    int crossings = 0;
    double maxAbsCos = 0;   // worst |sin(measured angle - wanted angle)|, which is |cos θ| for 90°
    double meanAbsCos = 0;
    int skippedSingular = 0;  // crossings at points where the slope is undefined
    int otherBranch = 0;      // crossings with a member of the family other than the one the trajectory follows
    // Every tested crossing, for the angle marks on the graph:
    // x, y and the unit tangent (ux, uy) of the family curve, four numbers each.
    std::vector<double> marks;
};

class CurveGenerator {
public:
    // view: the visible area.   area: the (bigger) area we compute in.
    CurveGenerator(const Family& fa, const Box& view, const Box& area, bool adaptive = false);

    std::vector<Polyline> family(const std::vector<double>& cValues) const;
    std::vector<Polyline> trajectories(const std::vector<Polyline>& familyCurves, int count) const;
    OrthoCheck checkOrthogonality(const std::vector<Polyline>& fam, const std::vector<Polyline>& traj) const;

    double stepSize() const { return h_; }

private:
    const Family& fa_;
    Box view_, area_;
    bool adaptive_;
    double h_;  // step length (the longest step when adaptive)

    std::vector<std::array<double, 4>> symmetries() const;
};

}  // namespace ot
