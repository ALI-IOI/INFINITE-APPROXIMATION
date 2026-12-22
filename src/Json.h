// Json.h - a tiny JSON writer.
#pragma once
#include <string>
#include <vector>

#include "Types.h"

namespace ot {

std::string jsonString(const std::string& s);
std::string jsonNumber(double v);                       // null when not finite
std::string jsonNumbers(const std::vector<double>& v);  // [1,2,3]

// Builds {"a":1,"b":"text",...}: J().num("a", 1).str("b", "text").done()
class J {
public:
    J& raw(const std::string& key, const std::string& json) {
        out_ += (out_.size() > 1 ? "," : "") + jsonString(key) + ":" + json;
        return *this;
    }
    J& str(const std::string& key, const std::string& v) { return raw(key, jsonString(v)); }
    J& num(const std::string& key, double v) { return raw(key, jsonNumber(v)); }
    J& yes(const std::string& key, bool v) { return raw(key, v ? "true" : "false"); }
    J& nums(const std::string& key, const std::vector<double>& v) { return raw(key, jsonNumbers(v)); }
    std::string done() const { return out_ + "}"; }

private:
    std::string out_ = "{";
};

// [f(item), f(item), ...]
template <class List, class F>
std::string jsonList(const List& list, F f) {
    std::string s = "[";
    for (const auto& item : list) s += (s.size() > 1 ? "," : "") + f(item);
    return s + "]";
}

// Each step: title, plain text (math), LaTeX (tex, "" for a step that is only a sentence) and the
// plain-English reading for screen readers (say; a sentence step reads as it is written).
std::string jsonSteps(const std::vector<Step>& steps, char param);
std::string jsonCurve(const Polyline& p);  // {"c":..., "closed":..., "pts":[...]}

}  // namespace ot
