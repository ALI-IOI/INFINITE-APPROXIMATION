// Api.cpp - connects all classes:
//   Validator -> Parser -> Family -> CurveGenerator / Solver -> JSON
#include "Api.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>

#include "CurveGenerator.h"
#include "Json.h"
#include "Request.h"
#include "SelfOrthogonal.h"
#include "Solver.h"
#include "Tokenizer.h"
#include "Verifier.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

namespace ot {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string jsonVerification(const Verification& v) {
    return J().str("method", v.method).str("against", v.against).yes("holds", v.holds).str("familySlope", v.familySlope)
        .str("trajectorySlope", v.trajectorySlope).str("product", v.product).str("familySlopeTex", v.familySlopeTex)
        .str("trajectorySlopeTex", v.trajectorySlopeTex).str("productTex", v.productTex).str("equation", v.equation)
        .str("equationTex", v.equationTex).str("say", v.say).num("samples", v.samples).num("skippedSamples", v.skipped)
        .num("maxDeviation", v.maxDeviation).num("tolerance", v.tolerance).str("note", v.note).done();
}
// field: the input box the problem is in ("equation"), or empty when it is not one box.
std::string errorJson(const std::string& msg, const std::string& field) {
    J j;
    j.yes("ok", false).str("error", "Invalid information: " + msg);
    if (!field.empty()) j.str("field", field);
    return j.done();
}

std::string box(const Box& b) { return jsonNumbers({b.xmin, b.xmax, b.ymin, b.ymax}); }

int pointsInside(const std::vector<Polyline>& curves, const Box& b) {
    int n = 0;
    for (const Polyline& p : curves)
        for (size_t i = 0; i < p.size(); ++i) n += b.contains(p.x(i), p.y(i));
    return n;
}

// How far the drawn trajectories may be from the true ones.
//   fixed step: the same stretch is traced again with half the step. RK4 errors shrink 16 times when the step halves,
//               so the difference times 16/15 estimates the error (Richardson's rule).
//   adaptive:   each step carries its own estimate; the largest sum along one trajectory is reported.
std::string errorEstimate(const Problem& p, const std::vector<Polyline>& traj) {
    double worst = 0, longest = 0;
    int steps = 0, refused = 0;
    const size_t stride = std::max<size_t>(1, traj.size() / 6);
    for (size_t k = 0; k < traj.size(); k += stride) {
        const Polyline& q = traj[k];
        const size_t m = q.size() / 2;
        Local s = q.at.empty() ? Local{} : q.at[m];
        double x = q.x(m), y = q.y(m), px, py;
        if (!p.family->trajectoryDirection(x, y, s, px, py)) continue;
        if (p.settings.adaptive) {
            Tracer t(*p.family, p.area, p.h, true);
            t.trace(x, y, s);
            worst = std::max(worst, t.errorSum);
            steps += t.steps; refused += t.refused;
            continue;
        }
        Tracer t(*p.family, p.area, p.h);
        double x2 = x, y2 = y, qx = px, qy = py;
        Local s2 = s;
        for (int i = 0; i < 400 && p.area.contains(x, y); ++i) {
            if (!t.step(Method::RK4, p.h, x, y, s, px, py) || !t.step(Method::RK4, p.h / 2, x2, y2, s2, qx, qy) ||
                !t.step(Method::RK4, p.h / 2, x2, y2, s2, qx, qy)) break;
            worst = std::max(worst, std::hypot(x - x2, y - y2) * 16 / 15);
            longest = std::max(longest, (i + 1) * p.h);
            ++steps;
        }
    }
    return J().str("method", p.settings.adaptive ? "adaptive" : "rk4").num("estimate", worst).num("length", longest)
        .num("steps", steps).num("refused", refused).num("h", p.h).done();
}

std::string simulateRequest(const Request& q) { return runSimulation(q.inputs()); }

}  // namespace

std::string runSimulation(const Inputs& in) {
    auto t0 = std::chrono::steady_clock::now();
    std::string field;  // set while a step works on one input box only
    try {
        // 1. Check all boxes, parse the equation, differentiate, eliminate c, build the equation of the trajectories
        Problem p(in, &field);
        const Settings& s = p.settings;
        const Family& fa = *p.family;

        // 2. Curves
        CurveGenerator gen(fa, s.view, p.area, s.adaptive);
        std::vector<Polyline> fam = gen.family(s.cValues);
        if (pointsInside(fam, s.view) == 0)
            throw InputError("No curve of the family is visible for these values of " + fa.paramName +
                             " in the chosen x and y range. Try other values (for example x^2 + y^2 = c needs c > 0) "
                             "or a larger range.");
        std::vector<Polyline> traj = gen.trajectories(fam, s.nTraj);
        if (traj.empty())
            throw InputError("No orthogonal trajectory could be drawn: the slope dy/dx is not defined at the tested "
                             "points (∂F/∂x and ∂F/∂y are both 0 or undefined). Check the equation.");

        // 3. Closed form (if possible) and the numerical checks
        ClosedForm cf = ClosedFormSolver().solve(fa, s.view);
        std::vector<Step> steps = fa.steps;
        steps.insert(steps.end(), cf.steps.begin(), cf.steps.end());
        steps.push_back({"Graph", s.adaptive ? "Trajectories traced with the Dormand–Prince method (orders 5 and 4), which chooses its own step, at most " +
                                                   jsonNumber(gen.stepSize()) + " (arc length)."
                                             : "Trajectories traced with RK4, step h = " + jsonNumber(gen.stepSize()) +
                                                   " (arc length), starting from points spread over the view."});
        OrthoCheck chk = gen.checkOrthogonality(fam, traj);
        Verification ver = verifyBySubstitution(fa, cf, traj, s.view);
        SelfOrthogonal self = findSelfOrthogonal(fa, s.view);
        const std::string error = errorEstimate(p, traj);

        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

        // 4. JSON for the page
        J check;
        check.num("crossings", chk.crossings).num("maxAbsCos", chk.maxAbsCos).num("meanAbsCos", chk.meanAbsCos)
            .num("skipped", chk.skippedSingular).num("otherBranch", chk.otherBranch)
            .num("minAngleDeg", std::acos(std::min(1.0, chk.maxAbsCos)) * 180 / kPi).nums("marks", chk.marks);
        J out;
        out.yes("ok", true).str("closedForm", cf.found ? cf.result : "").str("closedFormTex", cf.found ? cf.resultTex : "")
            .str("solvedBy", cf.method)
            .raw("steps", jsonSteps(steps, s.param)).raw("verification", jsonVerification(ver))
            .raw("family", jsonList(fam, jsonCurve)).raw("ortho", jsonList(traj, jsonCurve)).raw("check", check.done())
            .num("angle", s.angle).raw("errorEstimate", error)
            .raw("attempts", jsonList(cf.attempts, [](const Attempt& a) { return J().str("method", a.method).str("outcome", a.outcome).done(); }));
        if (self.found) out.raw("selfOrthogonal", J().str("name", self.name).str("text", self.text).num("points", self.points).done());
        out.raw("view", box(s.view)).raw("area", box(p.area)).num("ms", ms);
        return out.done();
    } catch (const InputError& e) {
        return errorJson(e.what(), field);
    } catch (const std::exception& e) {
        return errorJson(std::string("unexpected problem: ") + e.what(), "");
    }
}

std::string answer(const std::string& request) {
    static const std::map<std::string, std::string (*)(const Request&)> commands = {
        {"simulate", simulateRequest}, {"through", through}, {"member", member}, {"field", slopeField},
        {"race", race}, {"envelope", envelope}, {"answer", checkAnswer}, {"slope", checkSlope},
        {"mistake", mistake}, {"sketch", sketch}, {"charges", charges}, {"pair", pairOfFamilies}};
    try {
        Request q(request);
        auto it = commands.find(q.get("do"));
        if (it == commands.end()) throw InputError("Unknown request.");
        return it->second(q);
    } catch (const InputError& e) {
        return errorJson(e.what(), "");
    } catch (const std::exception& e) {
        return errorJson(std::string("unexpected problem: ") + e.what(), "");
    }
}

}  // namespace ot

extern "C" EXPORT const char* ask(const char* request) {
    static std::string result;  // kept alive until the next call so JavaScript can read it
    result = ot::answer(request);
    return result.c_str();
}
