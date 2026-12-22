// tools.js - the tools under the graph: a clicked point, the swept parameter, slope field, isoclines, envelope,
// method race and the sound of a curve. Each tool asks the C++ engine and draws the points it returns.
import { css, dot, paintCurves, scales, Canvas } from "./plot.js";
import { pretty, typeset } from "./math.js";
import { h } from "./shell.js";

const num = (v, d = 4) => (v === null || !isFinite(v) ? "undefined" : String(+Number(v).toPrecision(d)).replace("-", "−"));
const slope = ([dx, dy]) => (dx === null ? "undefined" : Math.abs(dx) < 1e-9 ? "vertical" : num(dy / dx));
const RUNS = { Euler: "--race-1", Midpoint: "--race-2", RK4: "--race-3" };

export function createTools(app) {
  const { $, engine } = app;
  const on = { point: false, field: false, iso: false, envelope: false, race: false, hear: false };
  const panel = $("explore");
  let point = null, field = null, fieldView = "", envelope = null, race = null, swept = null, sound = null, fieldTimer = 0, raceShare = 1, chart = null;

  const button = (name) => document.querySelector(`[data-tool="${name}"]`);
  const box = (name) => { let b = $("tool-" + name); if (!b) { b = h("section", { id: "tool-" + name, class: "tool", "aria-label": button(name).textContent }); panel.append(b); } return b; };
  const problem = (name, r) => { if (!r.stale) box(name).replaceChildren(h("p", { class: "help bad" }, r.error)); };

  function set(name, value) {
    on[name] = value;
    button(name).setAttribute("aria-pressed", value);
    if (!value) $("tool-" + name)?.remove();
    panel.hidden = !panel.childElementCount;
  }

  async function toggle(name) {
    const value = !on[name];
    set(name, value);
    if (!value) {
      if (name === "point") point = null;
      if (name === "envelope") envelope = null;
      if (name === "race") { race = null; chart = null; }
      if (name === "hear") stopSound();
      app.redraw();
      return;
    }
    await app.flat();
    await run[name]();
    panel.hidden = !panel.childElementCount;
  }

  // ---------- a point: the curves through it, both tangents and the angle ----------
  async function askPoint(x, y) {
    const r = await engine.ask("through", { ...app.fields(), x, y }, "point");
    if (r.stale || !on.point) return;
    const out = $("point-out");
    if (!r.ok) { point = null; out.replaceChildren(h("p", { class: "help bad" }, r.error.replace("Invalid information: ", ""))); app.redraw(); return; }
    point = r;
    out.replaceChildren(...r.members.map((m) => {
      const c = app.inputs().param;
      const line = h("ul", { class: "facts" },
        h("li", {}, "Curve of the family: ", h("b", {}, `${c} = ${num(m.c)}`), `, slope ${slope(m.familyTangent)}`),
        h("li", {}, "Trajectory: ", m.k === undefined || m.k === null ? "traced with RK4" : h("b", {}, `k = ${num(m.k)}`), m.trajectory ? `, slope ${slope(m.trajectoryTangent)}` : ". It could not be traced from here."),
        m.angle === null ? null : h("li", {}, "Angle measured between the two drawn curves: ", h("b", {}, num(m.angle, 6) + "°"), r.wanted === 90 ? "" : ` (wanted: ${r.wanted}°)`));
      return line;
    }));
    if (r.members.length > 1) out.prepend(h("p", { class: "help" }, `${r.members.length} curves of the family pass through this point.`));
    app.redraw();
    if (on.race) run.race();
    if (on.hear) run.hear();
  }
  function pointPanel() {
    const b = box("point"), field = (id, label) => h("div", {}, h("label", { for: id }, label), h("input", { id, class: "r-input", type: "text", inputmode: "decimal", maxlength: 40 }));
    if (!$("point-x")) {
      const form = h("form", { class: "row", novalidate: true, onsubmit: (e) => { e.preventDefault(); askPoint($("point-x").value, $("point-y").value); } },
        field("point-x", "x"), field("point-y", "y"), h("button", { class: "r-btn r-btn--quiet small-btn", type: "submit" }, "Show"));
      b.append(h("h2", {}, "Curves through a point"), h("p", { class: "help" }, "Click the flat graph, or type a point. A click near a crossing takes the crossing."), form, h("div", { id: "point-out", "aria-live": "polite" }));
    }
  }
  async function showPoint(x, y, clicked) {
    if (!on.point) { set("point", true); }
    pointPanel();
    panel.hidden = false;
    if (clicked) {   // snap to a crossing the engine has already measured
      const [W, H] = app.size(), { X, Y } = scales(app.view(), W, H), mk = app.data().check.marks || [];
      let best = 14;
      const px = X(x), py = Y(y);
      for (let i = 0; i + 3 < mk.length; i += 4) { const d = Math.hypot(X(mk[i]) - px, Y(mk[i + 1]) - py); if (d < best) { best = d; x = mk[i]; y = mk[i + 1]; } }
    }
    if (clicked) { $("point-x").value = +x.toPrecision(6); $("point-y").value = +y.toPrecision(6); }
    await askPoint(+x.toPrecision(10), +y.toPrecision(10));
  }
  // a start for the tools that need a point and have none: a crossing with a right-angle mark, or the middle of a trajectory
  function defaultPoint() {
    const mk = app.data().check.marks || [], k = 4 * Math.floor(mk.length / 8);
    if (mk.length) return [mk[k], mk[k + 1]];
    const v = app.view(), inside = (p, i) => p[i] > v[0] && p[i] < v[1] && p[i + 1] > v[2] && p[i + 1] < v[3];
    for (const t of app.data().ortho) {
      const at = []; for (let i = 0; i < t.pts.length; i += 2) if (inside(t.pts, i)) at.push(i);
      if (at.length > 20) { const i = at[at.length >> 1]; return [t.pts[i], t.pts[i + 1]]; }
    }
    return [(v[0] * 2 + v[1]) / 3, (v[2] + v[3] * 2) / 3];
  }
  const here = () => (point ? [point.x, point.y] : defaultPoint());

  // ---------- slope field and isoclines ----------
  async function askField() {
    const v = app.view(); fieldView = v.join();
    const r = await engine.ask("field", { ...app.fields(), across: app.size()[0] < 500 ? 16 : 26 }, "field");
    if (r.stale) return;
    if (!r.ok) { field = null; problem(on.field ? "field" : "iso", r); return; }
    field = r;
    if (on.field) box("field").replaceChildren(h("h2", {}, "Slope field"), h("p", { class: "help" }, "Each short line shows the direction at its middle: thin for the family, thick for the trajectories. A curve follows the lines it passes."));
    if (on.iso) box("iso").replaceChildren(h("h2", {}, "Isoclines"), h("p", { class: "help" }, r.hasIsoclines ? "Along a dashed line, every curve of the family has the same slope, written beside it." : "Isoclines need one curve through each point. Here several curves can pass through one point, so there is no single slope to follow."));
    app.redraw();
  }

  // ---------- envelope ----------
  async function askEnvelope() {
    const r = await engine.ask("envelope", app.fields(), "envelope");
    if (r.stale || !on.envelope) return;
    if (!r.ok) { problem("envelope", r); return; }
    envelope = r;
    const b = box("envelope"), jobs = [];
    b.replaceChildren(h("h2", {}, "Envelope"));
    if (!r.found) b.append(h("p", { class: "help" }, r.why));
    else {
      b.append(h("p", { class: "help" }, "The envelope touches every curve of the family. It also solves the family's own differential equation. When no value of " + app.inputs().param + " gives it, it is called a singular solution."));
      const ol = h("ol", { class: "mini-steps" });
      for (const s of r.steps) { const m = h("span", { class: "m" }); pretty(m, s.math); if (s.tex) jobs.push({ el: m, tex: s.tex, say: s.say }); ol.append(h("li", {}, h("span", { class: "t" }, s.title), m)); }
      b.append(ol);
      typeset(jobs, () => envelope === r);
    }
    app.redraw();
  }

  // ---------- method race ----------
  let raceStep = 0, raceBack = false;
  async function askRace(animate) {
    const [x, y] = here(), v = app.view(), size = Math.min(v[1] - v[0], v[3] - v[2]);
    const step = raceStep || size / 30;
    const r = await engine.ask("race", { ...app.fields(), x: +x.toPrecision(10), y: +y.toPrecision(10), h: +step.toPrecision(6), steps: 40, back: raceBack ? 1 : "" }, "race");
    if (r.stale || !on.race) return;
    const b = box("race");
    if (!$("race-h")) {
      b.replaceChildren(h("h2", {}, "Method race"),
        h("p", { class: "help" }, "Three methods follow the same trajectory with the same large step. The dashed line is RK4 with 64 small steps for each large one."),
        h("div", { class: "row" },
          h("div", { class: "grow" }, h("label", { for: "race-h", id: "race-h-label" }), h("input", { id: "race-h", type: "range", min: size / 60, max: size / 5, step: size / 600, value: step, oninput: (e) => { raceStep = +e.target.value; askRace(false); } })),
          h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", onclick: () => askRace(true) }, "Race"),
          h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", onclick: () => { raceBack = !raceBack; askRace(true); } }, "Other way")),
        h("div", { id: "race-out" }));
    }
    $("race-h-label").textContent = `Step length h = ${num(step, 3)}`;
    const out = $("race-out");
    if (!r.ok) { race = null; out.replaceChildren(h("p", { class: "help bad" }, r.error.replace("Invalid information: ", ""))); app.redraw(); return; }
    race = r;
    const cv = h("canvas", { class: "chart", role: "img", "aria-label": "Error of each method after every step, on a logarithmic scale" });
    const cell = (t) => h("td", {}, t), power = (v) => (v === null ? "—" : v === 0 || v >= 0.01 && v < 1000 ? num(v, 2) : Number(v).toExponential(1).replace("e", " · 10^").replace("^-", "^(−").replace(/(\(−\d+)$/, "$1)").replace("+", ""));
    const small = (v) => { const s = h("span", {}); pretty(s, power(v)); return s; };
    out.replaceChildren(cv, h("div", { class: "scroll", tabindex: 0, role: "group", "aria-label": "Results of the race" }, h("table", {},
      h("thead", {}, h("tr", {}, ...["Method", "Slopes per step", "Error at the end", "With half the step", "Measured order"].map((t) => h("th", { scope: "col" }, t)))),
      h("tbody", {}, ...r.runs.map((m) => h("tr", {}, h("th", { scope: "row" }, h("i", { class: "key " + m.name.toLowerCase() }), m.name + (m.stopped ? " (stopped)" : "")),
        cell(m.slopesPerStep), cell(small(m.finalError)), cell(small(m.halfStepError)), cell(m.measuredOrder === null ? "—" : `${num(m.measuredOrder, 2)} (theory: ${m.order})`)))))),
      h("p", { class: "help" }, `The adaptive method (orders 5 and 4) needs ${r.adaptive.steps} steps for the whole trajectory, refuses ${r.adaptive.refused}, and estimates its error as ${Number(r.adaptive.estimate).toExponential(1)}.`));
    chart = new Canvas(cv, paintChart);
    if (animate && !app.still()) {
      const t0 = performance.now(), go = (t) => { if (race !== r) return; raceShare = Math.min(1, (t - t0) / 2600); app.redraw(); chart?.draw(); if (raceShare < 1) requestAnimationFrame(go); };
      requestAnimationFrame(go);
    } else { raceShare = 1; app.redraw(); }
  }
  function paintChart(ctx, W, H) {   // the error (log scale) against the length of the trajectory
    ctx.fillStyle = css("--plot-bg"); ctx.fillRect(0, 0, W, H);
    if (!race) return;
    const L = 46, B = 24, all = race.runs.flatMap((r) => r.error).filter((e) => e > 1e-14);
    if (!all.length) return;
    const lo = Math.floor(Math.log10(Math.min(...all))), hi = Math.ceil(Math.log10(Math.max(...all))), n = race.reference.length / 2 - 1;
    const X = (i) => L + i / n * (W - L - 10), Y = (e) => 8 + (hi - Math.log10(Math.max(e, 10 ** lo))) / Math.max(1, hi - lo) * (H - B - 12);
    ctx.font = "11px " + css("--r-mono"); ctx.fillStyle = css("--label"); ctx.textAlign = "right"; ctx.textBaseline = "middle";
    ctx.strokeStyle = css("--grid-major"); ctx.lineWidth = 1; ctx.beginPath();
    const every = Math.max(1, Math.ceil((hi - lo) / 5));
    for (let e = lo; e <= hi; e += every) { const y = Math.round(Y(10 ** e)) + .5; ctx.moveTo(L, y); ctx.lineTo(W - 10, y); ctx.fillText("1e" + e, L - 6, y); }
    ctx.stroke();
    ctx.textAlign = "center"; ctx.textBaseline = "bottom"; ctx.fillText(`length along the curve (0 to ${num(n * race.h, 3)})`, (L + W) / 2, H - 2);
    for (const r of race.runs) {
      ctx.strokeStyle = css(RUNS[r.name]); ctx.lineWidth = 2; ctx.beginPath();
      const m = Math.floor((r.error.length - 1) * raceShare);
      for (let i = 1; i <= m; i++) i === 1 ? ctx.moveTo(X(1), Y(r.error[1])) : ctx.lineTo(X(i), Y(r.error[i]));
      ctx.stroke();
    }
  }

  // ---------- sound: pitch follows height, left and right follow x ----------
  function soundCurve() {
    const own = point?.members[0]?.trajectory;
    if (own) return own.pts;
    const v = app.view(); let best = [], most = 0;
    for (const t of app.data().ortho) { let k = 0; for (let i = 0; i < t.pts.length; i += 2) k += t.pts[i] > v[0] && t.pts[i] < v[1] && t.pts[i + 1] > v[2] && t.pts[i + 1] < v[3]; if (k > most) { most = k; best = t.pts; } }
    return best;
  }
  function visible(pts) {   // the longest stretch inside the view
    const v = app.view(); let run = [], best = [];
    for (let i = 0; i < pts.length; i += 2) { if (pts[i] >= v[0] && pts[i] <= v[1] && pts[i + 1] >= v[2] && pts[i + 1] <= v[3]) run.push([pts[i], pts[i + 1]]); else { if (run.length > best.length) best = run; run = []; } }
    return run.length > best.length ? run : best;
  }
  function describe(p) {
    const say = (q) => `(${num(q[0], 3)}, ${num(q[1], 3)})`, first = p[0], last = p.at(-1);
    const top = p.reduce((a, b) => (b[1] > a[1] ? b : a)), low = p.reduce((a, b) => (b[1] < a[1] ? b : a));
    const closed = p.length > 8 && Math.hypot(first[0] - last[0], first[1] - last[1]) < 1e-6 * (1 + Math.abs(first[0]));
    return (closed ? `A closed curve that starts and ends at ${say(first)}.` : `The curve runs from ${say(first)} to ${say(last)}.`) + ` It is highest at ${say(top)} and lowest at ${say(low)}.`;
  }
  function stopSound() { if (sound) { try { sound.osc.stop(); sound.audio.close(); } catch { /* already over */ } sound = null; app.redraw(); } const b = $("hear-play"); if (b) b.textContent = "Play"; }
  function playSound() {
    if (sound) { stopSound(); return; }
    const p = visible(soundCurve()), v = app.view();
    if (p.length < 4) return;
    const Audio = window.AudioContext || window.webkitAudioContext;
    if (!Audio) { $("hear-out").textContent = "This browser cannot play sound from a page. " + $("hear-out").textContent; return; }
    const audio = new Audio(), osc = audio.createOscillator(), gain = audio.createGain(), pan = audio.createStereoPanner ? audio.createStereoPanner() : null;
    const T = 5, N = Math.min(300, p.length), t0 = audio.currentTime + 0.05;
    osc.type = "triangle";
    for (let i = 0; i < N; i++) {
      const q = p[Math.round(i * (p.length - 1) / (N - 1))], t = t0 + i / (N - 1) * T;
      osc.frequency.linearRampToValueAtTime(180 * 2 ** (3 * (q[1] - v[2]) / (v[3] - v[2])), t);   // three octaves from bottom to top
      pan?.pan.linearRampToValueAtTime(Math.max(-1, Math.min(1, 2 * (q[0] - v[0]) / (v[1] - v[0]) - 1)), t);
    }
    gain.gain.setValueAtTime(0, t0); gain.gain.linearRampToValueAtTime(0.18, t0 + 0.08); gain.gain.setValueAtTime(0.18, t0 + T - 0.1); gain.gain.linearRampToValueAtTime(0, t0 + T);
    osc.connect(gain); (pan ? gain.connect(pan) : gain).connect(audio.destination);
    osc.start(t0); osc.stop(t0 + T);
    const own = sound = { audio, osc, p, t0, T };
    osc.onended = () => { if (sound === own) stopSound(); };
    $("hear-play").textContent = "Stop";
    const go = () => { if (sound !== own) return; app.redraw(); requestAnimationFrame(go); };
    go();
  }

  const run = {
    point: async () => { pointPanel(); const [x, y] = defaultPoint(); $("point-x").value = +x.toPrecision(4); $("point-y").value = +y.toPrecision(4); await askPoint(+x.toPrecision(4), +y.toPrecision(4)); },
    field: askField, iso: askField, envelope: askEnvelope, race: () => askRace(true),
    hear: async () => {
      stopSound();
      const p = visible(soundCurve());
      box("hear").replaceChildren(h("h2", {}, "Hear a trajectory"), h("p", { class: "help" }, "High notes are high on the graph; left and right are left and right. " + (point ? "This is the trajectory through your point." : "This is the longest trajectory on screen. Click a point to choose another.")),
        p.length < 4 ? h("p", { class: "help bad" }, "No trajectory is on screen.") : h("div", { class: "row" }, h("button", { type: "button", id: "hear-play", class: "r-btn r-btn--quiet small-btn", onclick: playSound }, "Play")),
        h("p", { id: "hear-out" }, p.length < 4 ? "" : describe(p)));
    },
  };

  async function sweep(value) {   // drag the parameter: one curve of the family moves
    if (value === null) { swept = null; $("sweep-off").hidden = true; $("sweep-value").textContent = ""; app.redraw(); return; }
    await app.flat();
    $("sweep-value").textContent = `${app.inputs().param} = ${num(value, 3)}`;
    $("sweep-off").hidden = false;
    const r = await engine.ask("member", { ...app.fields(), value: +value.toPrecision(8) }, "sweep");
    if (r.stale) return;
    if (r.ok) swept = r; else app.status("bad", r.error);
    app.redraw();
  }

  function newResult(isNew) {
    if (isNew) {
      point = null; race = null; swept = null; envelope = null; field = null; raceStep = 0; stopSound();
      const all = app.data().family.map((f) => f.c).filter(isFinite), s = $("sweep"); let lo = Math.min(...all), hi = Math.max(...all);
      if (!(hi > lo)) { lo -= 1; hi += 1; }
      s.min = lo; s.max = hi; s.step = (hi - lo) / 200; s.value = lo;
      $("sweep-name").textContent = "Drag " + app.inputs().param; $("sweep-value").textContent = ""; $("sweep-off").hidden = true;
      for (const name of Object.keys(on)) $("tool-" + name)?.remove();
      for (const name of Object.keys(on)) if (on[name] && !(name === "iso" && on.field)) run[name]();
    } else if (on.envelope) run.envelope();
    fieldView = "";
  }

  // ---------- drawing ----------
  function paintUnder(ctx, W, H) {
    const view = app.view();
    if ((on.field || on.iso) && fieldView !== view.join()) { clearTimeout(fieldTimer); fieldTimer = setTimeout(askField, 200); }
    if (!field) return;
    const { X, Y, sx } = scales(view, W, H);
    if (on.iso) {
      ctx.lineCap = "round"; ctx.font = "12px " + css("--r-mono");
      for (const l of field.isoclines) {
        ctx.strokeStyle = css("--axis"); ctx.lineWidth = 1.2; ctx.beginPath();
        let len = 0;
        for (let i = 2; i < l.pts.length; i += 2) {
          const ax = X(l.pts[i - 2]), ay = Y(l.pts[i - 1]), bx = X(l.pts[i]), by = Y(l.pts[i + 1]);
          if (Math.floor(len / 6) % 2 === 0) { ctx.moveTo(ax, ay); ctx.lineTo(bx, by); }
          len += Math.hypot(bx - ax, by - ay);
        }
        ctx.stroke();
        const at = 2 * Math.floor(l.pts.length / 2 * 0.72), lx = X(l.pts[at]), ly = Y(l.pts[at + 1]);
        if (len > 60 && lx > 20 && lx < W - 40 && ly > 14 && ly < H - 10) {
          const label = l.slope === "vertical" ? "vertical" : "slope " + l.slope.replace("-", "−"), w = ctx.measureText ? ctx.measureText(label).width : label.length * 7;
          ctx.fillStyle = css("--plot-bg"); ctx.fillRect(lx - w / 2 - 3, ly - 8, w + 6, 16);
          ctx.fillStyle = css("--label"); ctx.textAlign = "center"; ctx.textBaseline = "middle"; ctx.fillText(label, lx, ly);
        }
      }
    }
    if (on.field) {
      const m = field.marks, len = Math.min(13, sx * (view[1] - view[0]) / 70);
      const part = (k, color, width, s) => { ctx.strokeStyle = color; ctx.lineWidth = width; ctx.beginPath(); for (let i = 0; i < m.length; i += 6) { const x = X(m[i]), y = Y(m[i + 1]), dx = m[i + k] * s, dy = -m[i + k + 1] * s; ctx.moveTo(x - dx, y - dy); ctx.lineTo(x + dx, y + dy); } ctx.stroke(); };
      ctx.lineCap = "butt"; ctx.globalAlpha = 0.6;
      part(2, app.colors().family, 1.1, len); part(4, app.colors().ortho, 2.2, len * 0.7);
      ctx.globalAlpha = 1;
    }
  }
  function label(ctx, text, x, y, W, H) {
    ctx.font = "13px " + css("--r-mono");
    const w = ctx.measureText ? ctx.measureText(text).width : text.length * 7.8, lx = Math.min(Math.max(x, 4), W - w - 12), ly = Math.min(Math.max(y, 14), H - 14);
    ctx.fillStyle = css("--plot-bg"); ctx.fillRect(lx, ly - 11, w + 8, 22);
    ctx.fillStyle = css("--axis"); ctx.textAlign = "left"; ctx.textBaseline = "middle"; ctx.fillText(text, lx + 4, ly);
  }
  function paint(ctx, W, H) {
    const view = app.view(), { X, Y } = scales(view, W, H), c = app.colors();
    if (on.envelope && envelope?.found) paintCurves(ctx, W, H, view, envelope.curves, css("--race-1"), 4);
    if (swept) {
      paintCurves(ctx, W, H, view, swept.family, c.family, 4.5);
      label(ctx, `${app.inputs().param} = ${num(swept.c, 3)}`, 10, 20, W, H);
    }
    if (on.point && point) {
      for (const m of point.members) { paintCurves(ctx, W, H, view, m.family, c.family, 3.6); if (m.trajectory) paintCurves(ctx, W, H, view, [m.trajectory], c.ortho, 4.6); }
      const px = X(point.x), py = Y(point.y), m = point.members[0], len = 64;
      if (m.angle !== null && m.familyTangent[0] !== null) {
        const line = ([dx, dy]) => { ctx.strokeStyle = css("--axis"); ctx.lineWidth = 1.6; ctx.beginPath(); ctx.moveTo(px - dx * len, py + dy * len); ctx.lineTo(px + dx * len, py - dy * len); ctx.stroke(); };
        line(m.familyTangent); line(m.trajectoryTangent);
        const a = Math.atan2(m.familyTangent[1], m.familyTangent[0]), span = m.angle * Math.PI / 180;
        ctx.strokeStyle = css("--race-1"); ctx.lineWidth = 2.4; ctx.beginPath();
        for (let i = 0; i <= 24; i++) { const t = a + span * i / 24, x = px + 26 * Math.cos(t), y = py - 26 * Math.sin(t); i ? ctx.lineTo(x, y) : ctx.moveTo(x, y); }
        ctx.stroke();
        const mid = a + span / 2;
        label(ctx, m.angle.toFixed(2) + "°", px + 40 * Math.cos(mid) - (Math.cos(mid) < 0 ? 62 : 0), py - 40 * Math.sin(mid), W, H);
      }
      dot(ctx, px, py, 5, css("--axis"));
    }
    if (on.race && race) {
      paintCurves(ctx, W, H, view, dashes(race.reference), css("--axis"), 1.6);
      for (const r of race.runs) {
        const keep = Math.max(2, Math.floor(r.pts.length / 2 * raceShare)), p = r.pts.slice(0, 2 * keep);
        paintCurves(ctx, W, H, view, [{ pts: p }], css(RUNS[r.name]), 2.6);
        for (let i = 0; i < p.length; i += 2) dot(ctx, X(p[i]), Y(p[i + 1]), 2.6, css(RUNS[r.name]));
      }
    }
    if (sound) {
      const t = (sound.audio.currentTime - sound.t0) / sound.T, q = sound.p[Math.round(Math.max(0, Math.min(1, t)) * (sound.p.length - 1))];
      dot(ctx, X(q[0]), Y(q[1]), 8, css("--race-1"));
    }
  }
  const dashes = (p) => { const out = []; for (let i = 0; i + 3 < p.length; i += 2) out.push({ pts: [p[i], p[i + 1], (p[i] + p[i + 2]) / 2, (p[i + 1] + p[i + 3]) / 2] }); return out; };

  addEventListener("themechange", () => chart?.draw());
  newResult(true);
  return { toggle, point: showPoint, sweep, newResult, paint, paintUnder, quiet: () => !!swept || (on.point && !!point) || (on.race && !!race) };
}
