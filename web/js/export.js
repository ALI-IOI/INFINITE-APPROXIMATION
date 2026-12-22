// export.js - turns a result of the engine into files: a LaTeX report, a TikZ figure and an STL model.
// Only text and numbers in, text and bytes out, so tests/pages.test.mjs can check it without a browser.

// ---------- curves: cut to the view and thinned out ----------
// Pieces of a polyline inside the view (x min, x max, y min, y max), cut exactly at the edge.
export function clip(pts, v) {
  const out = []; let run = [];
  const end = () => { if (run.length > 1) out.push(run); run = []; };
  for (let i = 0; i + 3 < pts.length; i += 2) {
    const ax = pts[i], ay = pts[i + 1], dx = pts[i + 2] - ax, dy = pts[i + 3] - ay;
    let t0 = 0, t1 = 1;
    for (const [p, q] of [[-dx, ax - v[0]], [dx, v[1] - ax], [-dy, ay - v[2]], [dy, v[3] - ay]]) {   // Liang–Barsky
      if (p === 0) { if (q < 0) t1 = -1; } else if (p < 0) t0 = Math.max(t0, q / p); else t1 = Math.min(t1, q / p);
    }
    if (!(t0 < t1)) { end(); continue; }
    if (t0 > 0 || !run.length) { end(); run.push([ax + t0 * dx, ay + t0 * dy]); }
    run.push([ax + t1 * dx, ay + t1 * dy]);
    if (t1 < 1) end();
  }
  end();
  return out;
}
// Leaves out the points that lie within tol of the line through their neighbours (Douglas–Peucker).
export function thin(p, tol) {
  const keep = new Uint8Array(p.length), stack = [[0, p.length - 1]];
  keep[0] = keep[p.length - 1] = 1;
  while (stack.length) {
    const [a, b] = stack.pop(), [x, y] = p[a], dx = p[b][0] - x, dy = p[b][1] - y, len = Math.hypot(dx, dy);
    let far = 0, at = -1;
    for (let i = a + 1; i < b; i++) {
      const d = len > 1e-12 ? Math.abs((p[i][0] - x) * dy - (p[i][1] - y) * dx) / len : Math.hypot(p[i][0] - x, p[i][1] - y);
      if (d > far) { far = d; at = i; }
    }
    if (far > tol) { keep[at] = 1; stack.push([a, at], [at, b]); }
  }
  return p.filter((_, i) => keep[i]);
}

// ---------- LaTeX ----------
const SIGNS = { "\\": "\\textbackslash{}", "{": "\\{", "}": "\\}", "$": "\\$", "&": "\\&", "#": "\\#", "%": "\\%", "_": "\\_", "^": "\\^{}", "~": "\\~{}",
  "<": "$<$", ">": "$>$", "|": "$|$", "−": "$-$", "·": "$\\cdot$", "θ": "$\\theta$", "∂": "$\\partial$", "∫": "$\\int$", "√": "$\\surd$", "⇒": "$\\Rightarrow$", "±": "$\\pm$", "°": "$^\\circ$",
  "≤": "$\\le$", "≥": "$\\ge$", "≠": "$\\ne$", "≈": "$\\approx$", "→": "$\\to$", "²": "$^2$", "³": "$^3$", "½": "$\\frac12$", "φ": "$\\varphi$", "′": "$'$",
  "–": "--", "—": "---", "’": "'", "“": "``", "”": "''", "…": "\\dots{}" };
export const texText = (s) => Array.from(String(s), (ch) => SIGNS[ch] ?? (ch >= " " && ch <= "~" ? ch : ch === "\n" ? " " : "?")).join("");

const cut = (n) => String(+n.toFixed(3));
export function tikz(r, view, width = 12) {   // width in cm
  const k = width / (view[1] - view[0]), H = (view[3] - view[2]) * k, tol = 0.004 / k;
  const X = (x) => cut((x - view[0]) * k), Y = (y) => cut((y - view[2]) * k);
  const paths = (list, style) => list.flatMap((c) => clip(c.pts, view)).map((p) => {
    const q = thin(p, tol).map(([x, y]) => `(${X(x)},${Y(y)})`), lines = [];
    for (let i = 0; i < q.length; i += 8) lines.push("    " + q.slice(i, i + 8).join(" -- "));
    return `  \\draw[${style}]\n${lines.join(" --\n")};`;
  });
  const step = [1, 2, 5, 10].map((m) => m * 10 ** Math.floor(Math.log10((view[1] - view[0]) / 8))).find((s) => (view[1] - view[0]) / s <= 9);
  const ticks = [], num = (v) => String(+v.toPrecision(6));
  const x0 = Math.min(Math.max(0, view[0]), view[1]), y0 = Math.min(Math.max(0, view[2]), view[3]);
  for (let i = Math.ceil(view[0] / step + 0.2); i * step < view[1] - step * 0.2; i++) if (i) ticks.push(`  \\draw (${X(i * step)},${Y(y0)}) ++(0,-0.06) -- ++(0,0.12) node[below=3pt,font=\\scriptsize] {$${num(i * step)}$};`);
  for (let i = Math.ceil(view[2] / step + 0.2); i * step < view[3] - step * 0.2; i++) if (i) ticks.push(`  \\draw (${X(x0)},${Y(i * step)}) ++(-0.06,0) -- ++(0.12,0) node[left=4pt,font=\\scriptsize] {$${num(i * step)}$};`);
  return ["\\begin{tikzpicture}[line cap=round,line join=round]",
    "  \\definecolor{familygrey}{HTML}{6B7A73}", "  \\definecolor{trajectorygreen}{HTML}{12633F}",
    `  \\begin{scope}\n  \\clip (0,0) rectangle (${cut(width)},${cut(H)});`,
    ...paths(r.family, "draw=familygrey,line width=0.5pt"), ...paths(r.ortho, "draw=trajectorygreen,line width=0.9pt"), "  \\end{scope}",
    `  \\draw[->] (0,${Y(y0)}) -- (${cut(width + 0.3)},${Y(y0)}) node[right] {$x$};`,
    `  \\draw[->] (${X(x0)},0) -- (${X(x0)},${cut(H + 0.3)}) node[above] {$y$};`, ...ticks, "\\end{tikzpicture}"].join("\n");
}
const HEAD = "% Made with Infinite Approximation. The curves are points computed by its C++ engine.\n";
export const tikzFile = (r, view) => `${HEAD}\\documentclass[tikz,border=4pt]{standalone}\n\\begin{document}\n${tikz(r, view)}\n\\end{document}\n`;

export function latexReport(inp, r, view) {
  const c = r.check, right = r.angle === 90, out = [HEAD + "\\documentclass[11pt]{article}", "\\usepackage[a4paper,margin=2.4cm]{geometry}", "\\usepackage{amsmath,amssymb,tikz}", "\\allowdisplaybreaks",
    "\\begin{document}", `\\section*{${right ? "Orthogonal trajectories" : `Trajectories at $${+r.angle}^\\circ$`} of a family of curves}`,
    `Family: \\texttt{${texText(inp.eq)}}, with the parameter ${texText(inp.param)} $=$ ${texText(inp.c)}.`, "", "\\subsection*{Derivation}", "\\begin{enumerate}"];
  for (const s of r.steps) out.push(`  \\item ${texText(s.title)}.` + (s.tex ? `\n  \\[ ${s.tex} \\]` : ` ${texText(s.math)}`));
  out.push("\\end{enumerate}");
  if (!r.closedForm && r.attempts?.length) out.push("\\subsection*{Why there is no closed form}", "\\begin{itemize}", ...r.attempts.map((a) => `  \\item ${texText(a.method)}: ${texText(a.outcome)}`), "\\end{itemize}");
  out.push("\\subsection*{Check}", c.crossings ? `The program measured the angle at ${c.crossings} crossings. The largest difference from $${+r.angle}^\\circ$ is $${(Math.asin(Math.min(1, c.maxAbsCos)) * 180 / Math.PI).toPrecision(2)}^\\circ$.` : "No crossings inside the view to check.");
  if (r.verification?.note) out.push("", texText(r.verification.note));
  out.push("\\subsection*{Graph}", "\\begin{center}", tikz(r, view, 13), "\\end{center}", "The family is grey, the trajectories are green.", "\\end{document}", "");
  return out.join("\n");
}

// ---------- STL (binary): each curve is a closed tube, half sunk into a plate ----------
export function stl(r, view, { size = 100, plate = 2, sides = 8 } = {}) {   // sizes in millimetres; size: the longer side
  const k = size / Math.max(view[1] - view[0], view[3] - view[2]), W = (view[1] - view[0]) * k, H = (view[3] - view[2]) * k, tri = [];
  const quad = (a, b, c, d) => tri.push([a, b, c], [a, c, d]);
  const box = (x0, x1, y0, y1, z0, z1) => {
    const p = (i) => [i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0];
    quad(p(0), p(2), p(3), p(1)); quad(p(4), p(5), p(7), p(6)); quad(p(0), p(1), p(5), p(4)); quad(p(2), p(6), p(7), p(3)); quad(p(0), p(4), p(6), p(2)); quad(p(1), p(3), p(7), p(5));
  };
  const M = 2;   // a margin round the picture, so no tube reaches over the edge
  box(-M, W + M, -M, H + M, 0, plate);
  const tube = (p, radius, z) => {
    const n = p.length, closed = n > 4 && Math.hypot(p[0][0] - p[n - 1][0], p[0][1] - p[n - 1][1]) < 1e-6 * size, m = closed ? n - 1 : n, rings = [];
    for (let i = 0; i < m; i++) {
      const a = p[closed ? (i + m - 1) % m : Math.max(0, i - 1)], b = p[closed ? (i + 1) % m : Math.min(m - 1, i + 1)], l = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1;
      const nx = -(b[1] - a[1]) / l, ny = (b[0] - a[0]) / l;
      rings.push(Array.from({ length: sides }, (_, s) => { const t = 2 * Math.PI * s / sides, q = radius * Math.cos(t); return [p[i][0] + nx * q, p[i][1] + ny * q, z + radius * Math.sin(t)]; }));
    }
    for (let i = 0; i < (closed ? m : m - 1); i++) for (let s = 0; s < sides; s++) {
      const A = rings[i], B = rings[(i + 1) % m], u = (s + 1) % sides;
      quad(A[s], A[u], B[u], B[s]);
    }
    if (!closed) for (let s = 1; s + 1 < sides; s++) { tri.push([rings[0][0], rings[0][s + 1], rings[0][s]], [rings[m - 1][0], rings[m - 1][s], rings[m - 1][s + 1]]); }
  };
  const curves = (list, radius) => { for (const c of list) for (const p of clip(c.pts, view)) { const q = thin(p, 0.03 / k).map(([x, y]) => [(x - view[0]) * k, (y - view[2]) * k]); if (q.length > 1) tube(q, radius, plate + radius * 0.4); } };
  curves(r.family, 0.7); curves(r.ortho, 1.2);
  const buf = new ArrayBuffer(84 + 50 * tri.length), d = new DataView(buf), title = "Infinite Approximation, millimetres";
  for (let i = 0; i < title.length; i++) d.setUint8(i, title.charCodeAt(i));
  d.setUint32(80, tri.length, true);
  tri.forEach(([a, b, c], i) => {
    const u = b.map((v, j) => v - a[j]), w = c.map((v, j) => v - a[j]), n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]], l = Math.hypot(...n) || 1;
    [...n.map((v) => v / l), ...a, ...b, ...c].forEach((v, j) => d.setFloat32(84 + 50 * i + 4 * j, v, true));
  });
  return buf;
}
