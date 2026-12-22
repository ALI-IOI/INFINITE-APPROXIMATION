# INFINITE-APPROXIMATION: code walkthrough

Type a family of curves and see its orthogonal trajectories. Live site: https://ali-ioi.github.io/INFINITE-APPROXIMATION/

*Draft 1, 13 October 2026 (converted from Code-Walkthrough.docx and updated in December 2026 for the
input limits, scientific notation, the Web Worker and the new page).*

## 1. The big picture

The program takes the text of a family of curves and returns two sets of curves to draw, plus the steps of the derivation. Everything happens in C++. The web page only reads the input boxes, calls one C++ function and draws the points it gets back.

```
text typed by the user
│ Validator        checks every box
│ Tokenizer        "y = c x^2" → [y] [=] [c] [*] [x] [^] [2]
│ Parser           tokens → expression tree
│ FamilyAnalyzer   F = y − c·x², differentiate, eliminate c, orthogonal DE
│ ClosedFormSolver six methods, then check
│ CurveGenerator   points of the family + RK4 trajectories + angle check
▼ Api              JSON text → the web page draws it
```

**Why WebAssembly?** A browser runs only JavaScript and WebAssembly. Emscripten compiles our C++ into WebAssembly (`web/ortho.wasm`, loaded by the small Emscripten loader `web/ortho.js`), so the browser runs our C++ code directly. JavaScript is still needed for the page itself, because WebAssembly cannot read an input box or draw on the screen by itself.

## 2. Files and classes

| File | Main class / function | What it does | Course idea |
|---|---|---|---|
| Tokenizer.h/.cpp | Tokenizer::tokenize | Turns the typed text into tokens (numbers, x, y, c, functions, operators, brackets). Adds the hidden \* in 2x. | DFA (Theory of Computation) |
| Parser.h/.cpp | Parser::parseEquation, build | Shunting-yard algorithm: two stacks build the expression tree; reports bracket and operator errors. | Stacks (DSA) |
| Expr.h/.cpp | Node and its subclasses | The expression tree. Every node can eval(), derive(), str(), substitute(). | Inheritance, polymorphism, trees (OOP) |
| Simplifier.h/.cpp | Simplifier::simplify | Writes an expression as a sum of terms and merges powers, so 2cx·y/x² prints as 2y/x. | Maps, vectors |
| Differentiator.h | Differentiator::partial | Partial derivative, then simplify. | Recursion |
| FamilyAnalyzer.h/.cpp | FamilyAnalyzer (constructor) | Builds F(x,y,c)=0, gets dy/dx, eliminates c, builds the orthogonal DE dy/dx = −1/(dy/dx). | The mathematics of the project |
| Family.h, ParametricFamily.h/.cpp | Family, PolarFamily, ParametricFamily | One interface for families in x and y, in polar form and in parametric form. | Abstract classes |
| Solver.h/.cpp | closed forms | Tries six methods in order, checks the answer, and keeps the reason when a method stops. | Differential equations |
| Integrator.h/.cpp | antiderivatives | A table, substitution, partial fractions and integration by parts. | Calculus |
| Tracer.h/.cpp | trajectories | RK4, adaptive Dormand–Prince, Euler and midpoint. | Numerical methods |
| Explore, Envelope, Practice, Fields (.cpp) | commands for the page | Clicked point, slope field, method race; envelope; judging answers; charges and coordinate systems. | Reuse of the classes above |
| Request, Json (.h/.cpp) | input and output | Reads "key=value" lines with limits, writes JSON. | Parsing |
| CurveGenerator.h/.cpp | family, trajectories, checkOrthogonality | Produces the points to draw and measures the angle at each crossing. | Grids, hashing |
| Validator.h/.cpp | Validator::check | Checks every input box and converts it to numbers. | Input validation |
| Api.h/.cpp | simulate / runSimulation | Runs the whole pipeline and returns JSON to the web page. | Interface between C++ and the browser |

## 3. Each file in more detail

### Tokenizer: a small DFA

The scanner reads one character at a time and keeps a state: START, INTEGER, FRACTION, EXPONENT or WORD. A digit in START moves to INTEGER; a dot moves to FRACTION; a letter moves to WORD. Inside a number, an `e` or `E` followed by digits (with an optional sign) moves to EXPONENT, so `1e-12` and `2.5E3` are single numbers; an `e` with no digits after it stays Euler's number (`3e`, `2e^x`). Any other character ends the current token. This is exactly a deterministic finite automaton from Theory of Computation.

- **Length limit:** text longer than 300 characters is refused before any work is done, with the position where the extra text starts.
- **splitWord:** a run of letters such as "cx" or "sinx" is split into known names, taking the longest match first (so "exp" is the function, not e·x·p). An unknown letter gives "Unknown symbol 'a' …".
- **insertImplicitMultiplication:** puts a \* between a value and the next value, so 2x means 2\*x and (x+1)(x−1) works.
- **pairBars:** turns \|x\| into abs(x). A bar looks the same at both ends, so the program counts the ways to pair the bars: none is an error, and two (as in \|x\|y\|z\|) is a question back to the student.
- **normalize:** replaces −, ×, ², π copied from Word or PDF by plain characters.

### Parser: shunting-yard with two stacks

Dijkstra's shunting-yard algorithm reads the tokens left to right. Numbers and variables go onto the operand stack. Operators go onto the operator stack, but first every operator on the stack with higher precedence is applied (popped). An applied operator takes two sub-trees from the operand stack and pushes back one bigger tree.

- Precedence: ^ (highest, right to left) > unary minus > \* / > + −. So −x^2 means −(x²) and 2^−x means 2^(−x).
- A "(" waits on the operator stack until its ")" arrives. If a ")" finds no "(", or the input ends with a "(" still on the stack, the program reports unbalanced brackets with the position.
- Each entry of the operand stack also records the depth of its tree. A tree deeper than 64 levels (for example a tower x^x^x^… of 70 powers) is refused with the position, so the recursive steps later on never run out of stack.
- Dividing by something that folds to the number 0 (`c/0`, `c/(2 − 2)`) is reported as "Division by zero at position …".
- parseEquation splits the tokens at the single "=" sign and parses each side.

### Expr: the expression tree (OOP)

Node is an abstract base class with pure virtual functions eval, derive, str, prec, dependsOn and substitute. Each kind of node is a subclass: Num, Var, Neg, Func and the Binary family Add, Sub, Mul, Div, Pow. Binary is itself an abstract class that stores the two children l and r, so Add, Sub, Mul, Div and Pow inherit them.

This is polymorphism: the code writes node->derive(X) and C++ calls the right version for that node at run time. Nodes are shared with std::shared_ptr and never changed after they are built.

- **derive:** the differentiation rules. Add/Sub: sum rule. Mul: product rule u'v + uv'. Div: quotient rule (u'v − uv')/v². Pow: power rule n·u^(n−1)·u' (or the general rule when the exponent contains x). Func: chain rule f'(u)·u'.
- **Smart constructors (namespace E):** E::add, E::mul … build a node but first apply easy rules: 0 + a = a, 1·a = a, 0·a = 0, numbers are folded (2·3 = 6), e^u becomes exp(u).
- **str:** prints with the fewest brackets, using precedence, and writes 2x instead of 2·x.
- **Size limit:** every node stores its size, counting shared sub-trees every time they appear (that is what printing and evaluating cost). A node bigger than 1000 is refused with "The expression became too large …". Derivatives of towers such as x^x^x^x grow exponentially; this stops them in milliseconds instead of minutes.

### Simplifier

Writes any expression as a list of terms; each term is a coefficient times factors with powers (a std::map from the factor's text to its power). Multiplying adds powers (x^a·x^b = x^(a+b)); equal terms are combined (2x + 3x = 5x). When the denominator is a sum, both top and bottom are multiplied by the factors with negative powers, so 1/(y/x − x/y) becomes xy/(y² − x²). The result is turned back into a tree for printing.

### FamilyAnalyzer: the mathematics

- **Step 1.** Make F(x, y, c) = 0. Explicit y = f(x, c) gives F = y − f. Implicit L = R gives F = L − R.
- **Step 2.** Differentiate: explicit dy/dx = ∂f/∂x; implicit Fx + Fy·dy/dx = 0, so dy/dx = −Fx/Fy.
- **Step 3.** Eliminate c. If ∂F/∂c does not contain c, F is linear in c: F = A(x,y) + c·B(x,y), so c = −A/B. Substituting gives the differential equation of the family. Otherwise c is found numerically at each point with Newton's method (solveC).
- **Step 4.** Orthogonal DE: dy/dx = −1/(dy/dx of the family). Special cases: horizontal lines give vertical trajectories, and vertical lines give horizontal ones.
- **orthoDirection:** the trajectory direction at a point is the gradient (Fx, Fy), because the gradient is perpendicular to the curve F = 0. Using a unit vector instead of dy/dx means vertical tangents cause no division by zero.

It also refuses equations that are not families: no parameter, the parameter cancels out, no x or y, y on the right of an explicit equation, or an implicit equation without "=".

### Solver

- **Closed forms:** the methods are tried in this order: separable, linear (in y, then in x), exact, homogeneous (y = vx), Bernoulli, integrating factor. A separable equation is one term P(x)·Q(y): ∫dy/Q = ∫P dx. `Integrator.cpp` finds the integrals. A method that does not work leaves one sentence about where it stopped, and the page shows it. The answer G(x, y) = k is then CHECKED: −Gx/Gy must equal the orthogonal slope at every usable test point (at least 5 of 80), otherwise it is not shown. Logarithm answers are rewritten, e.g. ln|y| − ln|x| = K ⇒ y = kx (k = ±e^K).
- **Tracer (`Tracer.cpp`):** classical 4th-order Runge–Kutta along the direction field: k1 = f(p), k2 = f(p + h/2·k1), k3 = f(p + h/2·k2), k4 = f(p + h·k3), p_new = p + h/6·(k1 + 2k2 + 2k3 + k4). Tracing stops when the curve leaves the area, returns to its start (closed curve), or turns sharply at a singular point. The adaptive method compares an order 5 and an order 4 answer at every step and uses the difference to choose the next step length.

### Envelope and Practice

`Envelope.cpp` follows each member and finds the points where ∂F/∂c is 0, with or without a change of sign. A point where the member is singular (Fx = Fy = 0, a cusp or a crossing with itself) also satisfies both equations but is not a touching point, so it is left out. `Practice.cpp` compares directions: an answer is right when every curve of it through a test point is a trajectory.

### Verifier and Reading

`Verifier.cpp` multiplies the slope of the family by the slope of the trajectories and simplifies the product with the
`Simplifier`; if it is the number -1 the check is exact. Otherwise it measures the product at sample points along the
drawn trajectories and reports the largest deviation. `Node::tex()` (in `Expr.cpp`) writes any expression as LaTeX, every
`Step` carries both its plain text and its LaTeX, and `Reading.cpp` turns a step into plain English for screen readers.
The method is the standard one (see Wolfram MathWorld, Orthogonal Trajectory); the text is our own.

### CurveGenerator

- **Explicit family:** sample 1000 x values and compute y; break the curve where it is undefined or jumps (asymptote).
- **Implicit family, marching squares:** evaluate F on a 180 × 180 grid. Where F changes sign along a grid edge the curve crosses that edge (position by linear interpolation). Segments in each cell are joined into long polylines.
- **Trajectories:** start points are taken on the family curves and spread evenly; a start point too close to an existing trajectory is skipped (a bucket grid makes this fast).
- **checkOrthogonality:** finds every crossing of the two sets of curves (segment intersection) and computes |cos θ| between the trajectory's tangent (from its RK4 points) and the family's exact tangent (Fy, −Fx). 0 means exactly 90°.

### Validator and Api

Validator::check reads every box: empty box, wrong number, x min ≥ x max, bad parameter name, range or list of c values. It also widens the shorter side of the view so both axes have the same scale. Api::runSimulation calls everything in order inside one try block; any InputError becomes `{"ok": false, "error": "Invalid information: …"}`, with `"field": "equation"` added when the problem is in the equation itself. simulate() is marked extern "C" so JavaScript can call it by name.

## 4. The web page (minimal JavaScript)

- `index.html` is the page; `web/app.js` reads the input boxes and sends them to `web/worker.js`, a Web Worker that loads the engine and calls `simulate()`. The page never waits for C++: if a calculation takes more than 4 seconds the worker is stopped, a new one is started and the page says the calculation took too long.
- Errors in the equation appear under the equation box, with the character at the reported position marked; other errors appear under the Simulate button. Otherwise the page shows "The information is valid" and starts the animation.
- Draws the grid, axes, labels and the points returned by C++ on a `<canvas>`; handles mouse wheel, drag, pinch and the Reset button. When you pan far away, it asks C++ again for the new region. The same drawing code also writes the SVG download.
- `web/js/` holds the modules: `engine.js` (requests in a queue), `state.js` (checks every value that comes from a link, a file or storage), `plot.js` and `live.js` (drawing), and one file for each page. `families.js` has the equations of the gallery and no answers.
- `sw.js` keeps a copy of the site for use without a network. It asks the network first every time. The copy is one whole release: `offline.mjs` writes the list of files and a name made from their contents into it.
- The inputs of the last simulation are kept in the address (`#type=…&eq=…`), so a copied link opens the same graph.

## 5. Results of the tests

`tests/test_main.cpp` and `tests/test_commands.cpp` check every example with assertions (closed form, at least one crossing, largest |cos θ| below 0.05), the invalid inputs, scientific notation and hostile inputs. Current values for some families:

| Family | Program's closed form | Crossings | Largest \|cos θ\| |
|---|---|---|---|
| y = c x² | x² + 2y² = k | 42 | 0.000077 |
| x² + y² = c | y = kx | 167 | ≈ 0 (5e-15) |
| xy = c | x² − y² = k | 84 | 0.000073 |
| y = c eˣ | 2x + y² = k | 62 | 0.00018 |

All results agree with the standard textbook answers. y² = k − 2x for y = c eˣ is the same curve family as 2x + y² = k. The small |cos θ| values come from the drawing step size, not from the formulas.
