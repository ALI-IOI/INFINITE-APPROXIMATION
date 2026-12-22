// test_commands.cpp - native tests for the requests of the page (Request.h): polar and parametric families, any crossing
// angle, a clicked point, the slope field, the method race, envelopes, practice answers, charges and coordinate systems.
#include <chrono>
#include <cmath>
#include <regex>
#include <string>
#include <vector>

#include "../src/Api.h"

using Check = void (*)(bool, const std::string&, const std::string&);

namespace {

Check check;

std::string request(std::string lines, bool bars = true) {       // "|" separates the lines, to keep the tests short
    for (char& ch : lines) if (bars && ch == '|') ch = '\n';
    return ot::answer(lines);
}
std::string text(const std::string& json, const std::string& key) {   // first string or number with this key
    std::smatch m;
    std::regex re("\"" + key + "\":(?:\"((?:[^\"\\\\]|\\\\.)*)\"|([^,}\\]]*))");
    return std::regex_search(json, m, re) ? (m[1].matched ? m[1].str() : m[2].str()) : "";
}
double number(const std::string& json, const std::string& key) {
    try { return std::stod(text(json, key)); } catch (...) { return NAN; }
}
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
std::vector<double> numbers(const std::string& json, const std::string& key) {
    std::vector<double> out;
    size_t at = json.find("\"" + key + "\":[");
    if (at == std::string::npos) return out;
    at += key.size() + 4;
    while (json[at] != ']') {
        out.push_back(std::strtod(json.c_str() + at, nullptr));
        at = json.find_first_of(",]", at);
        if (json[at] == ',') ++at;
    }
    return out;
}

// The family is solved, its answer contains `closed`, and the measured crossing angle is the wanted one.
void solved(const std::string& lines, const std::string& closed) {
    std::string j = request("do=simulate|" + lines);
    check(text(j, "ok") == "true" && has(text(j, "closedForm"), closed) && number(j, "crossings") > 0 && number(j, "maxAbsCos") < 0.05 && text(j, "holds") == "true",
          "family " + lines, "closed form " + text(j, "closedForm") + ", error " + text(j, "error") + ", off by " + text(j, "maxAbsCos"));
}
void refused(const std::string& lines, const std::string& mustContain) {
    auto t0 = std::chrono::steady_clock::now();
    std::string j = request(lines), shown = lines.size() > 90 ? lines.substr(0, 90) + "..." : lines;
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    check(text(j, "ok") == "false" && has(text(j, "error"), mustContain) && ms < 2000, "refused: " + shown, "got " + j.substr(0, 200));
}
void judged(const std::string& lines, const std::string& code) {
    std::string j = request(lines);
    check(text(j, "code") == code, "judged as " + code + ": " + lines, "got " + j.substr(0, 250));
}

const std::string P = "|type=explicit|eq=y = c x^2|c=-3 to 3";
std::string repeat(const std::string& s, int n) { std::string o; while (n-- > 0) o += s; return o; }

}  // namespace

void commandTests(Check report) {
    check = report;

    // ---- polar and parametric families, any angle ----
    solved("type=polar|eq=r = c(1+cos(t))|c=1 to 3", "r = k - k·cos(θ)");
    solved("type=polar|eq=r = c sin(t)|c=1 to 3", "r = k·cos(θ)");
    solved("type=polar|eq=r = c/(1+cos(theta))|c=1,2", "r = k/(1 - cos(θ))");
    solved("type=polar|eq=r = c e^t|c=1,2", "θ + ln(|r|) = k");
    solved("type=polar|eq=r = c|c=1,2,3", "θ = k");
    solved("type=polar|eq=r^2 = c cos(2t)|c=1 to 9", "sin(2θ)");
    solved("type=polar|eq=r = c + cos(t)|c=1,2,3", "1/r");
    solved("type=parametric|eq=x = c cos(t), y = c sin(t)|c=1 to 3", "t = k");
    solved("type=parametric|eq=x = c + cos(t), y = sin(t)|c=-3 to 3", "tan(t/2)");
    solved("type=explicit|eq=y = c x|angle=45", "ln(x^2 + y^2)");
    solved("type=implicit|eq=x^2+y^2=c|c=1,4,9|angle=30", "ln(x^2 + y^2)");
    solved("type=explicit|eq=y = c x^2|angle=60|solver=adaptive", "");
    solved("type=polar|eq=r = c(1+cos(t))|c=1 to 3|angle=45", "r = k - k·sin(θ)");

    // ---- closed forms by the added methods ----
    solved("type=implicit|eq=x^2+y^2=2c x", "x^2 + y^2 = ky");
    solved("type=explicit|eq=y=x/(1+c x)", "x^3 + y^3 = k");
    solved("type=implicit|eq=y^2=x^3/(2c-x)|c=1,2,3", "k(");
    solved("type=implicit|eq=x^2-y^2=c x", "3x^2y + y^3 = k");
    solved("type=explicit|eq=y = x + c e^(-x)", "e^y");
    solved("type=implicit|eq=e^x cos(y) = c", "sin(y)");
    solved("type=implicit|eq=x+c y^2 = 1", "4x - 2x^2 - y^2 = k");
    {
        std::string j = request("do=simulate|type=implicit|eq=x^3+y^3=3c x y|c=1,2");
        check(text(j, "ok") == "true" && text(j, "closedForm").empty() && has(j, "\"method\":\"Bernoulli in y\"") && has(j, "No closed form found"),
              "no closed form: every method says where it stopped", j.substr(0, 200));
        j = request("do=simulate|type=implicit|eq=y^2 = 4c(x+c)|c=-2,-1,1,2");
        check(has(j, "\"name\":\"Confocal parabolas\""), "confocal parabolas are recognised as self-orthogonal", "");
        j = request("do=simulate|type=implicit|eq=x^2/c + y^2/(c-4) = 1|c=1,3,5,7,9");
        check(has(j, "confocal ellipses and hyperbolas") && has(j, "(2, 0)"), "confocal conics are recognised with their foci", "");
        j = request("do=simulate|type=implicit|eq=y^2=1/(x-c)|c=-2,-1,0,1,2");
        check(number(j, "crossings") > 20 && number(j, "maxAbsCos") < 0.05, "the asymptotes of y^2 = 1/(x - c) are not drawn as curves", text(j, "crossings") + " " + text(j, "maxAbsCos"));
        j = request("do=simulate" + P);
        check(!has(j, "selfOrthogonal"), "y = c x^2 is not called self-orthogonal", "");
        std::smatch m;
        double e = std::regex_search(j, m, std::regex("\"errorEstimate\":\\{\"method\":\"rk4\",\"estimate\":([^,]*)")) ? std::stod(m[1]) : NAN;
        check(e > 0 && e < 1e-3, "the RK4 error estimate is small and not zero", std::to_string(e));
    }

    // ---- a clicked point ----
    {
        std::string j = request("do=through" + P + "|x=1|y=2");
        check(std::fabs(number(j, "c") - 2) < 1e-9 && std::fabs(number(j, "k") - 9) < 1e-9 && std::fabs(number(j, "angle") - 90) < 0.01,
              "through (1, 2): c = 2, k = 9, right angle", j.substr(0, 120));
        j = request("do=through" + P + "|angle=45|x=1|y=2");
        check(std::fabs(number(j, "angle") - 45) < 0.01, "through (1, 2) at 45 degrees", text(j, "angle"));
        j = request("do=through|type=polar|eq=r = c(1+cos(t))|c=1 to 3|x=0|y=2");
        check(std::fabs(number(j, "c") - 2) < 1e-6 && std::fabs(number(j, "k") - 2) < 1e-6, "through (0, 2) on a cardioid", j.substr(0, 160));
        refused("do=through" + P + "|x=0|y=0", "singular");
        refused("do=through" + P + "|x=abc|y=1", "must be a number");
        j = request("do=member" + P + "|value=1.5");
        check(text(j, "ok") == "true" && number(j, "c") == 1.5, "one member of the family", "");
        refused("do=member" + P + "|value=1e400", "too large");
    }
    // ---- slope field: every pair of marks is perpendicular, isoclines have the slope they say ----
    {
        std::string j = request("do=field" + P);
        std::vector<double> m = numbers(j, "marks");
        double worst = 0, slope = 0;
        for (size_t i = 0; i + 5 < m.size(); i += 6) {
            worst = std::max(worst, std::fabs(m[i + 2] * m[i + 4] + m[i + 3] * m[i + 5]));
            slope = std::max(slope, std::fabs(m[i + 3] * m[i] - m[i + 2] * 2 * m[i + 1]));   // dy/dx = 2y/x
        }
        check(m.size() > 1000 && worst < 1e-5 && slope < 1e-3, "slope field of y = c x^2 is 2y/x with perpendicular marks", std::to_string(slope));
        size_t at = j.find("\"slope\":\"1\",");
        std::vector<double> line = at == std::string::npos ? std::vector<double>() : numbers(j.substr(at), "pts");
        double off = 0;
        for (size_t i = 0; i + 1 < line.size(); i += 2) if (std::fabs(line[i]) > 0.3) off = std::max(off, std::fabs(line[i + 1] - line[i] / 2));
        check(line.size() > 20 && off < 0.02, "the isocline of slope 1 is y = x/2", std::to_string(off));
        refused("do=field" + P + "|across=1000", "whole number");
    }
    // ---- method race ----
    {
        std::string j = request("do=race" + P + "|x=1|y=2|h=0.1|steps=12");
        std::vector<double> order;
        std::regex re("\"measuredOrder\":([^,]*)");
        for (std::sregex_iterator it(j.begin(), j.end(), re), end; it != end; ++it) order.push_back(std::strtod((*it)[1].str().c_str(), nullptr));
        check(order.size() == 3 && std::fabs(order[0] - 1) < 0.3 && std::fabs(order[1] - 2) < 0.4 && std::fabs(order[2] - 4) < 0.7, "measured orders are near 1, 2 and 4",
              order.size() == 3 ? std::to_string(order[0]) + " " + std::to_string(order[1]) + " " + std::to_string(order[2]) : "missing");
        refused("do=race" + P + "|x=1|y=2|h=0", "Step length");
        refused("do=race" + P + "|x=0|y=0", "No trajectory starts");
        refused("do=race" + P + "|x=1|y=2|steps=100000", "whole number");
    }
    // ---- |x| ----
    {
        auto same = [&](const std::string& bars, const std::string& plain) {
            auto run = [&](const std::string& eq) { std::string j = request("do=simulate\ntype=implicit\nc=1, 2, 3\neq=" + eq, false); return j.substr(0, j.rfind("\"ms\"")); };
            std::string a = run(bars), b = run(plain);
            check(text(a, "ok") == "true" && a == b, "bars: " + bars + " is " + plain, a.substr(0, 200));
        };
        same("y = c|x|", "y = c abs(x)");
        same("|x||y| = c", "abs(x)abs(y) = c");
        same("|x| + 2|y| = c", "abs(x) + 2abs(y) = c");
        same("|x|y = c", "abs(x)y = c");
        same("||x| - |y|| = c", "abs(abs(x) - abs(y)) = c");
        same("|x| - y|x| = c", "abs(x) - y abs(x) = c");
        same("|-x|^2 + y = c", "abs(-x)^2 + y = c");
        same("ln|y| + ln(|x|) = c", "ln(abs(y)) + ln(abs(x)) = c");
        same("|(x + |y|)y| = c", "abs((x + abs(y))y) = c");
        auto wrong = [&](const std::string& eq, const std::string& part) {
            std::string a = request("do=simulate\ntype=implicit\nc=1, 2, 3\neq=" + eq, false);
            check(text(a, "ok") == "false" && has(text(a, "error"), part), "bars refused: " + eq, a.substr(0, 200));
        };
        for (const char* eq : {"|x + y = c", "x| + y = c", "|| + x y = c", "|x + y = c|", "(|x)| + y = c", "|x +| y = c", "|x| + |y = c"}) wrong(eq, "Unbalanced bars");
        wrong("|x|y|x| = c", "can be read in two ways");
        wrong(std::string(290, '|') + "x = c", "Unbalanced bars");
    }
    // ---- envelopes ----
    {
        std::string j = request("do=envelope|type=explicit|eq=y=c x - c^2|c=-3 to 3");
        check(text(j, "equation") == "x^2 - 4y = 0" && number(j, "worstAngle") < 0.01, "envelope of y = cx - c^2", j.substr(0, 150));
        j = request("do=envelope|type=implicit|eq=(x-c)^2+y^2=1|c=-3 to 3");
        check(text(j, "found") == "true" && has(text(j, "equation"), "y^2"), "envelope of moving circles", text(j, "equation"));
        j = request("do=envelope|type=implicit|eq=x/c+y/(4-c)=1|c=0.5 to 3.5");
        std::vector<double> p = numbers(j, "pts");
        double off = 0;
        for (size_t i = 0; i + 1 < p.size(); i += 2) off = std::max(off, std::fabs(std::sqrt(std::fabs(p[i])) + std::sqrt(std::fabs(p[i + 1])) - 2));
        check(p.size() > 20 && off < 1e-4, "envelope of x/c + y/(4-c) = 1 is sqrt(x) + sqrt(y) = 2", std::to_string(off));
        check(text(request("do=envelope" + P), "found") == "false", "a family linear in c has no envelope", "");
        check(text(request("do=envelope|type=implicit|eq=y^2=(x-c)^3|c=-3 to 3"), "found") == "false", "a line of cusps is not called an envelope", "");
        // the largest |F(x, y)| over all points of all curves, or 1e9 when nothing was found
        auto farthest = [](const std::string& json, double (*F)(double, double)) {
            double far = has(json, "\"pts\":[") ? 0 : 1e9;
            for (size_t from = json.find("\"pts\":["); from != std::string::npos; from = json.find("\"pts\":[", from + 1)) {
                std::vector<double> q = numbers(json.substr(from), "pts");
                for (size_t i = 0; i + 1 < q.size(); i += 2) far = std::max(far, std::fabs(F(q[i], q[i + 1])));
            }
            return far;
        };
        auto lies = [&](const std::string& lines, double (*F)(double, double), const std::string& name) {
            std::string e = request("do=envelope|" + lines);
            double far = farthest(e, F);
            check(far < 1e-4 && number(e, "points") > 20, "envelope: " + name, std::to_string(far) + " " + e.substr(0, 200));
        };
        lies("type=explicit|eq=y = c^3 - 3c x|c=-3 to 3", [](double x, double y) { return y * y - 4 * x * x * x; }, "y = c^3 - 3cx has the cusp curve y^2 = 4x^3");
        lies("type=explicit|eq=y = c x - 2c - c^3|c=-3 to 3", [](double x, double y) { return 27 * y * y - 4 * std::pow(x - 2, 3); }, "y = cx - 2c - c^3 has 27y^2 = 4(x - 2)^3");
        lies("type=implicit|eq=(y-c)^2 = (x-c)^3|c=-3 to 3", [](double x, double y) { return y - x + 4.0 / 27; }, "(y-c)^2 = (x-c)^3 has y = x - 4/27 and not the cusps y = x");
        lies("type=implicit|eq=(y-c)^2 = x(x-1)^2|c=-3 to 3", [](double x, double) { return x; }, "(y-c)^2 = x(x-1)^2 has x = 0 and not the double points x = 1");
        lies("type=explicit|eq=y = (x-c)^3|c=-3 to 3", [](double, double y) { return y; }, "y = (x-c)^3 has y = 0, where dF/dc only touches 0");
        lies("type=parametric|eq=x = t, y = (t-c)^3|c=-3 to 3", [](double, double y) { return y; }, "the same family in parametric form");
        lies("type=explicit|eq=y = exp((x-c)^3)|c=-3 to 3", [](double, double y) { return y - 1; }, "y = exp((x-c)^3) has y = 1 and not the asymptote y = 0");
        check(text(request("do=envelope|type=implicit|eq=(y-c)^2 = x^3|c=-3 to 3"), "found") == "false", "the cusps of (y-c)^2 = x^3 are not an envelope", "");
        check(text(request("do=envelope|type=parametric|eq=x = t^2, y = c + t^3|c=-3 to 3"), "found") == "false", "the same cusps in parametric form", "");
        check(text(request("do=envelope|type=implicit|eq=(y-c)^2 = x(x-1)^2|c=-3 to 3"), "equation") == "x = 0", "the factor (x-1)^2 of the discriminant is left out", "");
        j = request("do=envelope|type=explicit|eq=y = c x - (1 + c^2) x^2/4|c=-8 to 8");
        check(text(j, "equation") == "4 - 4y - x^2 = 0" && has(j, "x = 0 is not part of the envelope"), "throws: the factor x of the discriminant is left out", text(j, "equation"));
        check(has(text(request("do=envelope|type=explicit|eq=y = c^2 x^2|c=-3 to 3"), "why"), "This method found no curve"), "no envelope found is said as what it is", "");
    }
    // ---- practice ----
    judged("do=answer" + P + "|answer=x^2/2 + y^2 = a", "right");
    judged("do=answer" + P + "|answer=y^2 = k - x^2/2", "right");
    judged("do=answer" + P + "|answer=(x^2+2y^2-k)*(y-k*x^2)=0", "extra");
    judged("do=answer" + P + "|answer=(x^2+2y^2-k)*(x^2+2y^2-2k)=0", "right");
    judged("do=answer|type=explicit|eq=y = c x|c=-3 to 3|answer=(x^2+y^2-k)*(y-k)=0", "extra");
    judged("do=answer|type=implicit|eq=(y-c)^2 = x^2|c=-3 to 3|answer=(y-k)^2 = x^2", "right");
    check(text(request("do=answer\ntype=implicit\neq=x^2+y^2=c\nc=1 to 9\nanswer=ln(|y|) - ln(|x|) = K", false), "code") == "right", "the printed answer ln(|y|) - ln(|x|) = K can be typed", "");
    judged("do=answer" + P + "|answer=y = k x^2", "family");
    judged("do=answer" + P + "|answer=x^2 - 2y^2 = k", "minus");
    judged("do=answer" + P + "|answer=y = k/x^2", "reciprocal");
    judged("do=answer" + P + "|answer=x^2 + 2y^2 = 4", "no-constant");
    judged("do=answer" + P + "|answer=x^2 + y^2 = k", "wrong");
    judged("do=answer|type=polar|eq=r = c(1+cos(t))|c=1 to 3|answer=r = k(1-cos(theta))", "right");
    judged("do=answer|type=polar|eq=r = c(1+cos(t))|c=1 to 3|answer=r = k(1+sin(t))", "wrong");
    judged("do=slope" + P + "|slope=2y/x", "right");
    judged("do=slope" + P + "|slope=2c x", "has-c");
    judged("do=slope" + P + "|of=trajectory|slope=x/(2y)", "minus");
    judged("do=slope" + P + "|of=trajectory|slope=-2y/x", "reciprocal");
    judged("do=slope" + P + "|of=trajectory|slope=2y/x", "family");
    judged("do=slope" + P + "|of=trajectory|slope=-x/(2y)", "right");
    judged("do=slope|type=polar|eq=r = c(1+cos(t))|c=1 to 3|slope=-r sin(t)/(1+cos(t))", "right");
    refused("do=answer" + P, "Type your answer");
    refused("do=answer" + P + "|answer=x^2 + 2y^2", "= sign");
    refused("do=answer" + P + "|answer=k = 1/0", "Division by zero");
    refused("do=answer" + P + "|answer=" + repeat("x+", 400) + "k=1", "too long");
    refused("do=slope" + P + "|slope=" + repeat("(", 140) + "x" + repeat(")", 140) + "+" , "operator");
    refused("do=slope" + P + "|slope=" + repeat("ln(", 70) + "x" + repeat(")", 70), "eep");
    for (int kind = 0; kind < 5; ++kind) {
        std::string j = request("do=mistake" + P + "|kind=" + std::to_string(kind));
        const int want[] = {3, 3, 0, 2, 4};
        check(number(j, "wrong") == want[kind] && !text(j, "why").empty(), "find the mistake, kind " + std::to_string(kind), j.substr(0, 200));
    }
    refused("do=mistake|type=explicit|eq=y = c|kind=0", "cannot be used");
    {
        std::string j = request("do=sketch" + P + "|pts=1 2;0.95 2.012;0.9 2.0236;0.85 2.0345");
        check(number(j, "mean") < 1, "a sketch along the ellipse scores under 1 degree", text(j, "mean"));
        j = request("do=sketch" + P + "|pts=1 2;1.1 2.42;1.2 2.88;1.3 3.38");
        check(number(j, "mean") > 85, "a sketch along the family scores near 90 degrees", text(j, "mean"));
        refused("do=sketch" + P + "|pts=1 2", "too short");
        refused("do=sketch" + P + "|pts=hello", "could not be read");
        refused("do=sketch" + P + "|pts=" + repeat("1 2;", 500), "too many points");
    }
    // ---- charges and coordinate systems ----
    {
        std::string j = request("do=charges|charges=1,-1,0;1,1,0");
        std::vector<double> n = numbers(j, "neutral");
        check(n.size() == 2 && std::hypot(n[0], n[1]) < 1e-6, "two equal charges have one neutral point, in the middle", std::to_string(n.size()));
        check(number(j, "measured") > 100 && number(j, "worstAngle") > 89, "equipotentials cross the field at right angles", text(j, "worstAngle"));
        check(numbers(request("do=charges|charges=1,-1,0;-1,1,0"), "neutral").empty(), "a dipole has no neutral point", "");
        refused("do=charges|charges=", "at least one");
        refused("do=charges|charges=0,1,1", "charge of 0");
        refused("do=charges|charges=1,1", "q, x, y");
        refused("do=charges|charges=" + repeat("1,0.1,0.1;", 2), "same place");
        refused("do=charges|charges=1,0,0;1,1,0;1,2,0;1,3,0;1,0,1;1,1,1;1,2,1;1,3,1;1,0,2", "At most 8");
        for (const char* xy : {"x=u cos(v)|y=u sin(v)", "x=cosh(u) cos(v)|y=sinh(u) sin(v)", "x=u v|y=(v^2-u^2)/2"})
            check(text(request(std::string("do=pair|") + xy), "proved") == "true", std::string("coordinates proved orthogonal: ") + xy, "");
        j = request("do=pair|x=sinh(v)/(cosh(v)-cos(u))|y=sin(u)/(cosh(v)-cos(u))");
        check(text(j, "orthogonal") == "true" && text(j, "conformal") == "true", "bipolar coordinates are orthogonal", "");
        j = request("do=pair|x=u+v|y=v");
        check(text(j, "orthogonal") == "false" && std::fabs(number(j, "worstAngle") - 45) < 1e-3, "slanted coordinates are not", text(j, "worstAngle"));
        refused("do=pair|x=1/0|y=v", "Division by zero");
        refused("do=pair|x=u|y=", "Fill in y");
        refused("do=pair|x=3|y=4", "no usable derivatives");
        refused("do=pair|x=u|y=v|umin=0|umax=1e9", "at most 1000");
    }
    // ---- requests that make no sense ----
    refused("", "Unknown request");
    refused("do=format", "Unknown request");
    refused("do=simulate", "is empty");
    refused("no equals sign", "could not be read");
    refused(repeat("a", 30) + "=1", "could not be read");
    refused("do=simulate|eq=" + repeat("x", 30000), "too long");
    { std::string many = "do=simulate"; for (int i = 0; i < 60; ++i) many += "|k" + std::to_string(i) + "=1"; refused(many, "too many fields"); }
    refused("do=simulate" + P + "|angle=0", "1 to 179");
    refused("do=simulate" + P + "|angle=1/0", "Division by zero");
    refused("do=simulate" + P + "|solver=magic", "rk4 or adaptive");
    refused("do=simulate|type=polar|eq=r = c t|trange=5 to 1", "smaller to a larger");
    refused("do=simulate|type=polar|eq=r = c t|trange=0 to 1e6", "too large");
    refused("do=simulate|type=polar|eq=r = c x", "Unknown symbol 'x'");
    refused("do=simulate|type=polar|eq=r = t c|param=r", "cannot be called 'r'");
    refused("do=simulate|type=parametric|eq=x = c cos(t)", "y = ");
    refused("do=simulate|type=parametric|eq=x = cos(t), y = sin(t)", "parameter");
    refused("do=simulate|type=spiral|eq=r = c", "must be explicit");
}
