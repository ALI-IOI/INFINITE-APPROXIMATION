// Reading.cpp
#include "Reading.h"

#include <cctype>
#include <vector>

namespace ot {

namespace {

// Replaces every occurrence of "from" with the single marker byte "to".
std::string swapIn(std::string s, const std::string& from, char to) {
    for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + 1)) s.replace(at, from.size(), 1, to);
    return s;
}

bool startsWith(const std::string& s, size_t at, const char* p) { return s.compare(at, std::char_traits<char>::length(p), p) == 0; }

}  // namespace

std::string plainEnglish(const std::string& math, char param) {
    // Fixed phrases first, so that "dy/dx" is read as one thing.
    std::string s = math;
    s = swapIn(s, "dy/dx", '\x01');
    s = swapIn(s, "dx/dy", '\x02');
    s = swapIn(s, "dr/d\xCE\xB8", '\x05');                       // dr/dθ
    s = swapIn(s, "d\xCE\xB8/dr", '\x06');                       // dθ/dr
    s = swapIn(s, "\xE2\x88\x82" "F/" "\xE2\x88\x82" "x", '\x03');  // ∂F/∂x
    s = swapIn(s, "\xE2\x88\x82" "F/" "\xE2\x88\x82" "y", '\x04');  // ∂F/∂y

    const std::string vars = std::string("xyeKkFrtuv") + param;
    std::vector<std::string> words;
    bool insideBars = false;
    for (size_t i = 0; i < s.size();) {
        unsigned char ch = static_cast<unsigned char>(s[i]);
        if (std::isspace(ch)) { ++i; continue; }
        if (ch == 1) { words.push_back("d y by d x"); ++i; continue; }
        if (ch == 2) { words.push_back("d x by d y"); ++i; continue; }
        if (ch == 5) { words.push_back("d r by d theta"); ++i; continue; }
        if (ch == 6) { words.push_back("d theta by d r"); ++i; continue; }
        if (ch == 3) { words.push_back("partial F by partial x"); ++i; continue; }
        if (ch == 4) { words.push_back("partial F by partial y"); ++i; continue; }
        if (std::isdigit(ch) || (ch == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1])))) {
            size_t j = i;
            while (j < s.size() && (std::isdigit(static_cast<unsigned char>(s[j])) || s[j] == '.')) ++j;
            words.push_back(s.substr(i, j - i));
            i = j;
            continue;
        }
        if (std::isalpha(ch)) {
            size_t j = i;
            while (j < s.size() && std::isalpha(static_cast<unsigned char>(s[j]))) ++j;
            std::string run = s.substr(i, j - i);
            i = j;
            if (run == "dx" || run == "dy") { words.push_back(std::string("d ") + run[1]); continue; }
            bool allVars = run.size() > 1;
            for (char r : run) allVars = allVars && vars.find(r) != std::string::npos;
            if (allVars) for (char r : run) words.push_back(std::string(1, r));
            else words.push_back(run);
            continue;
        }
        if (ch == '^') {
            size_t j = i + 1;
            bool two = j < s.size() && s[j] == '2' && !(j + 1 < s.size() && (std::isdigit(static_cast<unsigned char>(s[j + 1])) || s[j + 1] == '.'));
            bool three = j < s.size() && s[j] == '3' && !(j + 1 < s.size() && (std::isdigit(static_cast<unsigned char>(s[j + 1])) || s[j + 1] == '.'));
            if (two) { words.push_back("squared"); i = j + 1; }
            else if (three) { words.push_back("cubed"); i = j + 1; }
            else { words.push_back("to the power"); ++i; }
            continue;
        }
        if (startsWith(s, i, "\xE2\x87\x92")) { words.push_back("so"); i += 3; continue; }            // ⇒
        if (startsWith(s, i, "\xE2\x88\xAB")) { words.push_back("integral of"); i += 3; continue; }   // ∫
        if (startsWith(s, i, "\xE2\x88\x9A")) { words.push_back("square root of"); i += 3; continue; }  // √
        if (startsWith(s, i, "\xE2\x88\x82")) { words.push_back("partial"); i += 3; continue; }       // ∂
        if (startsWith(s, i, "\xC2\xB7")) { words.push_back("times"); i += 2; continue; }             // ·
        if (startsWith(s, i, "\xE2\x88\x92")) { words.push_back("minus"); i += 3; continue; }         // −
        if (startsWith(s, i, "\xCE\xB8")) { words.push_back("theta"); i += 2; continue; }           // θ
        if (startsWith(s, i, "\xCE\xB1")) { words.push_back("alpha"); i += 2; continue; }           // α
        if (startsWith(s, i, "\xCE\xBC")) { words.push_back("mu"); i += 2; continue; }              // μ
        if (startsWith(s, i, "\xC2\xB0")) { words.push_back("degrees"); i += 2; continue; }         // °
        if (startsWith(s, i, "\xE2\x86\x92")) { words.push_back("becomes"); i += 3; continue; }     // →
        if (startsWith(s, i, "\xC2\xB2")) { words.push_back("squared"); i += 2; continue; }         // ²
        if (startsWith(s, i, "\xC2\xB1")) { words.push_back("plus or minus"); i += 2; continue; }     // ±
        if (ch == '=') words.push_back("equals");
        else if (ch == '+') words.push_back("plus");
        else if (ch == '-') words.push_back("minus");
        else if (ch == '/') words.push_back("over");
        else if (ch == '*') words.push_back("times");
        else if (ch == '(') words.push_back("open bracket");
        else if (ch == ')') words.push_back("close bracket");
        else if (ch == '|') { words.push_back(insideBars ? "end absolute value" : "absolute value of"); insideBars = !insideBars; }
        else if (ch == ':' || ch == ',' || ch == '.' || ch == ';') {                  // punctuation joins the word before it
            if (words.empty()) words.push_back(std::string(1, static_cast<char>(ch)));
            else words.back() += static_cast<char>(ch);
        }
        else if (ch < 0x80) words.push_back(std::string(1, static_cast<char>(ch)));
        else {                                                                       // any other symbol: keep its bytes together
            size_t j = i + 1;
            while (j < s.size() && (static_cast<unsigned char>(s[j]) & 0xC0) == 0x80) ++j;
            words.push_back(s.substr(i, j - i));
            i = j;
            continue;
        }
        ++i;
    }
    std::string out;
    for (const std::string& w : words) out += (out.empty() ? "" : " ") + w;
    return out;
}

}  // namespace ot
