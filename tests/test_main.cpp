// test_main.cpp - native test program (g++), no browser needed.
// Every check is an assertion: it prints PASS or FAIL with the reason, and the
// program exits with 1 if any check fails. Nothing here depends on timings,
// except the hostile-input checks, which only require "well under 2 seconds".
#include <chrono>
#include <cmath>
#include <iostream>
#include <regex>
#include <string>

#include "../src/Api.h"
#include "../src/Parser.h"
#include "../src/Reading.h"

using namespace ot;

static std::string field(const std::string& json, const std::string& key) {
    std::smatch m;
    std::regex re("\"" + key + "\":(\"(?:[^\"\\\\]|\\\\.)*\"|[^,}\\]]*)");
    return std::regex_search(json, m, re) ? m[1].str() : "";
}

// Every value of a key, in order (steps repeat the keys "title", "math", "tex", "say").
static std::vector<std::string> allOf(const std::string& json, const std::string& key) {
    std::vector<std::string> out;
    std::regex re("\"" + key + "\":(\"(?:[^\"\\\\]|\\\\.)*\")");
    for (std::sregex_iterator it(json.begin(), json.end(), re), end; it != end; ++it) out.push_back((*it)[1].str());
    return out;
}
// Removes the quotes and the JSON escapes from a string value.
static std::string unescape(const std::string& s) {
    std::string out;
    bool quoted = s.size() >= 2 && s.front() == '"';
    for (size_t i = quoted ? 1 : 0; i + (quoted ? 1 : 0) < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) ++i;
        out += s[i];
    }
    return out;
}

static int failures = 0, checks = 0;

static void check(bool pass, const std::string& name, const std::string& detail = "") {
    ++checks;
    std::cout << (pass ? "PASS  " : "FAIL  ") << name;
    if (!pass && !detail.empty()) std::cout << "\n      " << detail;
    std::cout << std::endl;  // flushed, so a hang or crash still shows the checks before it
    if (!pass) ++failures;
}

static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::fmax(1.0, std::fabs(b)); }

// A valid family: the pipeline succeeds, the closed form (if given) matches, and the
// trajectories cross the family at right angles (|cos| of the crossing angle < 0.05).
static void valid(const char* name, Inputs in, const std::string& expectClosed) {
    std::string j = runSimulation(in);
    if (field(j, "ok") != "true") { check(false, name, "error: " + field(j, "error")); return; }
    std::string cf = field(j, "closedForm");
    int crossings = std::stoi(field(j, "crossings"));
    double maxCos = std::stod(field(j, "maxAbsCos"));
    bool cfOk = expectClosed.empty() || cf.find(expectClosed) != std::string::npos;
    check(cfOk && crossings > 0 && maxCos < 0.05, name,
          "closed form " + cf + ", crossings " + std::to_string(crossings) + ", max|cos| " + field(j, "maxAbsCos"));
}

static std::string errorOf(const Inputs& in) {
    std::string j = runSimulation(in);
    return field(j, "ok") == "false" ? field(j, "error") : "";
}

static void invalid(const char* name, Inputs in, const std::string& mustContain) {
    std::string err = errorOf(in);
    check(!err.empty() && err.find(mustContain) != std::string::npos, std::string("invalid: ") + name,
          "expected an error containing '" + mustContain + "', got: " + (err.empty() ? "(no error)" : err));
}

// Hostile input: must be rejected with an error, and quickly.
static void hostile(const char* name, Inputs in, const std::string& mustContain) {
    auto t0 = std::chrono::steady_clock::now();
    std::string err = errorOf(in);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    check(!err.empty() && err.find(mustContain) != std::string::npos && ms < 2000, std::string("hostile: ") + name,
          "expected an error containing '" + mustContain + "' in under 2 s, got: " +
              (err.empty() ? "(no error)" : err) + (ms >= 2000 ? " (too slow)" : ""));
}

static Inputs base(const char* type, const std::string& eq, const char* cs = "-3 to 3", const char* n = "7") {
    return Inputs{type, eq, "c", cs, n, "-5", "5", "-4", "4", "12"};
}

// Value of a constant expression typed in a number field.
static double value(const std::string& text) {
    try {
        return Parser('\0', Vars::None).parseExpression(text)->eval(Env());
    } catch (const InputError&) {
        return NAN;
    }
}

static std::string repeat(const std::string& s, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) out += s;
    return out;
}

void commandTests(void (*check)(bool, const std::string&, const std::string&));  // test_commands.cpp

int main() {
    // ---- the worked examples ----
    valid("1. y = c x^2", base("explicit", "y = c x^2"), "x^2 + 2y^2 = k");
    valid("2. x^2 + y^2 = c", base("implicit", "x^2 + y^2 = c", "1 to 16", "6"), "y = kx");
    valid("3. xy = c", base("implicit", "xy = c", "-4, -2, -1, 1, 2, 4"), "x^2 - y^2 = k");
    valid("4. y = c e^x", base("explicit", "y = c e^x", "-2 to 2", "9"), "2x + y^2 = k");
    valid("5. y = cx (lines)", base("explicit", "y = cx"), "x^2 + y^2 = k");
    valid("6a. (x-c)^2 + y^2 = c^2", base("implicit", "(x-c)^2 + y^2 = c^2", "-3, -2, -1, 1, 2, 3"), "");
    valid("6b. (x-c)^2 + y^2 = 1 (non-linear in c)", base("implicit", "(x-c)^2 + y^2 = 1", "-3 to 3", "7"), "");
    valid("7. y = c (horizontal lines)", base("explicit", "y = c"), "x = k");
    valid("8. y = sin(x) + c", base("explicit", "y = sin(x) + c"), "");
    valid("9. y^2 = 4cx (parabolas)", base("implicit", "y^2 = 4cx", "-2 to 2", "8"), "2x^2 + y^2 = k");
    valid("10. x = c (vertical lines)", base("implicit", "x = c"), "y = k");
    valid("11. y = c x^2 with scientific notation 1e0", base("explicit", "y = 1e0 c x^2"), "x^2 + 2y^2 = k");

    // ---- invalid inputs ----
    invalid("empty equation", base("explicit", ""), "is empty");
    invalid("empty c values", base("explicit", "y = cx^2", ""), "Values of c");
    invalid("missing parameter", base("explicit", "y = x^2"), "does not contain the parameter");
    invalid("unbalanced brackets", base("implicit", "(x^2 + y^2 = c"), "Unbalanced brackets");
    invalid("unbalanced brackets 2", base("explicit", "y = c(x+1))"), "Unbalanced brackets");
    invalid("two parameters", base("explicit", "y = a x + c"), "Unknown symbol 'a'");
    invalid("implicit without =", base("implicit", "x^2 + y^2 - c"), "needs an '=' sign");
    invalid("explicit with y on right", base("explicit", "y = c x y"), "must not contain y");
    invalid("parameter cancels", base("explicit", "y = x + c - c"), "cancels out");
    invalid("no x or y", base("implicit", "c = 2"), "neither x nor y");
    invalid("no visible curve", base("implicit", "x^2 + y^2 = c", "-5 to -1", "5"), "No curve of the family is visible");
    invalid("bad range", Inputs{"explicit", "y = cx^2", "c", "1 to 3", "5", "5", "-5", "-4", "4", "12"}, "'x min' must be smaller");
    invalid("bad number", Inputs{"explicit", "y = cx^2", "c", "1 to 3", "5", "abc", "5", "-4", "4", "12"}, "'x min' must be a number");
    invalid("two operators", base("explicit", "y = c*/x"), "two operators in a row");
    invalid("bad parameter name", Inputs{"explicit", "y = cx^2", "x", "1 to 3", "5", "-5", "5", "-4", "4", "12"}, "cannot be called 'x'");
    invalid("division by zero", base("explicit", "y = c/0"), "Division by zero at position 6");
    invalid("division by a zero expression", base("explicit", "y = c x/(2 - 2)"), "Division by zero");

    // ---- tokenizer: scientific notation, and e stays Euler's number elsewhere ----
    check(near(value("1e-12"), 1e-12, 1e-12), "number 1e-12 is 10^-12", "got " + std::to_string(value("1e-12")));
    check(near(value("2.5E3"), 2500, 1e-12), "number 2.5E3 is 2500");
    check(near(value("4e+2"), 400, 1e-12), "number 4e+2 is 400");
    check(near(value("3e"), 3 * std::exp(1.0), 1e-12), "3e is 3 times Euler's number");
    check(near(value("e"), std::exp(1.0), 1e-12), "e alone is Euler's number");
    {
        Ptr p = Parser('c').parseExpression("2e^x");
        check(near(p->eval(Env(1, 0, 0)), 2 * std::exp(1.0), 1e-12), "2e^x is 2 times e to the x");
    }
    check(near(value("2e-1"), 0.2, 1e-12), "2e-1 is scientific notation (0.2)");
    // Huge coefficients: the printed formula must read back as the same number (it used to be cut after 63 characters,
    // which lost the "/2" of a fraction).
    for (const char* text : {"c - 1e100.5x^2", "c - 1e100/2 x^2", "c - 1e300x^2/3", "c + 1e15.5x^2", "c - 123456789012345.5x^2", "c - 1e12x^2", "c - 99999999.5x^2"}) {
        Parser reader('c');
        Ptr first = reader.parseExpression(text);
        const std::string printed = first->str();
        const double want = first->eval(Env(1, 0, 0)), got = reader.parseExpression(printed)->eval(Env(1, 0, 0));
        check(std::fabs(got - want) <= 1e-15 * std::fabs(want) && printed.size() < 40, std::string("a huge number is printed whole: ") + text, printed);
    }
    check(texNumber(1e100 / 2) == "5\\times10^{99}", "a huge number is typeset with a power of ten", texNumber(1e100 / 2));

    // ---- hostile inputs: rejected with a clear message, quickly ----
    hostile("very long input", base("explicit", "y = c" + repeat(" + x", 200)), "too long");
    hostile("200 nested sin", base("explicit", "y = c*" + repeat("sin(", 200) + "x" + repeat(")", 200)), "too long");
    hostile("100 minus signs in a row", base("explicit", "y = c*" + repeat("-", 100) + "x"), "nested too deeply");
    hostile("58 nested sin (fits the length limit; derivative too large)",
            base("explicit", "y = c*" + repeat("sin(", 58) + "x" + repeat(")", 58)), "too large");
    hostile("tower of 3000 ^x", base("explicit", "y = c*x" + repeat("^x", 3000)), "too long");
    hostile("tower of 70 ^x", base("explicit", "y = c*x" + repeat("^x", 70)), "nested too deeply");
    hostile("tower of 20 ^x (derivative too large)", base("explicit", "y = c*x" + repeat("^x", 20)), "too large");
    hostile("20,000 nested sin", base("explicit", "y = c*" + repeat("sin(", 20000) + "x" + repeat(")", 20000)), "too long");

    // ---- output format ----
    {
        std::string j = runSimulation(base("implicit", "x^2 + y^2 = c", "1 to 16", "6"));
        std::string cf = field(j, "closedForm");
        check(cf.find("K/1") == std::string::npos && cf.find("e^K") != std::string::npos, "closed form prints e^K, not e^(K/1)",
              "got " + cf);
        size_t n = 0;
        for (size_t at = j.find("\"view\":"); at != std::string::npos; at = j.find("\"view\":", at + 1)) ++n;
        check(n == 1, "the JSON has exactly one \"view\" key", "found " + std::to_string(n));
    }

    // ---- errors in the equation say so, so the page can show them under the equation box ----
    check(field(runSimulation(base("explicit", "y = c/0")), "field") == "\"equation\"", "equation errors carry field: equation");
    check(field(runSimulation(Inputs{"explicit", "y = cx^2", "c", "1 to 3", "5", "abc", "5", "-4", "4", "12"}), "field") == "",
          "errors in other boxes carry no field");

    // ---- A1: verification by substitution (slope of the family times slope of the trajectory = -1) ----
    {
        struct Case { const char* name; Inputs in; const char* method; };
        Case cases[] = {
            {"y = c x^2", base("explicit", "y = c x^2"), "symbolic"},
            {"x^2 + y^2 = c", base("implicit", "x^2 + y^2 = c", "1 to 16", "6"), "symbolic"},
            {"xy = c", base("implicit", "xy = c", "-4, -2, -1, 1, 2, 4"), "symbolic"},
            {"y = c e^x", base("explicit", "y = c e^x", "-2 to 2", "9"), "symbolic"},
            {"y^2 = 4cx", base("implicit", "y^2 = 4cx", "-2 to 2", "8"), "symbolic"},
            {"(x-c)^2 + y^2 = 1", base("implicit", "(x-c)^2 + y^2 = 1", "-3 to 3", "7"), "numeric"},
            {"y = c (horizontal lines)", base("explicit", "y = c"), "axes"},
            {"x = c (vertical lines)", base("implicit", "x = c"), "axes"},
        };
        for (const Case& k : cases) {
            std::string j = runSimulation(k.in);
            std::string method = field(j, "method");
            check(method == std::string("\"") + k.method + "\"" && field(j, "holds") == "true",
                  std::string("verification: ") + k.name + " is " + k.method,
                  "method " + method + ", holds " + field(j, "holds"));
        }
        std::string j = runSimulation(base("explicit", "y = c x^2"));
        check(unescape(field(j, "product")) == "-1", "verification: the symbolic product of y = c x^2 is -1", "got " + field(j, "product"));
        check(field(j, "samples") == "0", "verification: a symbolic proof needs no sample points");
        std::string eqTex = unescape(field(j, "equationTex")), eqSay = unescape(allOf(j, "say").back());
        check(eqTex == "\\left(\\frac{2 y}{x}\\right)\\left(-\\frac{x}{2 y}\\right) = -1", "verification: the product is typeset as LaTeX", "got " + eqTex);
        check(eqSay.find("2 y over x") != std::string::npos && eqSay.find("equals minus 1") != std::string::npos,
              "verification: the product has a plain-English reading", "got " + eqSay);
        std::string n = runSimulation(base("implicit", "(x-c)^2 + y^2 = 1", "-3 to 3", "7"));
        double dev = std::stod(field(n, "maxDeviation"));
        check(std::stoi(field(n, "samples")) >= 10 && dev >= 0 && dev < 0.1,
              "verification: numeric check of (x-c)^2 + y^2 = 1 has samples and a small reported deviation",
              "samples " + field(n, "samples") + ", maxDeviation " + field(n, "maxDeviation"));
        check(field(n, "skippedSamples") != "", "verification: numeric check reports how many points it skipped");
        // families whose trajectories pass through steep or vertical points: the angle is right even where a slope is not usable
        for (const char* eq : {"x^2 + y^2 = 2cx", "x^2 + y^2 = 2cy", "x^3 + y^3 = 3cxy"}) {
            std::string k = runSimulation(base("implicit", eq));
            check(field(k, "holds") == "true" && std::stoi(field(k, "samples")) >= 10, std::string("verification: ") + eq + " is confirmed",
                  "holds " + field(k, "holds") + ", samples " + field(k, "samples") + ", maxDeviation " + field(k, "maxDeviation"));
        }
        // no closed form: a slope times its own -1/slope is always -1, so that must never be reported as an exact proof
        struct Open { const char* type; const char* eq; } open[] = {
            {"explicit", "y = abs(x) + c"}, {"explicit", "y = c + sin(x)"}, {"implicit", "x^2 - y^2 = c"}, {"explicit", "y = c sqrt(x)"}};
        for (const Open& o : open) {
            std::string k = runSimulation(base(o.type, o.eq));
            bool exact = field(k, "method") == "\"symbolic\"";
            check(!exact || field(k, "against") == "\"the closed form\"", std::string("verification: ") + o.eq + " is exact only against a closed form",
                  "method " + field(k, "method") + ", against " + field(k, "against"));
            check(field(k, "holds") == "true", std::string("verification: ") + o.eq + " is confirmed", "maxDeviation " + field(k, "maxDeviation"));
        }
    }

    // ---- A3: every step carries LaTeX (ASCII, balanced braces) and a plain-English reading ----
    {
        std::string j = runSimulation(base("explicit", "y = c x^2"));
        std::string stepsJson = j.substr(0, j.find("\"verification\""));  // the steps come before the verification
        std::vector<std::string> tex = allOf(stepsJson, "tex"), say = allOf(stepsJson, "say");
        check(tex.size() == say.size() && tex.size() >= 5, "steps: each step has a tex and a say field",
              "tex " + std::to_string(tex.size()) + ", say " + std::to_string(say.size()));
        check(!tex.empty() && unescape(tex[0]) == "y = c x^{2}", "steps: step 1 LaTeX is y = c x^{2}", tex.empty() ? "none" : unescape(tex[0]));
        check(tex.size() > 1 && unescape(tex[1]).find("\\frac{dy}{dx} = 2 c x") == 0, "steps: step 2 LaTeX differentiates",
              tex.size() > 1 ? unescape(tex[1]) : "none");
        bool ascii = true, balanced = true;
        for (const std::string& t : tex) {
            int depth = 0;
            for (unsigned char ch : unescape(t)) {
                if (ch > 127) ascii = false;
                if (ch == '{') ++depth;
                if (ch == '}' && --depth < 0) balanced = false;
            }
            if (depth != 0) balanced = false;
        }
        check(ascii && balanced, "steps: LaTeX is plain ASCII with balanced braces");
        check(say.size() > 1 && unescape(say[1]).find("d y by d x equals 2 c x") != std::string::npos,
              "steps: the plain-English reading spells out dy/dx = 2cx", say.size() > 1 ? unescape(say[1]) : "none");
        std::string sep = runSimulation(base("explicit", "y = c e^x", "-2 to 2", "9"));
        bool hasInt = false;
        for (const std::string& t : allOf(sep, "tex")) hasInt |= unescape(t).find("\\int") != std::string::npos;
        check(hasInt, "steps: the integration step is typeset with \\int");
        std::string roots = runSimulation(base("explicit", "y = c sqrt(x) + sin(pi x) / abs(x)", "1 to 3", "3"));
        bool tx = false;
        for (const std::string& t : allOf(roots, "tex")) {
            std::string u = unescape(t);
            tx |= u.find("\\sqrt{x}") != std::string::npos && u.find("\\pi") != std::string::npos &&
                  u.find("\\left|x\\right|") != std::string::npos;
        }
        check(tx, "steps: sqrt, pi and abs are typeset as \\sqrt, \\pi and \\left| \\right|");
    }
    check(plainEnglish("dy/dx = 2y/x") == "d y by d x equals 2 y over x", "plainEnglish: dy/dx = 2y/x", plainEnglish("dy/dx = 2y/x"));
    check(plainEnglish("x^2 + 2y^2 = k", 'c') == "x squared plus 2 y squared equals k", "plainEnglish: squares",
          plainEnglish("x^2 + 2y^2 = k", 'c'));
    check(plainEnglish("From the family: c = y/x") == "From the family: c equals y over x", "plainEnglish: prose and punctuation stay readable",
          plainEnglish("From the family: c = y/x"));
    check(plainEnglish("y = c e^x", 'c').find("c e to the power x") != std::string::npos, "plainEnglish: powers",
          plainEnglish("y = c e^x", 'c'));

    commandTests([](bool pass, const std::string& name, const std::string& detail) { check(pass, name, detail); });

    std::cout << "\n" << checks - failures << " of " << checks << " checks passed\n";
    std::cout << (failures ? std::to_string(failures) + " FAILURE(S)" : std::string("ALL TESTS PASSED")) << "\n";
    return failures ? 1 : 0;
}
