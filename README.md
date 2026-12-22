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
4. solves it in closed form when one of its methods works (separable, linear, exact, homogeneous, Bernoulli, integrating factor), and checks
   the answer; otherwise it says where each method stopped and solves the equation numerically with RK4,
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

**More kinds of families:** polar `r = f(t, c)`, parametric `x = f(t, c), y = g(t, c)`, and any crossing angle from 1° to 179°.

**Tools under the graph:** click a point to get its curve, its trajectory and the angle between them; drag the parameter;
slope field; isoclines; envelope; a race of Euler, midpoint and RK4 with the measured error; and a curve as sound with a spoken description.

**Save as:** LaTeX report, TikZ figure, video, STL for a 3D printer, or an `<iframe>` for another page.

**The other pages:**

| Page | What it is for |
|---|---|
| [Gallery](https://ali-ioi.github.io/INFINITE-APPROXIMATION/gallery.html) | 51 classic families. The equation is written by hand, the picture and the answer come from the engine. |
| [Learn](https://ali-ioi.github.io/INFINITE-APPROXIMATION/learn.html) | six short lessons with live graphs, and seven common mistakes tested by the engine |
| [Practice](https://ali-ioi.github.io/INFINITE-APPROXIMATION/practice.html) | solve with hints, find the wrong line, sketch first and compare, and a mystery curve for each day |
| [Worksheet](https://ali-ioi.github.io/INFINITE-APPROXIMATION/worksheet.html) | print a set of problems with its answer sheet, or send the set to a class as one link |
| [Lab](https://ali-ioi.github.io/INFINITE-APPROXIMATION/lab.html) | coordinate systems, flow, and electric charges that you can drag |
| [Notebook](https://ali-ioi.github.io/INFINITE-APPROXIMATION/notebook.html) | your saved graphs, kept in your browser only |
| [History](https://ali-ioi.github.io/INFINITE-APPROXIMATION/history.html) | six entries, each written from the original text or a translation of it |

After the first visit the site also opens without a network (`sw.js`), the 3D view included.

**All the mathematics is C++** (folder `src/`), compiled to WebAssembly (`web/ortho.wasm`). It runs in a
Web Worker, so the page stays responsive; a calculation that takes more than 4 seconds is stopped with a message.
JavaScript (`web/app.js`) only reads the input boxes, sends them to the engine and draws the returned points on a canvas.

## Folder structure

```
index.html          the page (GitHub Pages serves it from the repository root)
gallery.html, learn.html, practice.html, worksheet.html, lab.html, notebook.html, history.html, embed.html   the other pages
sw.js, manifest.webmanifest   offline copy, one whole release at a time (the network always comes first)
offline.mjs         writes the file list and the version of the offline copy into sw.js
web/app.js          script of the main page: form, drawing, link and downloads
web/js/             modules shared by the pages, one script per page, and families.js (the list behind the gallery)
web/pages.css       layout of the other pages
web/app.css         the serpent-house look and layout, on top of the base components in web/ds/
web/journey.js      drifting scales, marks beside the page, fade-ins, and "Pause motion", which also holds the serpent (web/journey.css)
web/qr-live.js      the QR code that builds itself out of the snake; the same file in all four sites
web/serpent.js      the 3D serpents and 3D plot, bundled with three.js (built from scene/)
web/serpent.glb     the serpent's head, modelled by scene/serpent.py in Blender; web/serpent.webp is its still picture
scene/              source of the 3D part: `cd scene && npm ci && npm run build`
web/worker.js       Web Worker that loads the engine and passes it requests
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
  Family.h            what every kind of family can do; PolarFamily and ParametricFamily are two of them
  FamilyAnalyzer.*    F(x,y,c), eliminate c, family DE, orthogonal DE
  ParametricFamily.*  x(t, c), y(t, c)
  SelfOrthogonal.*    finds families that are their own trajectories
  Solver.*            closed forms, and the reason each method stopped
  Integrator.*        antiderivatives, each checked by differentiating it again
  Tracer.*            RK4, the adaptive Dormand-Prince method, Euler and midpoint
  Contour.*           marching squares
  Envelope.cpp        the curve that touches every member
  Explore.cpp         clicked point, slope field, method race, sketch comparison
  Practice.cpp        judges an answer, writes a derivation with one wrong line
  Fields.cpp          electric charges and coordinate systems
  Request.*, Json.*   what the page asks and what it gets back
  CurveGenerator.*    family curves (sampling / marching squares), trajectories, perpendicularity check
  Validator.*         checks every input box
  Api.*               simulate(): runs everything and returns JSON to the page
  Verifier.*          verification by substitution: slope product = -1 (symbolic, else numeric)
  Reading.*           plain-English reading of a step, for screen readers
  Types.h             small shared types (Box, Polyline, Step)
tests/              native tests (test_main.cpp, test_commands.cpp) and tests of the page modules (pages.test.mjs)
docs/Code-Walkthrough.md  plain-English explanation of every file and function
build.sh            builds web/ortho.js and web/ortho.wasm with Emscripten
build_native_tests.sh  builds and runs the tests with g++
.github/workflows/ci.yml  native tests, Emscripten build (warns if the committed files differ), page modules, html-validate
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
   After a change to any other file of the site run `node offline.mjs` and commit `sw.js`; the page tests fail when it was forgotten.
3. Test (needs only g++): `./build_native_tests.sh`. It prints PASS or FAIL for every check and exits with 1 on a failure.
   The page modules: `node --test tests/pages.test.mjs`.
   On Windows, run the scripts in Git Bash or WSL.

## Publish on GitHub Pages

**Settings → Pages → Deploy from a branch → `main` / `/ (root)` → Save.** All paths in the page are relative,
so it works at `https://<username>.github.io/<repository>/`.

## Input format

| Box | Example | Notes |
|---|---|---|
| Type | Explicit / Implicit / Polar / Parametric | `y = f(x, c)`; `F(x, y, c) = G(x, y, c)`; `r = f(t, c)`, where t is the angle; `x = f(t, c), y = g(t, c)` |
| Equation | `y = c x^2`, `x^2 + y^2 = c`, `xy = c` | `^` power, `2x` = 2·x, `\|x\|` = `abs(x)`, `1e-3` = 0.001, functions `sin cos tan exp ln sqrt abs asin acos atan sinh cosh tanh`, constants `pi`, `e`. `log` means natural log. At most 300 characters. |
| Parameter | `c` | one letter, not x, y or e |
| Values | `-3 to 3` or `1, 2, 4` | a range uses "Number of curves" |
| View | x from −5 to 5, y from −4 to 4 | scales are kept equal; the shorter side is widened |
| Orthogonal curves | 12 | 1–60 |

## Test results

Values from the engine for the standard examples (view x −5…5, y −4…4):

| Family | Closed form found by the program | Crossings checked | Largest abs(cos θ) |
|---|---|---|---|
| y = c x² | x² + 2y² = k | 42 | 0.000077 |
| x² + y² = c | ln‖y‖ − ln‖x‖ = K ⇒ y = kx | 167 | ≈ 0 (5e-15) |
| xy = c | x² − y² = k | 84 | 0.000073 |
| y = c eˣ | 2x + y² = k (same as y² = k − 2x) | 62 | 0.00018 |
| y = cx | x² + y² = k | 28 | ≈ 0 (3e-9) |
| y² = 4cx | 2x² + y² = k | 24 | 0.00019 |
| (x − c)² + y² = 1 (c is non-linear) | none, RK4 only | 24 | 0.0069 |

abs(cos θ) is computed at each crossing between the RK4 trajectory (tangent measured from its
points, at the crossing itself) and the exact tangent of the family curve. 0 would mean exactly
90°; 0.0069 means 89.6°. The small error comes from the step size of the drawing, not from the formulas. The
check skips crossings at singular points. These are points where every curve of the family
meets, such as the origin for y = c x², or points where the slope is undefined.

The test program (239 checks) also covers verification by substitution (symbolic, numeric and line families), the LaTeX and readings of the steps, and 17 invalid inputs, each with a clear message such as
`Invalid information: Division by zero at position 6.` for `y = c/0`, and hostile inputs (an 805-character
input, 200 and 20,000 nested `sin`, towers of `^x`), which are refused with a message in milliseconds.

## Limits (stated honestly)

- Closed forms are found with six methods (separable, linear, exact, homogeneous, Bernoulli, integrating factor) and
  a limited set of integration rules. Every closed form is checked by differentiating it again. When all six stop, the page
  says where, and the curves are drawn with RK4 only. That does not prove that no closed form exists.
- When c enters non-linearly and cannot be isolated, c is found at each point with Newton's method.
- Very complicated equations that stay inside the limits can still be slow (for example 30 nested `sin`
  with 40 curves); in the browser they are stopped after 4 seconds.
- Whole numbers are printed in full, but a value closer to 0 than 1e-9 is printed as 0.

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

## Security

Limits, checks and how to report a problem: [SECURITY.md](SECURITY.md).

## Licence

MIT, see [LICENSE](LICENSE). KaTeX in `web/vendor/katex/` is MIT (Khan Academy and contributors, `web/vendor/katex/LICENSE`). three.js inside `web/serpent.js` is MIT (`web/vendor/three-LICENSE.txt`). The serpent artwork is original. The fonts Marcellus (`web/fonts/`) and Newsreader and JetBrains Mono (`web/ds/fonts/`) are under the
SIL Open Font License 1.1 (`OFL-*.txt` beside them).
