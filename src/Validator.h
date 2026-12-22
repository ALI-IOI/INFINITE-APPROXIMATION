// Validator.h - checks every input box before any drawing is done.
// Each problem throws InputError with a message that says what to fix.
#pragma once
#include <string>
#include <vector>

#include "Types.h"

namespace ot {

// The raw text of every input box, exactly as typed.
struct Inputs {
    std::string type;       // "explicit", "implicit", "polar" or "parametric"
    std::string equation;
    std::string param;      // name of the parameter, e.g. "c"
    std::string cValues;    // "-3 to 3"  or  "1, 2, 4"
    std::string nCurves;    // used with a range
    std::string xmin, xmax, ymin, ymax;
    std::string nTraj;      // number of orthogonal curves
    double aspect = 0;      // width/height of the drawing area in pixels (0 = keep the range as typed)
    std::string angle = "";      // crossing angle in degrees; empty means 90
    std::string tRange = "";     // polar and parametric: "0 to 2*pi" when empty
    std::string solver = "";     // "rk4" (when empty) or "adaptive"
};

// The same information after checking, converted to numbers.
struct Settings {
    enum Type { Explicit, Implicit, Polar, Parametric } type = Explicit;
    char param = 'c';
    std::vector<double> cValues;
    Box view{-5, 5, -5, 5};
    int nTraj = 12;
    double angle = 90;
    double tMin = 0, tMax = 2 * 3.14159265358979323846;
    bool adaptive = false;
    Box typedView{-5, 5, -5, 5};  // the range exactly as typed (before fitting to the screen)
};

class Validator {
public:
    static Settings check(const Inputs& in);
    static double number(const std::string& text, const std::string& label);
    static int wholeNumber(const std::string& text, const std::string& label, int lo, int hi);

private:
    static void requireFilled(const std::string& value, const std::string& label);
    static std::vector<double> parameterValues(const std::string& text, const std::string& countText, char param);
};

}  // namespace ot
