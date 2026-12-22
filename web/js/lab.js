// lab.js - three places where orthogonal families appear: coordinate systems, flow, and electric charges.
import { Engine } from "./engine.js";
import { Live, say } from "./live.js";
import { pretty, shortAnswer, shortTex, typeset } from "./math.js";
import { css, dot, Canvas, paintCurves, paintGrid, scales } from "./plot.js";
import { h } from "./shell.js";
import { check, toParams } from "./state.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
const num = (v, d = 3) => String(Math.abs(v) < 1e-9 ? 0 : +Number(v).toPrecision(d)).replace("-", "−");
const formula = (label, text, tex) => { const m = h("span", { class: "m" }); pretty(m, text); typeset([{ el: m, tex }]); return h("li", {}, label, m); };
const fit = (cx, cy, half, el) => { const a = el.clientWidth / Math.max(1, el.clientHeight); return [cx - half * a, cx + half * a, cy - half, cy + half]; };   // equal scales on both axes

// ---------- coordinate systems: x(u, v) and y(u, v) ----------
const SYSTEMS = [
  { name: "Polar", x: "u cos(v)", y: "u sin(v)", u: ["0", "4"], v: ["0", "2pi"], view: [0, 0, 4], note: "u is the distance from the centre and v the angle: circles and rays." },
  { name: "Parabolic", x: "u v", y: "(v^2 - u^2)/2", u: ["-3", "3"], v: ["0", "3"], view: [0, 0, 4], note: "Two sets of parabolas with one focus. One set opens up, the other down." },
  { name: "Elliptic", x: "cosh(u) cos(v)", y: "sinh(u) sin(v)", u: ["0", "2"], v: ["0", "2pi"], view: [0, 0, 3], note: "Ellipses and hyperbolas that share the foci (−1, 0) and (1, 0)." },
  { name: "Bipolar", x: "sinh(v)/(cosh(v) - cos(u))", y: "sin(u)/(cosh(v) - cos(u))", u: ["0.2", "6.08"], v: ["-3", "3"], view: [0, 0, 3], note: "Two sets of circles. One set passes through (−1, 0) and (1, 0), the other goes round them." },
  { name: "Slanted (not orthogonal)", x: "u + v/2", y: "v", u: ["-5", "5"], v: ["-4", "4"], view: [0, 0, 3.5], note: "Straight lines that cross at a slant. The mixed term does not vanish, and the program says so." },
];
let grid = null, gridView = [-4, 4, -3, 3];
const gridCanvas = new Canvas($("c-graph"), (ctx, W, H) => {
  const s = SYSTEMS[$("c-pick").value] || SYSTEMS[0];
  gridView = fit(...s.view, $("c-graph"));
  paintGrid(ctx, W, H, gridView);
  if (!grid) return;
  paintCurves(ctx, W, H, gridView, grid.alongV, css("--fam"), 2); paintCurves(ctx, W, H, gridView, grid.alongU, css("--ort"), 3);
});
async function coordinates() {
  const n = $("c-n").value;
  $("c-count").textContent = n;
  const r = await engine.ask("pair", { x: $("c-x").value, y: $("c-y").value, umin: $("c-u0").value, umax: $("c-u1").value, vmin: $("c-v0").value, vmax: $("c-v1").value, n }, "pair");
  if (r.stale) return;
  const out = $("c-out");
  if (!r.ok) { grid = null; gridCanvas.draw(); out.replaceChildren(h("p", { class: "help bad" }, say(r.error))); return; }
  grid = r; gridCanvas.draw();
  out.replaceChildren(
    h("p", { class: "verdict " + (r.orthogonal ? "good" : "bad") }, h("b", {}, r.orthogonal ? "Orthogonal. " : "Not orthogonal. "),
      r.orthogonal ? (r.proved ? "The mixed term simplifies to 0, which proves it." : `The mixed term is 0 at ${r.points} test points; the program did not simplify it to 0.`) : `At the worst of ${r.points} test points the curves cross at ${num(r.worstAngle, 4)}°.`,
      r.conformal ? " Both lengths are equal, so small squares stay squares: the system is conformal." : ""),
    h("ul", { class: "facts" }, formula("Mixed term, the dot product of the two tangents: ", r.dot, r.dotTex), formula("Length squared along u: ", r.hu2, r.hu2Tex), formula("Length squared along v: ", r.hv2, r.hv2Tex)));
}
function setSystem() {
  const s = SYSTEMS[$("c-pick").value];
  if (s) { $("c-x").value = s.x; $("c-y").value = s.y; [$("c-u0").value, $("c-u1").value] = s.u; [$("c-v0").value, $("c-v1").value] = s.v; $("c-note").textContent = s.note; }
  coordinates();
}
SYSTEMS.forEach((s, i) => $("c-pick").append(h("option", { value: i }, s.name)));
$("c-pick").addEventListener("change", setSystem);
$("c-n").addEventListener("input", coordinates);
$("c-form").addEventListener("submit", (e) => { e.preventDefault(); $("c-note").textContent = "Your own system."; coordinates(); });

// ---------- flow: the family is the streamlines, the trajectories are the lines of equal velocity potential ----------
const FLOWS = [
  { name: "Past a cylinder", eq: "y - y/(x^2+y^2) = c", c: "-2.5 to 2.5", n: 11, disc: 1, note: "Water without friction flows past a round pillar. The streamline c = 0 splits at the front of the pillar and joins again behind it." },
  { name: "Into a corner", eq: "x y = c", c: "0.3, 1, 2, 3.5, 5, 7", n: 6, v: [0, 6, 0, 4], note: "The two axes are walls. The flow comes down and turns to the side." },
  { name: "Round a vortex", eq: "x^2 + y^2 = c", c: "0.3, 1, 2.5, 5, 8, 12", n: 6, note: "The water goes round in circles, and the lines of equal potential are rays." },
  { name: "From a source to a sink", eq: "x^2 + y^2 - 2c y = 1", c: "-6, -3, -1.5, -0.7, 0, 0.7, 1.5, 3, 6", n: 9, note: "Water comes out at one of the points (−1, 0) and (1, 0) and goes in at the other. The streamlines are circles through both points." },
  { name: "A dipole", eq: "x^2 + y^2 = 2c y", c: "-3, -2, -1, -0.5, 0.5, 1, 2, 3", n: 8, note: "The source and the sink pushed together. All the streamlines are circles that touch the x-axis." },
];
FLOWS.forEach((f, i) => $("f-pick").append(h("option", { value: i }, f.name)));
const flow = new Live(engine, $("f-graph"), { overlay: (ctx, W, H, l) => {
  const f = FLOWS[$("f-pick").value];
  if (!f.disc) return;
  const { X, Y } = l.scales(W, H), r = X(f.disc) - X(0);   // the pillar: the equation also has curves inside it, where no water is
  ctx.beginPath(); ctx.arc(X(0), Y(0), r, 0, 2 * Math.PI); ctx.fillStyle = css("--r-surface-2"); ctx.fill(); ctx.strokeStyle = css("--axis"); ctx.lineWidth = 2; ctx.stroke();
} });
async function showFlow() {
  const f = FLOWS[$("f-pick").value], v = f.v || [-4, 4, -3, 3];
  const inp = check({ type: "implicit", eq: f.eq, c: f.c, n: f.n, xmin: v[0], xmax: v[1], ymin: v[2], ymax: v[3], traj: 14 });
  $("f-open").href = "./#" + toParams(inp);
  const r = await flow.show(inp, "flow");
  if (!r) return;
  if (!r.ok) { $("f-out").replaceChildren(h("p", { class: "help bad" }, say(r.error))); return; }
  const eq = h("span", { class: "m" }); pretty(eq, f.eq); typeset([{ el: eq, tex: r.steps[0].tex }], () => flow.result === r);
  $("f-out").replaceChildren(h("p", {}, f.note), h("ul", { class: "facts" }, h("li", {}, "Streamlines: ", eq),
    r.closedForm ? formula("Lines of equal potential: ", shortAnswer(r.closedForm), shortTex(r.closedFormTex)) : h("li", {}, "Lines of equal potential: traced with RK4, no closed form found."),
    h("li", {}, f.disc ? "No measured angle here: the check would also count crossings inside the pillar, where there is no water." : r.check.crossings ? `Angles measured at ${r.check.crossings} crossings: at least ${num(r.check.minAngleDeg, 5)}°.` : "No crossings in this view to measure.")));
}
$("f-pick").addEventListener("change", showFlow);

// ---------- charges: drag them, or type their place ----------
let charges = [{ q: 1, x: -1.5, y: 0 }, { q: -1, x: 1.5, y: 0 }], field = null, held = null, chargeView = [-4, 4, -3, 3];
const chargeCanvas = new Canvas($("q-graph"), (ctx, W, H) => {
  chargeView = fit(0, 0, 3, $("q-graph"));
  paintGrid(ctx, W, H, chargeView);
  const { X, Y } = scales(chargeView, W, H);
  if (field) {
    paintCurves(ctx, W, H, chargeView, field.equal, css("--fam"), 1.8); paintCurves(ctx, W, H, chargeView, field.lines, css("--ort"), 2.4);
    for (let i = 0; i + 1 < field.neutral.length; i += 2) { const x = X(field.neutral[i]), y = Y(field.neutral[i + 1]); ctx.strokeStyle = css("--race-1"); ctx.lineWidth = 3; ctx.beginPath(); ctx.moveTo(x - 7, y - 7); ctx.lineTo(x + 7, y + 7); ctx.moveTo(x - 7, y + 7); ctx.lineTo(x + 7, y - 7); ctx.stroke(); }
  }
  charges.forEach((c, i) => {
    const x = X(c.x), y = Y(c.y);
    dot(ctx, x, y, 14, css(c.q > 0 ? "--race-1" : "--race-2"));
    ctx.fillStyle = css("--plot-bg"); ctx.font = "600 16px " + css("--r-mono"); ctx.textAlign = "center"; ctx.textBaseline = "middle"; ctx.fillText(c.q > 0 ? "+" : "−", x, y + 1);
    ctx.fillStyle = css("--label"); ctx.font = "12px " + css("--r-mono"); ctx.fillText(String(i + 1), x + 19, y - 15);
  });
});
async function solveCharges() {
  chargeCanvas.draw();
  const v = chargeView.map((n) => +n.toPrecision(8)), out = $("q-out");
  if (!charges.length) { field = null; chargeCanvas.draw(); out.textContent = "Add a charge to see its field."; return; }
  const r = await engine.ask("charges", { charges: charges.map((c) => [c.q, c.x, c.y].map((n) => +Number(n).toFixed(4)).join(",")).join(";"), law: $("q-law").value, xmin: v[0], xmax: v[1], ymin: v[2], ymax: v[3], levels: 16 }, "charges");
  if (r.stale) return;
  if (!r.ok) { field = null; chargeCanvas.draw(); out.className = "help bad"; out.textContent = say(r.error); return; }
  field = r; chargeCanvas.draw();
  const zero = []; for (let i = 0; i + 1 < r.neutral.length; i += 2) zero.push(`(${num(r.neutral[i])}, ${num(r.neutral[i + 1])})`);
  out.className = "";
  out.textContent = `${r.measured} points checked: the field lines cross the lines of equal potential at ${num(r.worstAngle, 5)}° or closer to 90°. ` + (zero.length ? `The field is zero at ${zero.join(" and ")}, marked with a cross.` : "No point in this view has zero field.");
}
function chargeRows() {
  const box = (i, key, label) => h("div", {}, h("label", { for: `q-${key}-${i}`, class: "help" }, label), h("input", { type: "number", step: "any", id: `q-${key}-${i}`, class: "r-input", value: charges[i][key],
    onchange: (e) => { const v = e.target.valueAsNumber; if (isFinite(v)) { charges[i][key] = v; solveCharges(); } } }));
  $("q-list").replaceChildren(...charges.map((c, i) => h("li", {}, box(i, "q", `Charge ${i + 1}`), box(i, "x", "x"), box(i, "y", "y"),
    h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", "aria-label": `Remove charge ${i + 1}`, onclick: () => { charges.splice(i, 1); chargeRows(); solveCharges(); } }, "Remove"))));
  $("q-add").disabled = charges.length >= 8;
}
const at = (e) => { const b = $("q-graph").getBoundingClientRect(), v = chargeView; return [v[0] + (e.clientX - b.left) / b.width * (v[1] - v[0]), v[3] - (e.clientY - b.top) / b.height * (v[3] - v[2])]; };
$("q-graph").addEventListener("pointerdown", (e) => {
  const [x, y] = at(e), near = 26 / $("q-graph").clientWidth * (chargeView[1] - chargeView[0]);
  held = charges.find((c) => Math.hypot(c.x - x, c.y - y) < near) || null;
  if (held) { $("q-graph").setPointerCapture(e.pointerId); e.preventDefault(); }
});
$("q-graph").addEventListener("touchstart", (e) => { if (held) e.preventDefault(); }, { passive: false });   // a finger on a charge moves it, elsewhere it scrolls the page
$("q-graph").addEventListener("pointermove", (e) => {
  if (!held) return;
  const [x, y] = at(e), v = chargeView, inside = (n, lo, hi) => Math.min(hi, Math.max(lo, n));
  const next = [+inside(x, v[0], v[1]).toFixed(2), +inside(y, v[2], v[3]).toFixed(2)];
  if (charges.some((c) => c !== held && Math.hypot(c.x - next[0], c.y - next[1]) < 0.15)) return;
  [held.x, held.y] = next; solveCharges();
});
for (const name of ["pointerup", "pointercancel"]) $("q-graph").addEventListener(name, () => { if (held) { held = null; chargeRows(); } });
$("q-add").addEventListener("click", () => {
  for (let i = 0; i < 40; i++) { const x = +(((i * 0.618 + 0.3) % 1) * 5 - 2.5).toFixed(2), y = +(((i * 0.414 + 0.8) % 1) * 4 - 2).toFixed(2); if (charges.every((c) => Math.hypot(c.x - x, c.y - y) > 0.6)) { charges.push({ q: charges.length % 2 ? -1 : 1, x, y }); break; } }
  chargeRows(); solveCharges();
});
const SETS = { dipole: [[1, -1.5, 0], [-1, 1.5, 0]], equal: [[1, -1.5, 0], [1, 1.5, 0]], unequal: [[3, -1.2, 0], [-1, 1.2, 0]], square: [[1, -1.2, 1.2], [-1, 1.2, 1.2], [1, 1.2, -1.2], [-1, -1.2, -1.2]] };
$("q-set").addEventListener("change", (e) => { const s = SETS[e.target.value]; if (s) { charges = s.map(([q, x, y]) => ({ q, x, y })); chargeRows(); solveCharges(); } });
$("q-law").addEventListener("change", solveCharges);

// each part starts when it comes near the screen
const start = { "c-graph": setSystem, "f-graph": showFlow, "q-graph": () => { chargeRows(); solveCharges(); } };
const watch = new IntersectionObserver((es) => { for (const e of es) if (e.isIntersecting) { watch.unobserve(e.target); start[e.target.id](); } }, { rootMargin: "500px" });
for (const id of Object.keys(start)) watch.observe($(id));
engine.ready.catch((e) => { $("engine-note").hidden = false; $("engine-note").textContent = e.message; });
