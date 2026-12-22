// Api.h - the single entry point used by the web page.
#pragma once
#include <string>

#include "Validator.h"

namespace ot {

// Runs the whole pipeline and returns the result as JSON text:
//   { "ok": true, "steps": [...], "family": [...], "ortho": [...], "check": {...} }
// or
//   { "ok": false, "error": "Invalid information: ...", "field": "equation" }
// ("field" is present only when the problem is in the equation box)
std::string runSimulation(const Inputs& in);

// Answers one request (see Request.h): "do=simulate\ntype=explicit\neq=y = c x^2\n...". Never throws.
std::string answer(const std::string& request);

}  // namespace ot

// Called from JavaScript.
extern "C" const char* ask(const char* request);
