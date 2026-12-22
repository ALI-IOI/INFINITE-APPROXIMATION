// notebook.js - the graphs saved in this browser: rename, note, open, delete, and a file to carry them to another device.
import { Engine } from "./engine.js";
import { Live, say } from "./live.js";
import { pretty } from "./math.js";
import { h } from "./shell.js";
import { toParams } from "./state.js";
import { fromFile, LIMIT, list, MAX_FILE, save, toFile } from "./store.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
let all = list(), removed = null;

function keep(words) {
  const ok = save(all);
  $("told").className = ok ? "help" : "help bad";
  $("told").textContent = ok ? words : "This browser does not let the page save anything (private window or full storage).";
}
const watch = new IntersectionObserver((es) => {
  for (const e of es) if (e.isIntersecting) {
    watch.unobserve(e.target);
    const g = all.find((o) => "n-" + o.id === e.target.id); if (!g) continue;
    new Live(engine, e.target.querySelector("canvas"), { small: true }).show({ ...g.inp, traj: "8" }).then((r) => { if (r && !r.ok) e.target.querySelector(".state").textContent = say(r.error); });
  }
}, { rootMargin: "300px" });

function show() {
  $("empty").hidden = !!all.length;
  for (const id of ["export", "clear"]) $(id).disabled = !all.length;
  $("size").textContent = all.length ? `${all.length} of at most ${LIMIT} graphs.` : "";
  $("saved").replaceChildren(...all.map((g) => {
    const eq = h("p", { class: "eq-line" }); pretty(eq, g.inp.eq.replaceAll("*", "·"));
    const li = h("li", { class: "r-card", id: "n-" + g.id }, h("canvas", { role: "img", "aria-label": `Graph of ${g.inp.eq}` }), h("div", {}, eq,
      h("p", { class: "help state" }, `${g.inp.param} = ${g.inp.c}` + (g.inp.angle !== "90" ? `, crossing angle ${g.inp.angle}°` : "") + (g.made ? `, saved ${g.made}` : "")),
      h("label", { for: "name-" + g.id }, "Name"), h("input", { type: "text", id: "name-" + g.id, class: "r-input", maxlength: 80, value: g.name, onchange: (e) => { g.name = e.target.value.trim() || g.inp.eq.slice(0, 80); e.target.value = g.name; keep("Name saved."); } }),
      h("label", { for: "note-" + g.id }, "Note"), note(g),
      h("p", { class: "links" }, h("a", { href: "./#" + toParams(g.inp), "aria-label": `Open in the tool: ${g.name}` }, "Open in the tool"),
        h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", "aria-label": `Delete ${g.name}`, onclick: () => remove(g) }, "Delete"))));
    watch.observe(li);
    return li;
  }));
}
function note(g) {
  const t = h("textarea", { id: "note-" + g.id, class: "r-input", rows: 3, maxlength: 2000, onchange: () => { g.note = t.value; keep("Note saved."); } });
  t.value = g.note;
  return t;
}
function remove(g) {
  removed = { list: all }; all = all.filter((o) => o !== g);
  keep(`Deleted: ${g.name}.`); $("undo").hidden = false; show(); $("undo").focus();
}
$("undo").addEventListener("click", () => { all = removed.list; $("undo").hidden = true; keep("Brought back."); show(); });
$("clear").addEventListener("click", () => { removed = { list: all }; all = []; keep("All graphs deleted."); $("undo").hidden = false; show(); $("undo").focus(); });
$("export").addEventListener("click", () => {
  const url = URL.createObjectURL(new Blob([toFile(all)], { type: "application/json" })), a = h("a", { href: url, download: "infinite-approximation-notebook.json" });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url), 10000);
});
$("import").addEventListener("change", async (e) => {
  const file = e.target.files[0]; e.target.value = "";
  if (!file) return;
  const r = file.size > MAX_FILE ? { error: "The file is too large for a notebook (at most 500 kB)." } : fromFile(await file.text(), all);
  if (r.error) { $("told").className = "help bad"; $("told").textContent = r.error; return; }
  all = r.all; keep(`${r.added} graphs added` + (r.skipped ? `, ${r.skipped} left out (already here, not readable, or over the limit).` : ".")); show();
});
show();
engine.ready.catch((e) => { $("told").className = "help bad"; $("told").textContent = e.message; });
