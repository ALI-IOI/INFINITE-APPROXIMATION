// embed.js - one graph for an <iframe> on another page. It reads its inputs from the address and saves nothing.
import { Engine } from "./engine.js";
import { Live, say } from "./live.js";
import { pretty, shortAnswer } from "./math.js";
import "./shell.js";
import { check, fromParams, toParams } from "./state.js";

const $ = (id) => document.getElementById(id);
const live = new Live(new Engine(), $("cv"));
async function show() {
  const inp = fromParams(location.hash.slice(1)) || check({ eq: "y = c x^2", c: "-2, -1, -0.5, 0.5, 1, 2" });
  $("open").href = "./#" + toParams(inp);
  const r = await live.show(inp);
  if (!r) return;
  $("told").textContent = r.ok ? "" : say(r.error);
  if (!r.ok) return;
  pretty($("family"), inp.eq.replaceAll("*", "·"));
  pretty($("ortho"), r.closedForm ? shortAnswer(r.closedForm) : r.selfOrthogonal ? "the family itself" : "traced with RK4");
  $("cv").setAttribute("aria-label", `The family ${$("family").textContent} and its trajectories ${$("ortho").textContent}`);
}
addEventListener("hashchange", show);
show();
