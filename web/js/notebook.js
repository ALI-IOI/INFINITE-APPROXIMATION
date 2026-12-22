// notebook.js - the graphs saved in this browser: rename, note, open, delete, and a file to carry them to another device.
import { Engine } from "./engine.js";
import { Live, say } from "./live.js";
import { pretty } from "./math.js";
import { h } from "./shell.js";
import { toParams } from "./state.js";
import { bring, change, FULL, LIMIT, list, MAX_FILE, onOtherTab, putBack, take, toFile } from "./store.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
let all = [], removed = null;

function tell(words, bad) { $("told").className = bad ? "help bad" : "help"; $("told").textContent = words; }
const watch = new IntersectionObserver((es) => {
  for (const e of es) if (e.isIntersecting) {
    watch.unobserve(e.target);
    const g = all.find((o) => "n-" + o.id === e.target.id); if (!g) continue;
    new Live(engine, e.target.querySelector("canvas"), { small: true }).show({ ...g.inp, traj: "8" }).then((r) => { if (r && !r.ok) e.target.querySelector(".state").textContent = say(r.error); });
  }
}, { rootMargin: "300px" });

// Shows the notebook as it is saved now. Cards that are already on the page stay, so a picture is drawn once and a field
// that is being typed in keeps its text.
function show() {
  all = list();
  $("empty").hidden = !!all.length;
  for (const id of ["export", "clear"]) $(id).disabled = !all.length;
  $("size").textContent = all.length ? `${all.length} of at most ${LIMIT} graphs.` : "";
  const place = $("saved"), ids = new Set(all.map((g) => "n-" + g.id));
  for (const li of [...place.children]) if (!ids.has(li.id)) li.remove();
  all.forEach((g, i) => {
    const li = $("n-" + g.id) || card(g);
    if (place.children[i] !== li) place.insertBefore(li, place.children[i] || null);
    for (const key of ["name", "note"]) { const box = $(`${key}-${g.id}`); if (box !== document.activeElement) box.value = g[key]; }
    li.querySelector("a").setAttribute("aria-label", `Open in the tool: ${g.name}`);
    li.querySelector("button").setAttribute("aria-label", `Delete ${g.name}`);
  });
}
function card(g) {
  const eq = h("p", { class: "eq-line" }); pretty(eq, g.inp.eq.replaceAll("*", "·"));
  const li = h("li", { class: "r-card", id: "n-" + g.id }, h("canvas", { role: "img", "aria-label": `Graph of ${g.inp.eq}` }), h("div", {}, eq,
    h("p", { class: "help state" }, `${g.inp.param} = ${g.inp.c}` + (g.inp.angle !== "90" ? `, crossing angle ${g.inp.angle}°` : "") + (g.made ? `, saved ${g.made}` : "")),
    h("label", { for: "name-" + g.id }, "Name"), h("input", { type: "text", id: "name-" + g.id, class: "r-input", maxlength: 80, onchange: (e) => edit(g.id, { name: e.target.value }, "Name saved.") }),
    h("label", { for: "note-" + g.id }, "Note"), h("textarea", { id: "note-" + g.id, class: "r-input", rows: 3, maxlength: 2000, onchange: (e) => edit(g.id, { note: e.target.value }, "Note saved.") }),
    h("p", { class: "links" }, h("a", { href: "./#" + toParams(g.inp) }, "Open in the tool"),
      h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", onclick: () => remove([g.id]) }, "Delete"))));
  watch.observe(li);
  return li;
}
function edit(id, fields, words) {
  const problem = change(id, fields);
  tell(problem === "gone" ? "This graph was deleted in another tab, so the change was not saved." : problem ? FULL : words, problem);
  if (problem === "full") return;
  show();
  const saved = all.find((g) => g.id === id);
  if (saved) for (const key of Object.keys(fields)) $(`${key}-${id}`).value = saved[key];   // an empty name becomes the equation
}
function remove(ids) {
  const out = take(ids);
  if (!out) { tell(FULL, true); return; }
  removed = out; show();
  tell(ids.length > 1 ? `${out.length} graphs deleted.` : out.length ? `Deleted: ${out[0].g.name}.` : "This graph was already deleted in another tab.");
  $("undo").hidden = !out.length; if (out.length) $("undo").focus();
}
$("undo").addEventListener("click", () => {
  const n = putBack(removed), missing = removed.length - n;
  if (n < 0) { tell(FULL, true); return; }
  $("undo").hidden = true; show(); tell("Brought back." + (missing ? ` ${missing} left out: already here, or the notebook is full.` : ""));
});
$("clear").addEventListener("click", () => remove(all.map((g) => g.id)));
$("export").addEventListener("click", () => {
  const url = URL.createObjectURL(new Blob([toFile(list())], { type: "application/json" })), a = h("a", { href: url, download: "infinite-approximation-notebook.json" });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url), 10000);
});
$("import").addEventListener("change", async (e) => {
  const file = e.target.files[0]; e.target.value = "";
  if (!file) return;
  const r = file.size > MAX_FILE ? { error: "The file is too large for a notebook (at most 500 kB)." } : bring(await file.text());
  if (r.error) { tell(r.error, true); return; }
  show(); tell(`${r.added} graphs added` + (r.skipped ? `, ${r.skipped} left out (already here, not readable, or over the limit).` : "."));
});
show();
onOtherTab(show);
engine.ready.catch((e) => tell(e.message, true));
