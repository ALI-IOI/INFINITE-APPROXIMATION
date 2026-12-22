// SelfOrthogonal.h - finds families that are their own orthogonal trajectories.
//
// In such a family the curves through a point cross at right angles, so the set of directions at every point does not
// change when it is turned by 90 degrees. The program checks this at sample points where several members meet, and then
// compares the directions with two classic families:
//   confocal parabolas: the tangent halves the angle between the axis and the line to the focus,
//   confocal ellipses and hyperbolas: the tangents halve the angles between the lines to the two foci.
#pragma once
#include <string>

#include "Family.h"
#include "Types.h"

namespace ot {

struct SelfOrthogonal {
    bool found = false;
    std::string name;   // "Confocal parabolas", ... or "" when it is not one of the known ones
    std::string text;   // one or two sentences for the page
    int points = 0;     // points where it was tested
};

SelfOrthogonal findSelfOrthogonal(const Family& fa, const Box& view);

}  // namespace ot
