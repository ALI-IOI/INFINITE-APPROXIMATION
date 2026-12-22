// learn.js - the lessons: every graph is live, and every number and verdict on the page comes from the engine.
import { Engine } from "./engine.js";
import { byId, inputsOf } from "./families.js";
import { Live, say } from "./live.js";
import { pretty, shortAnswer, shortTex, typeset } from "./math.js";
import { css, dot, paintCurves } from "./plot.js";
import { h } from "./shell.js";
import { check, toFields } from "./state.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
const num = (v, d = 3) => (v === null || !isFinite(v) ? "not defined" : String(+Number(v).toPrecision(d)).replace("-", "−"));
const slope = ([dx, dy]) => (dx === null ? "not defined" : Math.abs(dx) < 1e-9 ? "vertical" : num(dy / dx));
const math = (el, text, tex) => { pretty(el, text); if (tex) typeset([{ el, tex }]); };
const problem = (el, r) => { if (!r.stale) el.replaceChildren(h("span", { class: "help bad" }, say(r.error))); };

// formulas written in the page: <span data-tex="...">plain text</span>
typeset([...document.querySelectorAll("[data-tex]")].map((el) => ({ el, tex: el.dataset.tex })));

// Lesson 1: one equation, many curves. The slider picks one of them.
function lesson1() {
  let one = null;
  const live = new Live(engine, $("g1"), { only: () => ({ family: true, ortho: false }), overlay: (ctx, W, H, l) => { if (one) paintCurves(ctx, W, H, l.view, one, css("--ort"), 4); } });
  const pick = async () => {
    const c = +$("s1").value;
    $("o1").textContent = `c = ${num(c)}`;
    if (!live.view) return;
    const r = await engine.ask("member", { ...live.fields(), value: c }, "s1");
    if (r.ok) { one = r.family; live.draw(); }
  };
  live.show(inputsOf(byId("parabolas"))).then(pick);
  $("s1").addEventListener("input", pick);
}

// Lesson 2: a point fixes the parameter
function lesson2() {
  let point = null;
  const go = async (x, y) => {
    const r = await engine.ask("through", { ...live.fields(), x: +x.toPrecision(6), y: +y.toPrecision(6) }, "g2");
    if (!r.ok) { problem($("o2"), r); return; }
    point = r; live.draw();
    const m = r.members[0];
    $("o2").replaceChildren(`Point (${num(r.x)}, ${num(r.y)}): `, h("b", {}, `c = y/x² = ${num(m.c)}`), `, and the slope there is ${slope(m.familyTangent)}.`);
  };
  const live = new Live(engine, $("g2"), { click: go, only: () => ({ family: true, ortho: false }), overlay: (ctx, W, H, l) => {
    if (!point) return;
    const { X, Y } = l.scales(W, H);
    paintCurves(ctx, W, H, l.view, point.members[0].family, css("--ort"), 4); dot(ctx, X(point.x), Y(point.y), 6, css("--axis"));
  } });
  live.show(inputsOf(byId("parabolas"))).then((r) => { if (r?.ok) go(1.5, 1); });
  $("p2").addEventListener("submit", (e) => { e.preventDefault(); const x = +$("x2").value.replace(",", "."), y = +$("y2").value.replace(",", "."); if (isFinite(x) && isFinite(y)) go(x, y); else problem($("o2"), { error: "Type two numbers." }); });
}

// Lesson 3: the slope at every point, once c is gone
function lesson3() {
  let field = null;
  const marks = (ctx, W, H, l) => {
    if (!field) return;
    const { X, Y } = l.scales(W, H), m = field.marks;
    const part = (k, color, w, s) => { ctx.strokeStyle = color; ctx.lineWidth = w; ctx.beginPath(); for (let i = 0; i < m.length; i += 6) { const x = X(m[i]), y = Y(m[i + 1]), a = m[i + k] * s, b = -m[i + k + 1] * s; ctx.moveTo(x - a, y - b); ctx.lineTo(x + a, y + b); } ctx.stroke(); };
    part(2, css("--fam"), 1.8, 9);
    if ($("t3").checked) part(4, css("--ort"), 2.4, 7);
  };
  const live = new Live(engine, $("g3"), { only: () => ({ family: $("c3").checked, ortho: $("c3").checked && $("t3").checked }), overlay: marks });
  live.show(inputsOf(byId("parabolas"))).then(async (r) => {
    if (!r?.ok) return;
    const f = await engine.ask("field", { ...live.fields(), across: 18 });
    if (f.ok) { field = f; live.draw(); }
  });
  for (const id of ["t3", "c3"]) $(id).addEventListener("change", () => live.draw());
}

// Lesson 4: the swap, at any point of any curve, for any angle
function lesson4() {
  let point = null, at = [1.5, 1];
  const live = new Live(engine, $("g4"), { click: (x, y) => { at = [x, y]; go(); }, only: () => ({ family: false, ortho: false }), overlay: (ctx, W, H, l) => {
    const m = point?.members[0];
    if (!m || !m.trajectory) return;
    const { X, Y } = l.scales(W, H), px = X(point.x), py = Y(point.y);
    paintCurves(ctx, W, H, l.view, m.family, css("--fam"), 3); paintCurves(ctx, W, H, l.view, [m.trajectory], css("--ort"), 4);
    for (const [dx, dy] of [m.familyTangent, m.trajectoryTangent]) { ctx.strokeStyle = css("--axis"); ctx.lineWidth = 1.6; ctx.beginPath(); ctx.moveTo(px - dx * 70, py + dy * 70); ctx.lineTo(px + dx * 70, py - dy * 70); ctx.stroke(); }
    const a = Math.atan2(m.familyTangent[1], m.familyTangent[0]), span = m.angle * Math.PI / 180;
    ctx.strokeStyle = css("--race-1"); ctx.lineWidth = 2.6; ctx.beginPath();
    for (let i = 0; i <= 24; i++) { const t = a + span * i / 24; i ? ctx.lineTo(px + 28 * Math.cos(t), py - 28 * Math.sin(t)) : ctx.moveTo(px + 28 * Math.cos(t), py - 28 * Math.sin(t)); }
    ctx.stroke(); dot(ctx, px, py, 6, css("--axis"));
  } });
  const go = async () => {
    const angle = $("s4").value;
    $("n4").textContent = angle + "°";
    if (!live.view) return;
    const r = await engine.ask("through", { ...live.fields(), angle, x: +at[0].toPrecision(6), y: +at[1].toPrecision(6) }, "g4");
    if (!r.ok) { problem($("o4"), r); return; }
    point = r; live.draw();
    const m = r.members[0], a = m.familyTangent, b = m.trajectoryTangent;
    if (!m.trajectory || m.angle === null) { $("o4").textContent = "No trajectory can be traced from this point."; return; }
    const both = Math.abs(a[0]) > 1e-9 && Math.abs(b[0]) > 1e-9 ? a[1] / a[0] * (b[1] / b[0]) : NaN;
    $("o4").replaceChildren(`Slopes ${slope(a)} and ${slope(b)}`, isFinite(both) ? h("b", {}, `, product ${num(both, 4)}`) : "", `. Angle measured between the drawn curves: ${num(m.angle, 5)}°.`);
  };
  live.show(inputsOf(byId("parabolas"))).then(go);
  $("s4").addEventListener("input", go);
}

// Lesson 5: solve. The steps are the engine's own.
function lesson5() {
  const live = new Live(engine, $("g5"));
  for (const id of ["parabolas", "circles", "exponentials", "circles-x-axis", "cardioids"]) $("f5").append(h("option", { value: id }, byId(id).name));
  const go = async () => {
    const r = await live.show(inputsOf(byId($("f5").value)), "g5"), ol = $("o5");
    if (!r) return;
    ol.textContent = "";
    if (!r.ok) { ol.append(h("li", { class: "help bad" }, say(r.error))); return; }
    const jobs = [];
    for (const s of r.steps) { if (s.title === "Graph") continue; const m = h("span", { class: "m" }); pretty(m, s.math); if (s.tex) jobs.push({ el: m, tex: s.tex, say: s.say }); ol.append(h("li", {}, h("span", { class: "t" }, s.title), m)); }
    typeset(jobs, () => live.result === r);
  };
  $("f5").addEventListener("change", go);
  go();
}

// Lesson 6: envelopes and singular solutions
function lesson6() {
  const list = { "circles-moving": null, lines: { eq: "y = c x + 1/c", type: "explicit", c: "-3, -2, -1, -0.6, -0.4, 0.4, 0.6, 1, 2, 3", v: [-3, 5, -4, 4], name: "The lines y = cx + 1/c" },
    shells: { eq: "y = c x - (1 + c^2) x^2/4", type: "explicit", c: "-8 to 8", n: 17, v: [-2.6, 2.6, -1, 1.6], name: "Throws from one point: y = cx − (1 + c²)x²/4" }, parabolas: null };
  let env = null;
  const live = new Live(engine, $("g6"), { only: () => ({ family: true, ortho: false }), overlay: (ctx, W, H, l) => { if (env?.found) paintCurves(ctx, W, H, l.view, env.curves, css("--race-1"), 4); } });
  for (const [id, f] of Object.entries(list)) $("f6").append(h("option", { value: id }, f ? f.name : byId(id).name));
  const go = async () => {
    const id = $("f6").value, f = list[id];
    env = null;
    const inp = f ? check({ ...f, xmin: f.v[0], xmax: f.v[1], ymin: f.v[2], ymax: f.v[3] }) : inputsOf(byId(id));
    const r = await live.show(inp, "g6"), out = $("o6");
    if (!r) return;
    if (!r.ok) { problem(out, r); return; }
    const e = await engine.ask("envelope", live.fields(), "e6");
    if (e.stale || live.inp !== inp) return;
    if (!e.ok) { problem(out, e); return; }
    env = e; live.draw();
    if (!e.found) { out.replaceChildren(h("p", {}, "No envelope. " + e.why)); return; }
    const ol = h("ol", { class: "mini-steps" }), jobs = [];
    for (const s of e.steps) { const m = h("span", { class: "m" }); pretty(m, s.math); if (s.tex) jobs.push({ el: m, tex: s.tex, say: s.say }); ol.append(h("li", {}, h("span", { class: "t" }, s.title), m)); }
    out.replaceChildren(ol);
    typeset(jobs, () => env === e);
  };
  $("f6").addEventListener("change", go);
  go();
}

// ---------- common mistakes: each wrong answer is judged by the engine, in front of the reader ----------
const WRONG = [
  { title: "Losing the minus sign", family: "parabolas", answer: "x^2 - 2y^2 = k", why: "Turning the slope upside down is half of the swap. Without the minus sign the new curves have slope x/(2y), and they lean the same way as the family.", fix: "Write −1/(dy/dx) in full before you simplify." },
  { title: "Only changing the sign", family: "parabolas", answer: "y = k/x^2", why: "The slope −2y/x is the family seen in a mirror. At a point where the family has slope 2, a perpendicular line has slope −1/2, not −2.", fix: "Test one point: the two slopes must multiply to −1." },
  { title: "Leaving c in the equation", family: "parabolas", slope: "2c x", why: "With c still there the equation belongs to one curve only. The trajectories cross all curves, and c changes along them.", fix: "Solve the family for c and put that in before the swap." },
  { title: "Swapping too early", family: "circles-y-axis", answer: "y = k x", why: "The family has slope (c − x)/y. A swap with c still inside gives y/(x − c), and with c = 0 that leads to these lines. But c is different on every curve that a trajectory crosses.", fix: "The order is fixed: differentiate, eliminate c, then swap." },
  { title: "Treating c as a variable", family: "exponentials", slope: "e^x", why: "The derivative of c eˣ is c eˣ. Losing the c is the same as differentiating another function.", fix: "Along one curve c is a plain number: it stays where it is." },
  { title: "Forgetting the constant", family: "lines", answer: "x^2 + y^2 = 1", why: "One circle is one trajectory. The question asks for all of them.", fix: "The constant of the integration is the name of the new family: write k." },
  { title: "Swapping the slope of a polar equation as if it were dy/dx", family: "polar-circles", slope: "-tan(t)/r", of: "trajectory", why: "dr/dθ is not a slope in the plane. In polar form the swap is dr/dθ → −r²/(dr/dθ).", fix: "Put −r² on top, not −1. Here that gives −r tan θ." },
];
async function mistakes() {
  for (const w of WRONG) {
    const f = byId(w.family), eq = h("p", { class: "eq-line" }), wrong = h("span", {}), out = h("p", { class: "verdict" }, "The engine is checking…");
    pretty(eq, "Family: " + f.eq); pretty(wrong, w.answer || `${f.type === "polar" ? "dr/dθ" : "dy/dx"} = ${w.slope.replace("(t)", " θ")}`);
    $("wrongs").append(h("li", { class: "r-card" }, h("h3", {}, w.title), eq, h("p", {}, "Someone writes: ", h("b", {}, wrong)), out, h("p", {}, w.why), h("p", {}, h("b", {}, "Instead: "), w.fix)));
    engine.ask(w.answer ? "answer" : "slope", { ...toFields(inputsOf(f)), answer: w.answer, slope: w.slope, of: w.of }).then((r) => {
      out.classList.add(r.ok && r.right ? "good" : "bad");
      out.replaceChildren(h("b", {}, "The engine: "), r.ok ? r.text : say(r.error));
    });
  }
}

// each graph starts when it comes near the screen
const start = { g1: lesson1, g2: lesson2, g3: lesson3, g4: lesson4, g5: lesson5, g6: lesson6, wrongs: mistakes };
const watch = new IntersectionObserver((list) => { for (const e of list) if (e.isIntersecting) { watch.unobserve(e.target); start[e.target.id](); } }, { rootMargin: "500px" });
for (const id of Object.keys(start)) watch.observe($(id));
engine.ready.catch((e) => { $("engine-note").hidden = false; $("engine-note").textContent = e.message; });
