// problems.js - a problem set as one link: #t=title&i=parabolas,circles&q=type%3Dexplicit%26eq%3D...  Checked when it is read.
import { fromParams, toParams } from "./state.js";
export const MOST = 20;

export function pack({ title, items }) {
  const q = new URLSearchParams({ t: title.slice(0, 80) }), ids = items.filter((p) => p.id).map((p) => p.id);
  if (ids.length) q.set("i", ids.join(","));
  for (const p of items) if (!p.id) q.append("q", toParams(p.inp));
  return q.toString();
}
// Returns {title, items: [{id?, inp}]}, or null when nothing in the link can be used.
export function unpack(text, byId, inputsOf) {
  if (text.length > 16000) return null;
  const q = new URLSearchParams(text), items = [];
  for (const id of (q.get("i") || "").split(",").slice(0, MOST)) { const f = byId(id); if (f && !items.some((p) => p.id === id)) items.push({ id, inp: inputsOf(f) }); }
  for (const one of q.getAll("q").slice(0, MOST)) { const inp = fromParams(one); if (inp && items.length < MOST) items.push({ inp }); }
  return items.length ? { title: (q.get("t") || "Problem set").replace(/[\u0000-\u001f\u007f]/g, " ").slice(0, 80), items } : null;
}
