// gallery.js - the gallery: a picture and an answer for each family, both asked from the engine when the card comes into view.
import { Engine } from "./engine.js";
import { FAMILIES, inputsOf } from "./families.js";
import { Live, say } from "./live.js";
import { pretty, shortAnswer, shortTex, typeset } from "./math.js";
import { h } from "./shell.js";
import { toParams } from "./state.js";

const $ = (id) => document.getElementById(id), engine = new Engine();
const groups = [...new Set(FAMILIES.map((f) => f.group))];

async function fill(card, f) {
  const inp = inputsOf(f, 8), out = card.querySelector(".answer");
  const live = new Live(engine, card.querySelector("canvas"), { small: true });
  const r = await live.show(inp);
  if (!r) return;
  out.textContent = "";
  if (!r.ok) { out.append(h("span", { class: "help bad" }, say(r.error))); return; }
  if (r.closedForm) {
    const m = h("span", { class: "m" }); pretty(m, shortAnswer(r.closedForm)); out.append(m);
    typeset([{ el: m, tex: shortTex(r.closedFormTex) }]);
  } else out.append(r.selfOrthogonal ? "The family itself: it is self-orthogonal." : "No closed form found. Drawn with RK4.");
}

const watch = new IntersectionObserver((list) => {
  for (const e of list) if (e.isIntersecting) { watch.unobserve(e.target); fill(e.target, FAMILIES.find((f) => "f-" + f.id === e.target.id)); }
}, { rootMargin: "300px" });

for (const g of groups) {
  const grid = h("ul", { class: "cards" });
  for (const f of FAMILIES.filter((o) => o.group === g)) {
    const eq = h("p", { class: "eq-line" }); pretty(eq, f.eq.replaceAll("*", "·"));
    const card = h("li", { class: "r-card family", id: "f-" + f.id },
      h("canvas", { role: "img", "aria-label": `${f.name}: the family in grey and its orthogonal trajectories in green` }),
      h("h3", {}, f.name), eq,
      h("p", { class: "answer-line" }, h("span", { class: "tag-line" }, "Trajectories "), h("span", { class: "answer" }, "waiting for the engine…")),
      h("p", { class: "help" }, f.note),
      h("p", { class: "links" }, h("a", { href: "./#" + toParams(inputsOf(f)), "aria-label": `Open in the tool: ${f.name}` }, "Open in the tool"),
        f.practice ? h("a", { href: "practice.html#f=" + f.id, "aria-label": `Practise it: ${f.name}` }, "Practise it") : null));
    grid.append(card);
    watch.observe(card);
  }
  const id = "g-" + g.toLowerCase().replace(/[^a-z]+/g, "-");
  $("gallery").append(h("section", { "aria-labelledby": id }, h("h2", { id }, g), grid));
  $("groups").append(h("a", { class: "ex", href: "#" + id }, g));
}

$("find").addEventListener("input", () => {
  const words = $("find").value.toLowerCase().split(/\s+/).filter(Boolean);
  let shown = 0;
  for (const f of FAMILIES) {
    const text = `${f.name} ${f.eq} ${f.eq.replaceAll(" ", "")} ${f.type} ${f.group} ${f.note}`.toLowerCase(), hit = words.every((w) => text.includes(w));
    $("f-" + f.id).hidden = !hit;
    shown += hit;
  }
  for (const s of $("gallery").children) s.hidden = !s.querySelector("li:not([hidden])");
  $("found").textContent = words.length ? (shown ? `${shown} of ${FAMILIES.length} families` : "No family matches. Try a shorter word, or type your own equation in the tool.") : `${FAMILIES.length} families`;
});
$("find").dispatchEvent(new Event("input"));
engine.ready.catch((e) => { $("found").textContent = e.message; });
