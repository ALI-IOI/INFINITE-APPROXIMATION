// Tokenizer.cpp - the scanner (lexical analysis).
#include "Tokenizer.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

#ifndef M_PI  // not in standard C++ (MinGW with -std=c++17 leaves them out)
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

#include "Expr.h"

namespace ot {

Tokenizer::Tokenizer(char paramName, Vars vars) : param_(paramName), vars_(vars) {}

std::string Tokenizer::normalize(const std::string& s) {
    // UTF-8 byte sequences of symbols often copied from PDFs or Word.
    struct Rep { const char* from; const char* to; };
    static const Rep reps[] = {{"\xE2\x88\x92", "-"},   // − minus sign
                               {"\xC3\x97", "*"},       // × times
                               {"\xC2\xB7", "*"},       // · middle dot
                               {"\xE2\x8B\x85", "*"},   // ⋅ dot operator
                               {"\xC2\xB2", "^2"},      // ²
                               {"\xC2\xB3", "^3"},      // ³
                               {"\xE2\x88\xA3", "|"},   // ∣ divides sign, used as a bar
                               {"\xCF\x80", "pi"},     // π
                               {"\xCE\xB8", "t"}};      // θ
    std::string out = s;
    for (const Rep& r : reps) {
        std::string from = r.from;
        size_t at;
        while ((at = out.find(from)) != std::string::npos) out.replace(at, from.size(), r.to);
    }
    return out;
}

// ----------------------------------------------------------------------
// The DFA.  One character is read at a time; the current state decides
// what the character means.
//   START    : between tokens
//   INTEGER  : inside the digits of a number   (12)
//   FRACTION : after the decimal point          (12.5)
//   EXPONENT : after e or E in a number         (1e-12, 2.5E3)
//   WORD     : inside a run of letters          (sin, cx, pi)
// A number followed by e or E is scientific notation only when digits follow
// (an optional sign in between); otherwise e is Euler's number (3e, 2e^x).
// ----------------------------------------------------------------------
std::vector<Token> Tokenizer::tokenize(const std::string& raw) const {
    if (raw.size() > kMaxInputLength)
        throw InputError("The input is too long: " + std::to_string(raw.size()) + " characters, but at most " +
                         std::to_string(kMaxInputLength) + " are allowed (the extra text starts at position " +
                         std::to_string(kMaxInputLength + 1) + ").");
    const std::string s = normalize(raw);
    enum State { START, INTEGER, FRACTION, EXPONENT, WORD };
    State state = START;
    std::vector<Token> toks;
    std::string buf;
    int bufStart = 0;

    auto flush = [&]() {  // finish the token stored in buf
        if (state == INTEGER || state == FRACTION || state == EXPONENT) {
            if (buf == ".") throw InputError("A lone '.' at position " + std::to_string(bufStart) + " is not a number.");
            double v = std::strtod(buf.c_str(), nullptr);
            if (!std::isfinite(v))
                throw InputError("The number at position " + std::to_string(bufStart) + " is too large.");
            Token t{TokType::Number, buf, v, -1, bufStart};
            toks.push_back(t);
        } else if (state == WORD) {
            splitWord(buf, bufStart, toks);
        }
        buf.clear();
        state = START;
    };

    for (size_t i = 0; i <= s.size(); ++i) {
        char ch = (i < s.size()) ? s[i] : '\0';  // '\0' marks the end of input
        int pos = static_cast<int>(i) + 1;
        bool digit = std::isdigit(static_cast<unsigned char>(ch));
        bool letter = std::isalpha(static_cast<unsigned char>(ch));

        // Transitions that continue the current token
        if (state == INTEGER && digit) { buf += ch; continue; }
        if (state == INTEGER && ch == '.') { buf += ch; state = FRACTION; continue; }
        if (state == FRACTION && digit) { buf += ch; continue; }
        if (state == FRACTION && ch == '.')
            throw InputError("The number at position " + std::to_string(bufStart) + " has two decimal points.");
        if ((state == INTEGER || state == FRACTION) && buf != "." && (ch == 'e' || ch == 'E')) {
            size_t j = i + 1;
            if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
            if (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) {
                buf.append(s, i, j - i);
                i = j - 1;
                state = EXPONENT;
                continue;
            }
        }
        if (state == EXPONENT && digit) { buf += ch; continue; }
        if (state == WORD && letter) { buf += ch; continue; }

        flush();  // any other character ends the current token
        if (ch == '\0') break;
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') continue;
        if (digit || ch == '.') { state = (ch == '.') ? FRACTION : INTEGER; buf = ch; bufStart = pos; continue; }
        if (letter) { state = WORD; buf = ch; bufStart = pos; continue; }

        Token t{TokType::Op, std::string(1, ch), 0, -1, pos};
        switch (ch) {
            case '+': case '-': case '*': case '/': case '^': break;
            case '(': case '[': case '{': t.type = TokType::LParen; break;
            case ')': case ']': case '}': t.type = TokType::RParen; break;
            case '=': t.type = TokType::Equals; break;
            case '|': t.type = TokType::Bar; break;
            default:
                throw InputError(std::string("The character '") + ch + "' at position " + std::to_string(pos) +
                                 " is not allowed. Use numbers, letters, + - * / ^ ( ) | and =.");
        }
        toks.push_back(t);
    }
    pairBars(toks);
    insertImplicitMultiplication(toks);
    return toks;
}

// |x| means abs(x). A bar looks the same at both ends, so the bars that stand between the same brackets (and on the same
// side of "=") are paired by counting: every way to call each bar an opening or a closing one is tried, step by step.
//   a bar can open  when a value can start after it,
//   a bar can close when a value ends before it.
// No way: a bar has no partner. More than one way, as in |x|y|z|: the text has two meanings, and the student is asked.
void Tokenizer::pairBars(std::vector<Token>& toks) {
    auto endsValue = [](TokType t) { return t == TokType::Number || t == TokType::Var || t == TokType::Const || t == TokType::RParen; };
    std::vector<std::vector<size_t>> level(1), groups;   // positions of the bars, for every open bracket
    for (size_t i = 0; i < toks.size(); ++i) {
        TokType t = toks[i].type;
        if (t == TokType::Bar) level.back().push_back(i);
        else if (t == TokType::LParen) level.emplace_back();
        else if ((t == TokType::RParen && level.size() > 1) || t == TokType::Equals) {
            groups.push_back(level.back());
            if (t == TokType::RParen) level.pop_back(); else level.back().clear();
        }
    }
    groups.insert(groups.end(), level.begin(), level.end());

    std::vector<bool> opens(toks.size(), false);
    for (const std::vector<size_t>& bars : groups) {
        if (bars.empty()) continue;
        const size_t n = bars.size();
        // ways[k][d][o]: ways to read the bars from k on, with d bars open, when bar k-1 was an opening one (o); 2 means "2 or more"
        std::vector<std::vector<std::array<int, 2>>> ways(n + 1, std::vector<std::array<int, 2>>(n + 2, {0, 0}));
        ways[n][0] = {1, 1};
        auto canOpen = [&](size_t k) {
            size_t i = bars[k];
            if (i + 1 >= toks.size()) return false;
            const Token& next = toks[i + 1];
            if (next.type == TokType::RParen || next.type == TokType::Equals) return false;
            if (next.type != TokType::Op) return true;
            // |-x| starts with a sign, but in |x| - y the minus belongs between two values
            return (next.text == "-" || next.text == "+") && !(i > 0 && endsValue(toks[i - 1].type));
        };
        auto canClose = [&](size_t k, bool afterOpening) {
            size_t i = bars[k];
            return i > 0 && (endsValue(toks[i - 1].type) || (toks[i - 1].type == TokType::Bar && !afterOpening));
        };
        for (size_t k = n; k-- > 0;)
            for (size_t d = 0; d <= k; ++d)
                for (int o = 0; o < 2; ++o)
                    ways[k][d][o] = std::min(2, (canOpen(k) ? ways[k + 1][d + 1][1] : 0) + (d > 0 && canClose(k, o) ? ways[k + 1][d - 1][0] : 0));
        const std::string at = std::to_string(toks[bars[0]].pos);
        if (ways[0][0][0] == 0)
            throw InputError("Unbalanced bars: the '|' signs from position " + at + " on do not form pairs with something between them. Write |x| or abs(x).");
        if (ways[0][0][0] > 1)
            throw InputError("The bars from position " + at + " on can be read in two ways. Write abs(...) in place of |...|, or put brackets inside the bars.");
        int d = 0;
        for (size_t k = 0; k < n; ++k) {
            bool open = canOpen(k) && ways[k + 1][d + 1][1] > 0;
            opens[bars[k]] = open;
            d += open ? 1 : -1;
        }
    }

    std::vector<Token> out;
    std::vector<int> brackets;   // for every open bar: how many brackets it opened (ln|x| is ln(abs(x)))
    for (size_t i = 0; i < toks.size(); ++i) {
        const int pos = toks[i].pos;
        if (toks[i].type != TokType::Bar) { out.push_back(toks[i]); continue; }
        if (opens[i]) {
            const bool afterFunction = i > 0 && toks[i - 1].type == TokType::Func;
            if (afterFunction) out.push_back(Token{TokType::LParen, "(", 0, -1, pos});
            out.push_back(Token{TokType::Func, "abs", 0, -1, pos});
            out.push_back(Token{TokType::LParen, "(", 0, -1, pos});
            brackets.push_back(afterFunction ? 2 : 1);
        } else {
            for (int n = brackets.back(); n > 0; --n) out.push_back(Token{TokType::RParen, ")", 0, -1, pos});
            brackets.pop_back();
        }
    }
    toks.swap(out);
}

// A run of letters such as "cx", "sinx" or "pi" is split into known names,
// always taking the LONGEST name that matches (so "exp" is the function exp,
// not e*x*p).
void Tokenizer::splitWord(const std::string& word, int pos, std::vector<Token>& out) const {
    size_t i = 0;
    while (i < word.size()) {
        int p = pos + static_cast<int>(i);
        bool matched = false;
        if (vars_ == Vars::Polar && word.compare(i, 5, "theta") == 0) {
            out.push_back(Token{TokType::Var, "\xCE\xB8", 0, X, p});
            i += 5;
            continue;
        }
        for (const std::string& f : knownFunctions()) {           // functions first (longest)
            if (word.compare(i, f.size(), f) == 0) {
                out.push_back(Token{TokType::Func, f, 0, -1, p});
                i += f.size();
                matched = true;
                break;
            }
        }
        if (matched) continue;
        if (word.compare(i, 2, "pi") == 0) {
            out.push_back(Token{TokType::Const, "pi", M_PI, -1, p});
            i += 2;
            continue;
        }
        char ch = word[i];
        Token t{TokType::Var, std::string(1, ch), 0, -1, p};
        const char* names = vars_ == Vars::XY ? "xy" : vars_ == Vars::Polar ? "tr" : vars_ == Vars::T ? "t" : vars_ == Vars::UV ? "uv" : "";
        const char* hit = std::strchr(names, ch);
        if (hit) {
            t.varIndex = hit == names ? X : Y;
            if (vars_ == Vars::Polar && ch == 't') t.text = "\xCE\xB8";  // shown as θ
        }
        else if (param_ != '\0' && ch == param_) t.varIndex = C;
        else if (ch == 'e') { t.type = TokType::Const; t.value = M_E; }
        else {
            std::string allowed = vars_ == Vars::XY ? "x, y" : vars_ == Vars::Polar ? "r, t (the angle)" : vars_ == Vars::T ? "t" : vars_ == Vars::UV ? "u, v" : "";
            if (param_ != '\0') allowed += std::string(", the parameter ") + param_;
            if (allowed.empty()) allowed = "numbers";
            throw InputError(std::string("Unknown symbol '") + ch + "' at position " + std::to_string(p) +
                             ". Only " + allowed + ", pi, e and functions such as sin, cos, exp, ln, sqrt are allowed." +
                             (param_ != '\0' ? " A family must have exactly one parameter." : ""));
        }
        out.push_back(t);
        ++i;
    }
}

// "2x" means 2*x, "x(y+1)" means x*(y+1), "(x+1)(x-1)" means (x+1)*(x-1).
void Tokenizer::insertImplicitMultiplication(std::vector<Token>& toks) {
    std::vector<Token> out;
    for (size_t i = 0; i < toks.size(); ++i) {
        if (i > 0) {
            TokType a = toks[i - 1].type, b = toks[i].type;
            bool leftEndsValue = a == TokType::Number || a == TokType::Var || a == TokType::Const || a == TokType::RParen;
            bool rightStartsValue = b == TokType::Number || b == TokType::Var || b == TokType::Const ||
                                    b == TokType::Func || b == TokType::LParen;
            if (leftEndsValue && rightStartsValue)
                out.push_back(Token{TokType::Op, "*", 0, -1, toks[i].pos});
        }
        out.push_back(toks[i]);
    }
    toks.swap(out);
}

}  // namespace ot
