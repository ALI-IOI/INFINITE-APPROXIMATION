# How to use INFINITE-APPROXIMATION

A step-by-step guide. No coding needed for steps 1–4.

**Live site:** https://ali-ioi.github.io/INFINITE-APPROXIMATION/

---

## 1. Open it

- **On any device with internet:** open the live site link above. Bookmark it on your laptop and phone.
- **Without internet:** open the site once with internet. After that it also opens without. For a computer
  that is never online: on GitHub click **Code → Download ZIP** and unzip it. The C++
  engine runs in a Web Worker, which browsers do not start from a double-clicked file, so serve the folder:
  open a terminal in it, run `python -m http.server 8000` and open http://localhost:8000/.

## 2. Enter a family of curves

On a laptop the graph is on the left and stays in view while you scroll; the form and the derivation
steps are on the right. On phones and tablets the order is title, graph, form, steps. Fill the form from top to bottom:

| Box | What to type | Example |
|---|---|---|
| **1 Type of equation** | *Explicit* if the question is `y = …`; *Implicit* for x and y mixed; *Polar* for `r` and the angle `t`; *Parametric* for `x = …, y = …` | `x^2 + y^2 = c` → Implicit, `r = c(1 + cos(t))` → Polar |
| **2 Equation of the family** | The family with its parameter. `^` is a power, `2x` means 2·x | `y = c x^2` |
| **3 Name of the parameter** | One letter, usually `c` or `k` | `c` |
| **4 Values of the parameter** | A range `a to b`, or a list `1, 2, 4` | `-3 to 3` |
| **5 Number of curves** | Only for a range: how many curves to draw | `7` |
| **6 View range** | The part of the plane to show | x from −5 to 5, y from −4 to 4 |
| **7 Number of orthogonal curves** | How many trajectories to draw (optional) | `12` |
| **8 Crossing angle** | 90 for orthogonal trajectories, or any angle from 1 to 179 degrees | `90` |
| **9 Colours** | Optional | — |

Allowed in an equation (at most 300 characters): `x`, `y`, the parameter, numbers (`1e-3` means 0.001),
`+ - * / ^ ( )`, `pi`, `e`, and
`sin cos tan exp ln sqrt abs asin acos atan sinh cosh tanh` (`log` means natural log). `|x|` is the same as `abs(x)`.
Symbols copied from Word or a PDF (−, ×, ², π) are understood too.

**Automatic values.** When you type a new equation and pause for about a second, the page works out
whether it is Explicit or Implicit and which letter is the parameter, tries ten ranges of values with the
C++ engine, keeps the one that draws the most curves, fills boxes 1, 3, 4 and 5 for you, and draws it. A
short note under the button says what it chose. If you type your own letter or values, yours are kept.
If the equation is wrong, the message appears under the equation box, with the wrong character marked.

Not sure? Click one of the **Examples**: it fills the form and draws the graph at once, without moving the page.

## 3. Press Simulate

- If something is wrong, a red message says **Invalid information: …** and tells you exactly what to fix
  (an empty box, a missing parameter, unbalanced brackets, division by zero, an equation that is one curve and not a family, …).
  Problems in the equation appear under the equation box with the position marked; others appear under the button.
- A calculation that takes more than 4 seconds is stopped, and the page says so. Try a simpler equation,
  fewer curves or a smaller view.
- If everything is right, a green line says **The information is valid**, and the curves are drawn as an animation,
  one curve at a time: the family first (teal), then the orthogonal trajectories (near-black in the light theme,
  light grey in the dark theme). You can change both colours in box 9.

## 4. Read and explore the result

- **Graph:** drag to move, mouse wheel or two-finger pinch to zoom, **+ / −** buttons, **▶** to replay the
  animation, **Reset** to go back.
- **Steps derived by the program** (under the graph): the family's differential equation, the orthogonal
  equation (dy/dx replaced by −1/(dy/dx)), and the solution: a closed form when one of the six methods works
  (checked by the program), otherwise "solved with RK4".
- **Share and save:** **Copy link** copies the address, which holds all your inputs, so the link opens the same
  graph. **Download PNG** saves the picture; **Download SVG** saves it as a vector drawing.
- **Perpendicularity check:** the program finds the crossings of the two families and measures the angle.
  A largest |cos θ| near 0 means the tangents meet at 90°.
- **Verification by substitution** (next to the check, under the graph): the slope of the family times the slope of the
  trajectories must be −1. "Exact" means the program multiplied and simplified the two slopes to −1. "Numerical"
  means it measured the product at points along the drawn curves and reports the largest difference from −1 and
  how many points it skipped; it is a measurement, not a proof.
- **Steps** are typeset as mathematics. The maths font loads a moment after the first result; until then (or if it
  cannot load) the steps show as plain text. Screen readers get a plain-English reading of every step.

## 5. Tools, practice and class

- **Under the graph:** *Point and angle* (click a point: its curve, its trajectory, both slopes and the angle), a slider for the
  parameter, *Slope field*, *Isoclines*, *Envelope*, *Method race* (Euler, midpoint and RK4 from one point) and *Hear a curve*.
- **More formats:** a LaTeX report, a TikZ figure, a video, an STL model, and code to put the graph on another page.
- **Gallery, Learn, Practice, Lab, History:** in the menu at the top.
- **For teachers:** on *Worksheet* choose up to 20 problems, print them, print the answer sheet, or copy one link for the class.
  The page behind that link shows no answers.
- **Notebook:** *Save to notebook* keeps a graph in this browser. Clearing the browser's data removes it, so use
  the notebook's file to keep a copy or move it to another device.

## 6. Understand the code

- `docs/Code-Walkthrough.md` explains every C++ file and important function in plain English.
- Run the tests yourself: `./build_native_tests.sh` (needs g++). Every check prints PASS or FAIL.

## 7. Change the code and rebuild (light coding)

1. Edit the C++ in `src/` (or the page: `index.html`, `web/app.js`, `web/app.css`).
2. Run `./build_native_tests.sh` to check the maths.
3. Run `./build.sh` (needs Emscripten, see README) to make new `web/ortho.js` and `web/ortho.wasm`.
   After a change to the page only, run `node offline.mjs`: it tells the offline copy that there is a new version.
4. Commit and push; GitHub Pages updates in about a minute.

## Troubleshooting

| Problem | Fix |
|---|---|
| The site shows a 404 | Pages takes a minute after a push. Check **Settings → Pages** says "Your site is live". |
| "Loading the C++ engine…" never ends | Open the page from a web server, not as a file; otherwise update the browser (Chrome/Edge 85+, Firefox 79+, Safari 15+). |
| "No curve of the family is visible" | Change the values of c (for example `x^2 + y^2 = c` needs c > 0) or widen the view. |
| The trajectories stop at a point | That is a singular point (for example the origin for y = c x², where every curve meets). The direction is undefined there. |
| No closed form is shown | All six methods stopped. The list under the steps says where each one stopped; the curves are still drawn correctly with RK4. |
