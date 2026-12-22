// Contour.h - level curves f(x, y) = 0 by marching squares.
#pragma once
#include <functional>
#include <vector>

#include "Types.h"

namespace ot {

// Appends the pieces of f(x, y) = 0 inside the area, found on a cells x cells grid. Each piece gets the label c.
void contour(const std::function<double(double, double)>& f, const Box& area, int cells, double c, std::vector<Polyline>& out);

}  // namespace ot
