// worksheet.js - a teacher chooses problems; the page prints them, writes the answer sheet and packs the choice into one link.
// The link holds only the title, the gallery names and the typed equations. A page opened from a link shows no answers.
import { Engine } from "./engine.js";
import { FAMILIES, byId, inputsOf } from "./families.js";
import { Live, say } from "./live.js";
import { pretty, typeset, shortAnswer, shortTex } from "./math.js";
import { h } from "./shell.js";
import { fromParams, toFields, toParams } from "./state.js";
import { pack, unpack, MOST } from "./problems.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
const GOOD = FAMILIES.filter((f) => f.practice);
let own = [], answers = new Map();

const chosen = () => [...GOOD.filter((f) => $("w-" + f.id)?.checked).map((f) => ({ id: f.id, inp: inputsOf(f) })), ...own.map((inp) => ({ inp }))];
const equation = (inp) => { const m = h("span", { class: "eq-line" }); pretty(m, inp.eq.replaceAll("*", "·")); return m; };

function sheet(set, student) {
  $("sheet-title").textContent = set.title;
  $("sheet-task").textContent = "Find the orthogonal trajectories of each family. Write down the slope of the family without its parameter, the slope of the trajectories, and the equation of the trajectories.";
  $("problems").replaceChildren(...set.items.map((p) => h("li", {}, equation(p.inp), p.inp.param !== "c" ? ` (parameter ${p.inp.param})` : "",
    student ? h("p", { class: "no-print" }, h("a", { href: "practice.html#" + (p.id ? "f=" + p.id : toParams(p.inp)) }, "Solve it here, with checks and hints")) : null,
    $("with-space").checked ? h("div", { class: "space", "aria-hidden": "true" }) : null)));
  $("sheet").hidden = !set.items.length;
}

// The engine solves every problem on the sheet once; the answers are kept while the page is open.
async function answerSheet(set) {
  const on = $("with-answers").checked && set.items.length;
  $("answers").hidden = !on;
  if (!on) return;
  const list = set.items.map((p) => { const li = h("li", {}, equation(p.inp), h("p", {}, "The engine is solving…")); return li; });
  $("answer-list").replaceChildren(...list);
  await Promise.all(set.items.map(async (p, i) => {
    const key = toParams(p.inp);
    if (!answers.has(key)) answers.set(key, await engine.ask("simulate", toFields({ ...p.inp, traj: "8" }, null, 4 / 3)));
    const r = answers.get(key), out = list[i].querySelector("p");
    if (!r.ok) { out.className = "help bad"; out.textContent = say(r.error) + " Take this problem off the sheet."; return; }
    const m = h("span", { class: "m" }), cv = h("canvas", { class: "pic", role: "img", "aria-label": "The family and its trajectories" });
    pretty(m, r.closedForm ? shortAnswer(r.closedForm) : "No closed form: the engine traces these trajectories with RK4.");
    if (r.closedForm) typeset([{ el: m, tex: shortTex(r.closedFormTex) }]);
    out.replaceChildren(m); list[i].append(cv);
    const live = new Live(engine, cv, { small: true }); live.result = r; live.view = r.view; live.draw();
  }));
}

function update() {
  const items = chosen(), title = $("title").value.trim() || "Orthogonal trajectories";
  const set = { title, items: items.slice(0, MOST) };
  $("count").textContent = !items.length ? "Choose at least one problem." : items.length > MOST ? `A sheet holds ${MOST} problems. The last ${items.length - MOST} are left out.` : `${items.length} of at most ${MOST} problems.`;
  for (const id of ["print", "copy"]) $(id).disabled = !items.length;
  const url = new URL(location.href); url.hash = pack(set);
  $("link").value = items.length ? url.href : "";
  sheet(set, false);
  answerSheet(set);
}

function builder() {
  $("builder").hidden = false;
  for (const f of GOOD) $("choose").append(h("label", { class: "tick" }, h("input", { type: "checkbox", id: "w-" + f.id, onchange: update }), h("span", {}, f.name)));
  for (const id of ["parabolas", "circles", "exponentials", "circles-y-axis"]) $("w-" + id).checked = true;   // a first sheet, ready to change
  for (const id of ["title", "with-space", "with-answers"]) $(id).addEventListener("input", update);
  $("own").addEventListener("submit", async (e) => {
    e.preventDefault();
    const eq = $("own-eq").value.trim(), type = $("own-type").value, inp = fromParams(new URLSearchParams({ eq, type, c: type === "polar" ? "1 to 3" : "-4, -2, -1, 1, 2, 4", n: "6" }).toString());
    const note = $("own-note");
    if (!inp) { note.className = "help bad"; note.textContent = "Type an equation first."; return; }
    const r = await engine.ask("simulate", toFields(inp, null, 4 / 3));
    if (!r.ok) { note.className = "help bad"; note.textContent = say(r.error); return; }
    own.push(inp); $("own-eq").value = "";
    note.className = "help"; note.textContent = r.closedForm ? "Added. The engine can solve it." : "Added. The engine finds no closed form, so a student may not find one either.";
    listOwn(); update();
  });
  $("print").addEventListener("click", () => print());
  $("copy").addEventListener("click", async () => {
    $("link").select();
    try { await navigator.clipboard.writeText($("link").value); $("copy").textContent = "Link copied"; } catch { $("copy").textContent = "Press Ctrl+C to copy"; }
    setTimeout(() => { $("copy").textContent = "Copy the link"; }, 2500);
  });
  update();
}
function listOwn() {
  $("own-list").replaceChildren(...own.map((inp, i) => h("li", {}, equation(inp), " ", h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", "aria-label": `Remove ${inp.eq}`, onclick: () => { own.splice(i, 1); listOwn(); update(); } }, "Remove"))));
}

function student(set) {
  $("student").hidden = false;
  $("page-title").textContent = "Problem set";
  $("student-print").addEventListener("click", () => print());
  sheet(set, true);
}

// On paper the pictures are light, whatever the theme on screen is.
let theme = null;
addEventListener("beforeprint", () => { theme = document.documentElement.getAttribute("data-theme"); document.documentElement.setAttribute("data-theme", "light"); dispatchEvent(new Event("themechange")); });
addEventListener("afterprint", () => { theme ? document.documentElement.setAttribute("data-theme", theme) : document.documentElement.removeAttribute("data-theme"); dispatchEvent(new Event("themechange")); });

const link = location.hash.slice(1), set = link ? unpack(link, byId, inputsOf) : null;
if (set) student(set);
else { if (link) { $("engine-note").hidden = false; $("engine-note").textContent = "This link holds no problem set that can be read. You can make a new one here."; } builder(); }
addEventListener("hashchange", () => location.reload());
engine.ready.catch((e) => { $("engine-note").hidden = false; $("engine-note").textContent = e.message; });
