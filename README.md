# INFINITE-APPROXIMATION

![Orthogonal trajectories drawn as green serpents over a silver family of parabolas, with the input form on the right](web/og-image.png)

**Type a family of curves and see its orthogonal trajectories.**

**Live site:** https://ali-ioi.github.io/INFINITE-APPROXIMATION/
**New here? Read [INSTRUCTIONS.md](INSTRUCTIONS.md).** How the code works: [docs/Code-Walkthrough.md](docs/Code-Walkthrough.md).

## Features

You type a one-parameter family of curves, such as `y = c x^2`, and the tool:

1. checks that the input is a real family of curves (or shows *"Invalid information: …"* under the box, with the position of the problem),
2. differentiates the family, eliminates `c` and gets the family's differential equation,
3. replaces dy/dx by −1/(dy/dx) to get the orthogonal differential equation,
4. solves it in closed form when the equation is separable (and checks the answer), or numerically with RK4,
5. draws both families on a Desmos-style graph that you can zoom and pan, with an animation
   (symmetric families get symmetric trajectories, and closed trajectories such as ellipses are drawn whole),
6. measures the angle at every crossing to confirm the curves are perpendicular,
7. **verifies by substitution** that the slope of the family times the slope of the trajectories is −1: exactly
   (substitute, simplify, get −1) when the algebra allows it, otherwise measured at sample points along the
   trajectories, with the largest deviation and the number of skipped points reported. Method:
   [Wolfram MathWorld, Orthogonal Trajectory](https://mathworld.wolfram.com/OrthogonalTrajectory.html) (the wording here is our own),
8. shows the derivation steps as typeset mathematics (KaTeX), each with a plain-English reading for screen readers.

9. shows the result in **3D**, where every trajectory is a scaled serpent lying on its curve, or as the flat graph (button above the plot).
   The points are the same ones from the C++ engine. Without WebGL 2, or with reduced motion or Save-Data, the flat graph is the default.

Also: a **Copy link** button (the inputs are kept in the address, so the link opens the same graph),
**Download PNG** and **Download SVG**, light and dark themes, and numbers in scientific notation (`1e-3`).

**All the mathematics is C++** (folder `src/`), compiled to WebAssembly (`web/ortho.wasm`). It runs in a
Web Worker, so the page stays responsive; a calculation that takes more than 4 seconds is stopped with a message.
JavaScript (`web/app.js`) only reads the input boxes, sends them to the engine and draws the returned points on a canvas.

## Folder structure

```
index.html          the page (GitHub Pages serves it from the repository root)
web/app.js          page script: form, worker calls, drawing, link and downloads
web/app.css         the serpent-house look and layout, on top of the base components in web/ds/
web/journey.js      drifting scales, marks beside the page, fade-ins, and "Pause motion", which also holds the serpent (web/journey.css)
web/serpent.js      the 3D serpents and 3D plot, bundled with three.js (built from scene/)
web/serpent.glb     the serpent's head, modelled by scene/serpent.py in Blender; web/serpent.webp is its still picture
scene/              source of the 3D part: `cd scene && npm ci && npm run build`
web/worker.js       Web Worker that loads the engine and calls simulate()
web/ortho.js        Emscripten loader      } built by build.sh, committed
web/ortho.wasm      the C++ engine          }
web/vendor/katex/   KaTeX 0.19.1 (MIT): min.js, min.css, woff2 fonts, LICENSE; loaded only when steps are shown
web/ds/             Rihito design system (rihito.css + self-hosted fonts, SIL OFL), synced from ALI-IOI.github.io/ds
web/og-image.png    preview image for links (a screenshot of the app)
src/                C++ source (all the logic)
  Tokenizer.*         scanner (a small DFA): text -> tokens; 300-character limit
  Parser.*            shunting-yard algorithm with two stacks: tokens -> expression tree; depth limit 64
  Expr.*              expression tree: Node base class + Num, Var, Neg, Add, Sub, Mul, Div, Pow, Func; size limit 1000
  Simplifier.*        tidies expressions (sum of terms, merges powers) so results read like a textbook
  Differentiator.h    partial derivatives (rules live in each node's derive())
  FamilyAnalyzer.*    F(x,y,c), eliminate c, family DE, orthogonal DE
  Solver.*            ClosedFormSolver (separable equations) + RK4Tracer
  CurveGenerator.*    family curves (sampling / marching squares), trajectories, perpendicularity check
  Validator.*         checks every input box
  Api.*               simulate(): runs everything and returns JSON to the page
  Verifier.*          verification by substitution: slope product = -1 (symbolic, else numeric)
  Reading.*           plain-English reading of a step, for screen readers
  Types.h             small shared types (Box, Polyline, Step)
tests/test_main.cpp native tests (assertions): examples, invalid and hostile inputs
docs/Code-Walkthrough.md  plain-English explanation of every file and function
build.sh            builds web/ortho.js and web/ortho.wasm with Emscripten
build_native_tests.sh  builds and runs the tests with g++
.github/workflows/ci.yml  native tests, Emscripten build (warns if the committed files differ), html-validate
```

## Use it

- **Online:** https://ali-ioi.github.io/INFINITE-APPROXIMATION/
- **On your own computer:** the engine runs in a Web Worker, which browsers do not start from a file opened by
  double-click. Download the repository and serve the folder, for example `python -m http.server 8000`,
  then open http://localhost:8000/.

Works in current Chrome/Edge, Firefox and Safari (15+) on desktop and mobile. Mouse wheel / pinch to zoom, drag to move.

## Build

1. Install Emscripten 7.0.0 (once):
   ```bash
   git clone https://github.com/emscripten-core/emsdk.git
   cd emsdk
   ./emsdk install 7.0.0
   ./emsdk activate 7.0.0
   source ./emsdk_env.sh        # on Windows: emsdk_env.bat
   ```
2. Build: `./build.sh` → writes `web/ortho.js` and `web/ortho.wasm`. Commit both; CI warns if they differ from a fresh build.
3. Test (needs only g++): `./build_native_tests.sh`. It prints PASS or FAIL for every check and exits with 1 on a failure.
   On Windows, run the scripts in Git Bash or WSL.

## Publish on GitHub Pages

**Settings → Pages → Deploy from a branch → `main` / `/ (root)` → Save.** All paths in the page are relative,
so it works at `https://<username>.github.io/<repository>/`.

## Input format

| Box | Example | Notes |
|---|---|---|
| Type | Explicit / Implicit | explicit: `y = f(x, c)`; implicit: `F(x, y, c) = G(x, y, c)` |
| Equation | `y = c x^2`, `x^2 + y^2 = c`, `xy = c` | `^` power, `2x` = 2·x, `1e-3` = 0.001, functions `sin cos tan exp ln sqrt abs asin acos atan sinh cosh tanh`, constants `pi`, `e`. `log` means natural log. At most 300 characters. |
| Parameter | `c` | one letter, not x, y or e |
| Values | `-3 to 3` or `1, 2, 4` | a range uses "Number of curves" |
| View | x from −5 to 5, y from −4 to 4 | scales are kept equal; the shorter side is widened |
| Orthogonal curves | 12 | 1–60 |

## Test results

Values from the engine for the standard examples (view x −5…5, y −4…4):

| Family | Closed form found by the program | Crossings checked | Largest abs(cos θ) |
|---|---|---|---|
| y = c x² | x² + 2y² = k | 42 | 0.000077 |
| x² + y² = c | ln‖y‖ − ln‖x‖ = K ⇒ y = kx | 143 | ≈ 0 (1e-15) |
| xy = c | x² − y² = k | 84 | 0.00011 |
| y = c eˣ | 2x + y² = k (same as y² = k − 2x) | 71 | 0.00015 |
| y = cx | x² + y² = k | 28 | ≈ 0 (3e-9) |
| y² = 4cx | 2x² + y² = k | 32 | 0.00031 |
| (x − c)² + y² = 1 (c is non-linear) | none, RK4 only | 24 | 0.0068 |

abs(cos θ) is computed at each crossing between the RK4 trajectory (tangent measured from its
points, at the crossing itself) and the exact tangent of the family curve. 0 would mean exactly
90°; 0.0068 means 89.6°. The small error comes from the step size of the drawing, not from the formulas. The
check skips crossings at singular points. These are points where every curve of the family
meets, such as the origin for y = c x², or points where the slope is undefined.

The test program (84 checks) also covers verification by substitution (symbolic, numeric and line families), the LaTeX and readings of the steps, and 17 invalid inputs, each with a clear message such as
`Invalid information: Division by zero at position 6.` for `y = c/0`, and hostile inputs (an 805-character
input, 200 and 20,000 nested `sin`, towers of `^x`), which are refused with a message in milliseconds.

## Limits (stated honestly)

- Closed forms are found only for separable equations dy/dx = P(x)·Q(y), using a small table of
  integrals (powers, 1/x, eˣ, sin, cos, linear arguments). Every closed form is checked by
  differentiating it again at 80 points. Other equations are solved and drawn with RK4 only.
- When c enters non-linearly and cannot be isolated, c is found at each point with Newton's method.
- Very complicated equations that stay inside the limits can still be slow (for example 30 nested `sin`
  with 40 curves); in the browser they are stopped after 4 seconds.
- Polar families (r, θ) are not supported. Type them in x and y instead.

## Verification and typesetting

- Each result has a `verification` object: `method` is `symbolic` (there is a closed form, and the family's slope times the
  closed form's slope simplified to `-1`), `numeric` (the largest |cos θ| between the two directions, `maxDeviation`,
  over `samples` points; singular points and sharp bends are left out and counted in `skippedSamples`; accepted below
  `tolerance` 0.02, about 1.1°; this is a measurement, not a proof) or `axes` (horizontal against vertical lines).
- Each step has `math` (plain text), `tex` (LaTeX, empty for a sentence-only step) and `say` (plain English).
- KaTeX is vendored, not loaded from a CDN, and the page's content security policy is unchanged (no
  `unsafe-inline`, no `unsafe-eval`): `katex.render` builds DOM nodes and sets styles through the DOM, which
  `style-src 'self'` allows. It is fetched only after the first result is shown (about 343 KB for the files a typical
  page uses). If it cannot load, the plain text stays. Only the woff2 fonts are vendored; the stylesheet lists woff
  and ttf as fallbacks that browsers with WebAssembly support never request.
- The vendored files are the unmodified `dist/` files of the npm package `katex@0.19.1` (sha256 of `katex.min.js`
  `fa140498...74bc`, of `katex.min.css` `00e0b094...4dcf`); `LICENSE` is the MIT licence of that release.
  The release ships no separate licence file for the fonts.

## Licence

MIT, see [LICENSE](LICENSE). KaTeX in `web/vendor/katex/` is MIT (Khan Academy and contributors, `web/vendor/katex/LICENSE`). three.js inside `web/serpent.js` is MIT (`web/vendor/three-LICENSE.txt`). The serpent artwork is original. The fonts Marcellus (`web/fonts/`) and Newsreader and JetBrains Mono (`web/ds/fonts/`) are under the
SIL Open Font License 1.1 (`OFL-*.txt` beside them).
