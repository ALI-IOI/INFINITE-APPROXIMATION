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

using namespace ot;

static std::string field(const std::string& json, const std::string& key) {
    std::smatch m;
    std::regex re("\"" + key + "\":(\"(?:[^\"\\\\]|\\\\.)*\"|[^,}\\]]*)");
    return std::regex_search(json, m, re) ? m[1].str() : "";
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
        return Parser('\0', false).parseExpression(text)->eval(Env());
    } catch (const InputError&) {
        return NAN;
    }
}

static std::string repeat(const std::string& s, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) out += s;
    return out;
}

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

    std::cout << "\n" << checks - failures << " of " << checks << " checks passed\n";
    std::cout << (failures ? std::to_string(failures) + " FAILURE(S)" : std::string("ALL TESTS PASSED")) << "\n";
    return failures ? 1 : 0;
}
