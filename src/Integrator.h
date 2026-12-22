// Integrator.h - antiderivatives, from a table and a few general rules.
//
// Rules, in the order they are tried:
//   1. a table for single terms: powers, 1/x, e^(ax+b), sin, cos, sinh, cosh, tan, and powers of a linear expression;
//   2. substitution: the integrand is a constant times u^n u', e^u u', sin(u) u' or cos(u) u' for some u inside it;
//   3. rational functions: partial fractions with real linear factors and one irreducible quadratic of each kind;
//   4. integration by parts for x^n times e^(ax), sin(ax), cos(ax) or ln x.
// Every answer is checked by differentiating it again. nullptr means "not found", never "wrong".
#pragma once
#include "Expr.h"
#include "Simplifier.h"

namespace ot {

class Integrator {
public:
    // var: the variable of integration, X or Y. name: how it is printed.
    Integrator(int var, std::string name);
    Ptr integrate(const Ptr& e) const;

private:
    int var_;
    Ptr v_;
    Ptr table(const Term& t) const;                    // rule 1
    Ptr substitution(const Ptr& e) const;              // rule 2
    Ptr rational(const Ptr& e) const;                  // rule 3
    Ptr byParts(const Term& t, int depth) const;       // rule 4
    Ptr term(const Term& t, int depth) const;          // rules 1, 2, 3, 4 on one term
    Ptr attempt(const Ptr& e) const;
    bool checks(const Ptr& e, const Ptr& answer) const;
    double linear(const Ptr& base) const;              // a when base = a v + b with a number a, else 0
};

// ln|u|
Ptr lnAbs(const Ptr& u);

// If e does not really depend on var (even when var is still written in it), puts an equal expression without var in out.
bool freeOf(const Ptr& e, int var, Ptr& out);

}  // namespace ot
