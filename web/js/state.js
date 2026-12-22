// state.js - the inputs of one graph: as an engine request, as a link, and checked when they come from outside.
// Everything from a link, a file or storage passes through check(): known keys only, short strings only.
export const FIELDS = { type: "type", eq: "eq", p: "param", c: "c", n: "n", xmin: "xmin", xmax: "xmax", ymin: "ymin", ymax: "ymax",
  k: "traj", a: "angle", t: "trange", s: "solver" };
export const TYPES = ["explicit", "implicit", "polar", "parametric"];
const DEFAULTS = { type: "explicit", eq: "", param: "c", c: "-3 to 3", n: "7", xmin: "-5", xmax: "5", ymin: "-4", ymax: "4", traj: "12", angle: "90", trange: "", solver: "" };
const LONGEST = { eq: 300, c: 300 };   // the other boxes hold at most 40 characters

const clean = (v, max) => String(v).replace(/[\u0000-\u001f\u007f]/g, " ").slice(0, max);

// Returns the inputs with every field present and short, or null when there is no equation.
export function check(o, defaults = DEFAULTS) {
  if (!o || typeof o !== "object") return null;
  const out = {};
  for (const key of Object.keys(DEFAULTS)) {
    const v = o[key];
    out[key] = typeof v === "string" || typeof v === "number" ? clean(v, LONGEST[key] || 40) : String(defaults[key] ?? DEFAULTS[key]);
  }
  if (!out.eq.trim()) return null;
  if (!TYPES.includes(out.type)) out.type = "explicit";
  if (out.solver !== "adaptive") out.solver = "";
  return out;
}

export function toParams(inp) {
  const q = new URLSearchParams();
  for (const [short, name] of Object.entries(FIELDS)) {
    const v = String(inp[name] ?? "");
    if ((name === "angle" && v === "90") || ((name === "trange" || name === "solver") && !v)) continue;   // the usual case: a shorter link
    q.set(short, v);
  }
  return q.toString();
}

export function fromParams(text, defaults = DEFAULTS) {
  if (text.length > 4000) return null;
  const q = new URLSearchParams(text), o = { ...defaults, angle: "90", trange: "", solver: "" };
  for (const [short, name] of Object.entries(FIELDS)) if (q.get(short) !== null) o[name] = q.get(short);
  if (!q.get("eq")) return null;
  return check(o, defaults);
}

// view: [x min, x max, y min, y max] or null for the range in the boxes; aspect: width / height of the drawing (0 = as typed)
export function toFields(inp, view, aspect = 0) {
  const v = view ? view.map((n) => String(+n.toPrecision(12))) : [inp.xmin, inp.xmax, inp.ymin, inp.ymax];
  return { type: inp.type, eq: inp.eq, param: inp.param, c: inp.c, n: inp.n, xmin: v[0], xmax: v[1], ymin: v[2], ymax: v[3],
    traj: inp.traj || "12", aspect: +aspect.toPrecision(8), angle: inp.angle, trange: inp.trange, solver: inp.solver };
}
