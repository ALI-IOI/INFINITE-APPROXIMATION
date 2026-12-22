// Request.h - what the page asks for: a list of "key=value" lines, for example
//     do=simulate
//     type=explicit
//     eq=y = c x^2
// A value ends at the end of its line. Everything is checked here for size, and by each command for meaning.
#pragma once
#include <map>
#include <memory>
#include <string>

#include "Family.h"
#include "Validator.h"

namespace ot {

constexpr size_t kMaxRequest = 20000;  // characters in one request (a sketch needs the most)
constexpr size_t kMaxFields = 40;

class Request {
public:
    explicit Request(const std::string& text);  // throws InputError when it is too long or malformed
    std::string get(const std::string& key, const std::string& otherwise = "") const;
    double number(const std::string& key, const std::string& label) const;
    double number(const std::string& key, const std::string& label, double otherwise) const;  // used when the field is empty
    int whole(const std::string& key, const std::string& label, int lo, int hi, int otherwise) const;
    Inputs inputs() const;

private:
    std::map<std::string, std::string> fields_;
};

// The checked settings and the family of a request.
struct Problem {
    Settings settings;
    std::unique_ptr<Family> family;
    Box area;       // twice the view, so panning shows more
    double h;       // step length
    explicit Problem(const Inputs& in, std::string* field = nullptr);  // field receives "equation" while the equation is being read
};

// Commands. Each returns JSON text and throws InputError for unusable input.
std::string through(const Request& q);       // the family curve and the trajectory through a point
std::string member(const Request& q);        // the family for one value of c
std::string slopeField(const Request& q);    // short direction marks and isoclines
std::string race(const Request& q);          // Euler, midpoint and RK4 from one point
std::string envelope(const Request& q);      // the envelope of the family
std::string checkAnswer(const Request& q);   // is this equation the family of trajectories?
std::string checkSlope(const Request& q);    // is this the slope of the family, or of the trajectories?
std::string mistake(const Request& q);       // a derivation with one wrong line
std::string sketch(const Request& q);        // how close a hand-drawn line is to a trajectory
std::string charges(const Request& q);       // field lines and equipotentials
std::string pairOfFamilies(const Request& q);  // coordinate curves x(u, v), y(u, v)

}  // namespace ot
