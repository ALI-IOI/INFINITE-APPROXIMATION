// Request.cpp
#include "Request.h"

#include <algorithm>

#include "Tokenizer.h"  // InputError

namespace ot {

Request::Request(const std::string& text) {
    if (text.size() > kMaxRequest) throw InputError("The request is too long (at most " + std::to_string(kMaxRequest) + " characters).");
    size_t at = 0;
    while (at < text.size()) {
        size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.empty()) continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0 || eq > 20) throw InputError("The request could not be read.");
        if (fields_.size() >= kMaxFields) throw InputError("The request has too many fields.");
        fields_[line.substr(0, eq)] = line.substr(eq + 1);
    }
}

std::string Request::get(const std::string& key, const std::string& otherwise) const {
    auto it = fields_.find(key);
    return it == fields_.end() ? otherwise : it->second;
}

double Request::number(const std::string& key, const std::string& label) const { return Validator::number(get(key), label); }

double Request::number(const std::string& key, const std::string& label, double otherwise) const {
    return get(key).empty() ? otherwise : number(key, label);
}

int Request::whole(const std::string& key, const std::string& label, int lo, int hi, int otherwise) const {
    return get(key).empty() ? otherwise : Validator::wholeNumber(get(key), label, lo, hi);
}

Inputs Request::inputs() const {
    Inputs in;
    in.type = get("type"); in.equation = get("eq"); in.param = get("param", "c"); in.cValues = get("c", "1"); in.nCurves = get("n", "7");
    in.xmin = get("xmin", "-5"); in.xmax = get("xmax", "5"); in.ymin = get("ymin", "-4"); in.ymax = get("ymax", "4");
    in.nTraj = get("traj", "12");
    in.aspect = number("aspect", "aspect", 0);
    in.angle = get("angle"); in.tRange = get("trange"); in.solver = get("solver");
    return in;
}

Problem::Problem(const Inputs& in, std::string* field) : settings(Validator::check(in)) {
    if (field) *field = "equation";
    family = makeFamily(settings, in.equation);
    if (field) field->clear();
    area = settings.view.expanded(0.5);
    h = std::min(settings.view.width(), settings.view.height()) / 250.0;
}

}  // namespace ot
