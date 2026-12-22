// Json.cpp
#include "Json.h"

#include <cmath>
#include <cstdio>

#include "Reading.h"

namespace ot {

std::string jsonString(const std::string& s) {
    std::string out = "\"";
    for (char ch : s) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) { char b[8]; std::snprintf(b, 8, "\\u%04x", ch); out += b; }
                else out += ch;
        }
    }
    return out + "\"";
}

std::string jsonNumber(double v) {
    if (!std::isfinite(v)) return "null";
    char b[32];
    std::snprintf(b, sizeof b, "%.6g", v);
    return b;
}

std::string jsonNumbers(const std::vector<double>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ',';
        s += jsonNumber(v[i]);
    }
    return s + "]";
}

std::string jsonSteps(const std::vector<Step>& steps, char param) {
    return jsonList(steps, [&](const Step& st) {
        return J().str("title", st.title).str("math", st.math).str("tex", st.tex)
            .str("say", st.tex.empty() ? st.math : plainEnglish(st.math, param)).done();
    });
}

std::string jsonCurve(const Polyline& p) {
    J j;
    if (std::isfinite(p.c)) j.num("c", p.c);
    return j.yes("closed", p.closed).nums("pts", p.pts).done();
}

}  // namespace ot
