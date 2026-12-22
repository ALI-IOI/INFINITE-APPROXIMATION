// practice.js - four kinds of exercise. The engine judges every answer (src/Practice.cpp); nothing here knows a solution.
import { Engine } from "./engine.js";
import { FAMILIES, byId, inputsOf } from "./families.js";
import { Live, say } from "./live.js";
import { pretty, shortAnswer, shortTex, typeset } from "./math.js";
import { css, dot, paintCurves } from "./plot.js";
import { h } from "./shell.js";
import { fromParams, toFields } from "./state.js";
import { clearDone, done, markDone } from "./store.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
const GOOD = FAMILIES.filter((f) => f.practice);
const random = (list, not) => { const rest = list.filter((f) => f !== not); return rest[Math.floor(Math.random() * rest.length)]; };
const math = (text, tex, spoken) => { const m = h("span", { class: "m" }); pretty(m, text); if (tex) typeset([{ el: m, tex, say: spoken }]); return m; };
const verdict = (el, r) => { el.className = "out verdict " + (r.ok && r.right ? "good" : "bad"); el.textContent = r.ok ? r.text : say(r.error); };

// ---------- which exercise is on screen: #solve, #mistake, #sketch, #mystery, or a chosen family (#f=id or a full link) ----------
const MODES = ["solve", "mistake", "sketch", "mystery"], started = {};
function route() {
  const hash = location.hash.slice(1), id = /^f=([a-z0-9-]{1,40})$/.exec(hash)?.[1], own = hash.includes("eq=") ? fromParams(hash) : null;
  const mode = MODES.includes(hash) ? hash : "solve";
  for (const m of MODES) { $(m).hidden = m !== mode; const a = document.querySelector(`.modes a[href="#${m}"]`); m === mode ? a.setAttribute("aria-current", "true") : a.removeAttribute("aria-current"); }
  if (id && byId(id)) solve.open(inputsOf(byId(id)), byId(id));
  else if (own) solve.open(own, null);
  else if (!started[mode]) ({ solve: () => solve.next(), mistake: () => mistake.next(), sketch: () => sketch.next(), mystery: () => mystery.open() })[mode]();
  started[mode] = true;
}
function showDone() {
  const d = done(), n = GOOD.filter((f) => d.solved.includes(f.id)).length;
  $("progress").textContent = `Solved without the answer: ${n} of ${GOOD.length}. Mystery curves found: ${d.days.length}.` + (n || d.days.length ? " Kept in this browser only." : "");
  $("forget").hidden = !(n || d.days.length);
}
$("forget").addEventListener("click", () => { clearDone(); showDone(); });

// ---------- solve a family in three checked steps, with hints that come one at a time ----------
const solve = (() => {
  let inp, family, steps, helped, solved = false, live;
  const polar = () => inp.type === "polar", d = () => (polar() ? "dr/dθ" : "dy/dx");
  const step = (words) => steps.find((s) => s.title.startsWith(words));
  // hint(): the next hint for a stage, or null. The last one is the answer itself.
  const STAGES = [
    { title: () => `1. The slope of the family, without ${inp.param}`, label: () => `${d()} =`, ask: (text) => engine.ask("slope", { ...toFields(inp, null), slope: text, of: "family" }),
      hints: () => [`Differentiate the equation. Along one curve ${inp.param} is a plain number.`, step("Differentiate"), `Solve the equation of the family for ${inp.param} and put the result in.`, step("Eliminate")] },
    { title: () => "2. The slope of the trajectories", label: () => `${d()} =`, ask: (text) => engine.ask("slope", { ...toFields(inp, null), slope: text, of: "trajectory" }),
      hints: () => [polar() ? "In polar form the slope m = dr/dθ becomes −r²/m." : "Perpendicular slopes multiply to −1.", step("Orthogonal") || step("Trajectories")] },
    { title: () => "3. The trajectories", label: () => "Equation, with a constant such as k", ask: (text) => engine.ask("answer", { ...toFields(inp, null), answer: text }),
      hints: () => { const from = steps.findIndex((s) => /^(Orthogonal|Trajectories)/.test(s.title)); return ["This is a differential equation. Look for a way to bring y and dy to one side.", ...steps.slice(from + 1).filter((s) => !/^(Check|Graph)/.test(s.title))]; } },
  ];
  function stage(i) {
    const s = STAGES[i], hints = s.hints().filter(Boolean), list = h("ol", { class: "hints" }), out = h("p", { class: "out", role: "status" });
    const box = h("input", { type: "text", id: "a" + i, class: "r-input eq", maxlength: 300, spellcheck: "false", autocapitalize: "off", autocomplete: "off" });
    let used = 0, right = false;
    const more = h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", onclick: () => {
      const x = hints[used++];
      list.append(h("li", {}, typeof x === "string" ? x : h("span", {}, x.title + ": ", math(x.math, x.tex, x.say))));
      if (used === hints.length) { helped = true; more.disabled = true; more.textContent = "No more hints"; }
      else more.textContent = used === hints.length - 1 ? "Show the answer" : `Next hint (${hints.length - used - 1} before the answer)`;
    } }, `Hint (${hints.length - 1} before the answer)`);
    const el = h("section", { class: "stage", "aria-label": s.title() }, h("h3", {}, s.title()),
      h("form", { novalidate: true, onsubmit: async (e) => {
        e.preventDefault();
        const r = await s.ask(box.value);
        verdict(out, r);
        if (r.ok && r.right && !right) { right = true; if (i === 2) finish(); }
      } }, h("div", {}, h("label", { for: "a" + i }, s.label()), box), h("button", { type: "submit", class: "r-btn small-btn" }, "Check"), more), list, out);
    return el;
  }
  function finish() {
    solved = true; live.draw();
    if (family && !helped) { markDone("solved", family.id); showDone(); }
    $("solve-end").hidden = false;
    $("solve-end").textContent = helped ? "Solved, with the answer shown on the way. The trajectories are now on the graph." : "Solved. The trajectories are now on the graph.";
  }
  async function open(next, f) {
    inp = next; family = f; helped = false; solved = false;
    $("solve-end").hidden = true;
    $("solve-name").textContent = f ? f.name : "Your own family";
    $("solve-eq").replaceChildren(math(inp.eq.replaceAll("*", "·"), ""));
    $("stages").replaceChildren(h("p", { class: "help" }, "The engine is preparing the problem…"));
    live ||= new Live(engine, $("solve-graph"), { only: () => ({ family: true, ortho: solved }) });
    const r = await live.show(inp, "solve");
    if (!r) return;
    if (!r.ok) { $("stages").replaceChildren(h("p", { class: "help bad" }, say(r.error))); return; }
    if (inp.type === "parametric" || inp.angle !== "90") { $("stages").replaceChildren(h("p", { class: "help" }, "Practice covers right angles and equations in x and y or in r and θ. Open this family in the tool instead.")); return; }
    steps = r.steps;
    $("stages").replaceChildren(...(step("Eliminate")?.tex ? [stage(0), stage(1)] : []), stage(2));
    if (!r.closedForm) $("stages").append(h("p", { class: "help" }, "The engine finds no closed form for this one, so its hints stop early. It can still check yours."));
  }
  return { open, next: () => open(...((f) => [inputsOf(f), f])(random(GOOD, family))) };
})();
$("solve-next").addEventListener("click", () => { history.replaceState(null, "", "#solve"); solve.next(); });

// ---------- find the mistake ----------
const mistake = (() => {
  let family, tried = [];
  async function next() {
    const list = GOOD.filter((f) => f.type !== "polar" && !tried.includes(f.id));
    family = random(list, family);
    $("m-out").className = "out"; $("m-out").textContent = "";
    const r = await engine.ask("mistake", { ...toFields(inputsOf(family), null), kind: Math.floor(Math.random() * 5) }, "mistake");
    if (r.stale) return;
    if (!r.ok) { tried.push(family.id); if (tried.length < 25) return next(); $("m-out").textContent = say(r.error); return; }   // not every family can hide a mistake
    $("m-eq").replaceChildren(math(family.eq.replaceAll("*", "·")));
    let over = false;
    const jobs = [];
    $("m-lines").replaceChildren(...r.lines.map((l, i) => {
      const m = h("span", { class: "m" }); pretty(m, l.math); if (l.tex) jobs.push({ el: m, tex: l.tex });
      const b = h("button", { type: "button", onclick: () => {
        if (over) return;
        const out = $("m-out");
        if (i !== r.wrong) { out.className = "out verdict bad"; out.textContent = i < r.wrong ? `Line ${i + 1} is right.` : `Line ${i + 1} follows from the lines above it. The mistake comes earlier.`; return; }
        over = true;
        b.classList.add("is-wrong");
        out.className = "out verdict good";
        out.replaceChildren(h("b", {}, `Yes, line ${i + 1}. `), r.why, " The right line: ", math(r.right, r.rightTex));
        for (const o of $("m-lines").querySelectorAll("button")) o.disabled = true;
      } }, h("span", { class: "t" }, `${i + 1}. ${l.title}`), m);
      return h("li", {}, b);
    }));
    typeset(jobs);
  }
  return { next };
})();
$("m-next").addEventListener("click", () => mistake.next());

// ---------- predict first: sketch a trajectory, then compare ----------
const sketch = (() => {
  let live, family, line = [], result = null, drawing = false, turtle = null;
  const el = $("s-graph");
  const overlay = (ctx, W, H, l) => {
    const { X, Y } = l.scales(W, H);
    if (result?.trajectory) paintCurves(ctx, W, H, l.view, [result.trajectory], css("--ort"), 3);
    if (line.length > 1) {   // after the check each piece is coloured by how far it is off
      ctx.lineWidth = 5; ctx.lineCap = "round";
      for (let i = 1; i < line.length; i++) {
        const off = result?.off?.[i - 1];
        ctx.strokeStyle = !result ? css("--race-1") : off === null || off === undefined ? css("--axis") : off < 5 ? css("--race-2") : off < 15 ? css("--race-1") : css("--bad");
        ctx.beginPath(); ctx.moveTo(X(line[i - 1][0]), Y(line[i - 1][1])); ctx.lineTo(X(line[i][0]), Y(line[i][1])); ctx.stroke();
      }
    }
    if (turtle) { const x = X(turtle.x), y = Y(turtle.y), a = turtle.a; dot(ctx, x, y, 6, css("--axis")); ctx.strokeStyle = css("--axis"); ctx.lineWidth = 2; ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x + 18 * Math.cos(a), y - 18 * Math.sin(a)); ctx.stroke(); }
  };
  async function next() {
    family = random(GOOD, family); line = []; result = null; turtle = null;
    $("s-eq").replaceChildren(math(family.eq.replaceAll("*", "·")));
    $("s-out").className = "out"; $("s-out").textContent = "";
    live ||= new Live(engine, el, { only: () => ({ family: true, ortho: false }), overlay });
    await live.show(inputsOf(family), "sketch");
  }
  // points at equal distances along the drawn line: a hand draws fast here and slowly there
  function even(p, n) {
    const at = [0]; for (let i = 1; i < p.length; i++) at.push(at[i - 1] + Math.hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]));
    const L = at.at(-1), out = []; let j = 0;
    if (!(L > 0)) return [];
    for (let i = 0; i <= n; i++) { const s = L * i / n; while (j < p.length - 2 && at[j + 1] < s) j++; const t = at[j + 1] > at[j] ? (s - at[j]) / (at[j + 1] - at[j]) : 0; out.push([p[j][0] + t * (p[j + 1][0] - p[j][0]), p[j][1] + t * (p[j + 1][1] - p[j][1])]); }
    return out;
  }
  async function compare() {
    const v = live.view, unit = Math.min(v[1] - v[0], v[3] - v[2]);
    let length = 0; for (let i = 1; i < line.length; i++) length += Math.hypot(line[i][0] - line[i - 1][0], line[i][1] - line[i - 1][1]);
    const out = $("s-out");
    if (length < unit / 10) { out.className = "out verdict bad"; out.textContent = "That line is too short to judge. Draw a longer one."; line = []; live.draw(); return; }
    line = even(line, Math.max(6, Math.min(60, Math.round(length / unit * 30))));
    const r = await engine.ask("sketch", { ...live.fields(), pts: line.map(([x, y]) => `${x.toPrecision(6)} ${y.toPrecision(6)}`).join(";") }, "sketch");
    if (r.stale) return;
    if (!r.ok) { out.className = "out verdict bad"; out.textContent = say(r.error); return; }
    result = r; live.draw();
    out.className = "out verdict " + (r.mean < 15 ? "good" : "bad");
    out.replaceChildren(h("b", { class: "score" }, `${r.mean.toFixed(1)}° off on average`), h("br"), `Largest difference ${r.worst.toFixed(0)}°. Blue pieces are within 5°, gold within 15°, red further away. The green curve is the trajectory through the middle of your line.`);
  }
  el.addEventListener("pointerdown", (e) => { if (!live?.view) return; el.setPointerCapture(e.pointerId); drawing = true; result = null; turtle = null; line = [live.at(e)]; $("s-out").className = "out"; $("s-out").textContent = ""; live.draw(); });
  el.addEventListener("pointermove", (e) => { if (!drawing) return; for (const q of e.getCoalescedEvents?.() || [e]) line.push(live.at(q)); if (line.length > 3000) line = line.filter((_, i) => i % 2 === 0); live.draw(); });
  el.addEventListener("pointerup", () => { if (drawing) { drawing = false; compare(); } });
  el.addEventListener("pointercancel", () => { drawing = false; });
  // the keyboard steers a pen: left and right turn it, up moves it, Enter compares, Escape starts again
  el.addEventListener("keydown", (e) => {
    if (!live?.view || !["ArrowLeft", "ArrowRight", "ArrowUp", "Enter", "Escape"].includes(e.key)) return;
    e.preventDefault();
    const v = live.view, unit = Math.min(v[1] - v[0], v[3] - v[2]) / 60;
    if (e.key === "Enter") { if (line.length > 1) compare(); return; }
    if (!turtle || result || e.key === "Escape") { turtle = { x: v[0] + 0.65 * (v[1] - v[0]), y: v[2] + 0.68 * (v[3] - v[2]), a: 0 }; line = [[turtle.x, turtle.y]]; result = null; $("s-out").className = "out"; }
    if (e.key === "ArrowLeft") turtle.a += Math.PI / 24;
    if (e.key === "ArrowRight") turtle.a -= Math.PI / 24;
    if (e.key === "ArrowUp") { turtle.x += unit * Math.cos(turtle.a); turtle.y += unit * Math.sin(turtle.a); line.push([turtle.x, turtle.y]); }
    $("s-out").textContent = `Pen at (${turtle.x.toFixed(2)}, ${turtle.y.toFixed(2)}), direction ${((Math.round(turtle.a * 180 / Math.PI) % 360) + 360) % 360}°.`;
    live.draw();
  });
  return { next };
})();
$("s-next").addEventListener("click", () => sketch.next());

// ---------- the mystery curve of the day: only the trajectories are shown, the family is asked ----------
const mystery = (() => {
  let live, family, today, found = false, used = 0;
  // the same family for everyone on one day (UTC). The list is walked in steps of 7, so neighbours in the gallery are far apart.
  const pick = (day) => GOOD[(day * 7 + 3) % GOOD.length];
  async function open() {
    const now = Date.now(); today = new Date(now).toISOString().slice(0, 10); family = pick(Math.floor(now / 86400000));
    $("y-day").textContent = new Date(now).toLocaleDateString("en-GB", { day: "numeric", month: "long", year: "numeric", timeZone: "UTC" });
    live = new Live(engine, $("y-graph"), { only: () => ({ family: found, ortho: true }) });
    const r = await live.show(inputsOf(family));
    if (!r.ok) { $("y-out").textContent = say(r.error); return; }
    if (done().days.includes(today)) reveal("You found this one already today. ");
  }
  function reveal(words) {
    found = true; live.draw();
    const out = $("y-out"); out.className = "out verdict good";
    out.replaceChildren(h("b", {}, words), family.name + ": ", math(family.eq.replaceAll("*", "·")), ". The next curve comes at midnight UTC.");
    $("y-hint").disabled = true;
  }
  const HINTS = [() => `It belongs to the group "${family.group}".`, () => (family.type === "polar" ? "Write it in polar form: r and t." : "Write it with x and y."), () => family.note,
    () => { const c = live.result.closedForm; return h("span", {}, "The green curves are ", math(shortAnswer(c), shortTex(live.result.closedFormTex)), ". Work backwards: their trajectories are the family."); }];
  $("y-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    if (found || !family) return;
    const r = await engine.ask("answer", { ...toFields(inputsOf(family), null), answer: $("y-in").value }), out = $("y-out");
    if (!r.ok) { out.className = "out verdict bad"; out.textContent = say(r.error); return; }
    if (r.code === "family") { markDone("days", today); showDone(); reveal("Found. "); return; }
    out.className = "out verdict bad";
    out.textContent = r.right ? "Those are the green curves themselves. Which family do they cross at right angles?" : r.code === "no-constant" ? "Your equation is a single curve. Put a parameter such as c in it." : "Not this family. Look at how steep the green curves are, and turn that by 90 degrees.";
  });
  $("y-hint").addEventListener("click", () => {
    if (!live?.result || used >= HINTS.length) return;
    $("y-hints").append(h("li", {}, HINTS[used++]()));
    if (used === HINTS.length) $("y-hint").disabled = true;
  });
  return { open };
})();

engine.ready.catch((e) => { $("engine-note").hidden = false; $("engine-note").textContent = e.message; });
addEventListener("hashchange", route);
showDone();
route();
