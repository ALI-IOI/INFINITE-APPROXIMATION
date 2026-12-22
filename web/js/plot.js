// plot.js - drawing shared by all pages: the grid with its axes, and curves. Every point comes from the C++ engine.
// Only moveTo, lineTo, stroke, fillRect and fillText are used, so the same code can draw into an SVG file.
export const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

export function niceStep(raw) {
  const p = Math.pow(10, Math.floor(Math.log10(raw))), f = raw / p;
  return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
}
export function fmt(v, step) {
  if (Math.abs(v) < step * 1e-6) return "0";
  const d = Math.max(0, -Math.floor(Math.log10(step) + 1e-9));
  return v.toFixed(Math.min(d, 12)).replace("-", "−");
}
// view = [x min, x max, y min, y max]; W and H in pixels
export function scales(view, W, H) {
  const sx = W / (view[1] - view[0]), sy = H / (view[3] - view[2]);
  return { X: (x) => (x - view[0]) * sx, Y: (y) => H - (y - view[2]) * sy, sx, sy };
}

export function paintGrid(ctx, W, H, view, small) {
  ctx.fillStyle = css("--plot-bg"); ctx.fillRect(0, 0, W, H);
  const { X, Y } = scales(view, W, H);
  const step = niceStep((view[1] - view[0]) / Math.max(2, W / (small ? 60 : 95)));
  const minor = step / (step / Math.pow(10, Math.floor(Math.log10(step) + 1e-9)) === 2 ? 4 : 5);
  const lines = (s, color) => {
    ctx.strokeStyle = color; ctx.lineWidth = 1; ctx.beginPath();
    for (let x = Math.ceil(view[0] / s) * s; x <= view[1]; x += s) { const px = Math.round(X(x)) + 0.5; ctx.moveTo(px, 0); ctx.lineTo(px, H); }
    for (let y = Math.ceil(view[2] / s) * s; y <= view[3]; y += s) { const py = Math.round(Y(y)) + 0.5; ctx.moveTo(0, py); ctx.lineTo(W, py); }
    ctx.stroke();
  };
  if (!small) lines(minor, css("--grid-minor"));
  lines(step, css("--grid-major"));
  // axes
  const ax = Math.min(Math.max(X(0), 0), W), ay = Math.min(Math.max(Y(0), 0), H);
  ctx.strokeStyle = css("--axis"); ctx.lineWidth = small ? 1 : 1.5; ctx.beginPath();
  if (X(0) >= 0 && X(0) <= W) { ctx.moveTo(X(0), 0); ctx.lineTo(X(0), H); }
  if (Y(0) >= 0 && Y(0) <= H) { ctx.moveTo(0, Y(0)); ctx.lineTo(W, Y(0)); }
  ctx.stroke();
  if (small) return;
  // labels (stay on screen when an axis is off-screen, like Desmos)
  ctx.fillStyle = css("--label"); ctx.font = "12px " + css("--r-mono");
  ctx.textAlign = "center"; ctx.textBaseline = "top";
  const ly = Math.min(Math.max(ay + 5, 4), H - 18);
  for (let x = Math.ceil(view[0] / step) * step; x <= view[1]; x += step)
    if (Math.abs(x) > step * 1e-6 && X(x) > 12 && X(x) < W - 12) ctx.fillText(fmt(x, step), X(x), ly);  // not cut off at the sides
  ctx.textAlign = "right"; ctx.textBaseline = "middle";
  const lx = Math.min(Math.max(ax - 6, 30), W - 4);
  for (let y = Math.ceil(view[2] / step) * step; y <= view[3]; y += step)
    if (Math.abs(y) > step * 1e-6 && Y(y) > 26 && Y(y) < H - 10) ctx.fillText(fmt(y, step), lx, Y(y));  // clear of the edges and the "y"
  ctx.textAlign = "right"; ctx.textBaseline = "top";
  if (X(0) >= 0 && X(0) <= W && Y(0) >= 0 && Y(0) <= H) ctx.fillText("0", X(0) - 5, Y(0) + 5);
  // axis names
  ctx.font = "italic 15px " + css("--r-serif");
  ctx.textAlign = "right"; ctx.textBaseline = "bottom"; ctx.fillText("x", W - 6, ly - 4);
  ctx.textAlign = "left"; ctx.textBaseline = "top"; ctx.fillText("y", lx + 6, 6);
}

// list: [{pts: [x, y, x, y, ...]}]. share < 1 draws the curves one after another, each starting when the previous is half drawn.
export function paintCurves(ctx, W, H, view, list, color, width, share = 1) {
  if (share <= 0 || !list.length) return;
  const { X, Y } = scales(view, W, H);
  ctx.lineJoin = "round"; ctx.lineCap = "round";
  ctx.strokeStyle = color; ctx.lineWidth = width; ctx.beginPath();
  const len = 2 / (list.length + 1);          // share of the time each curve takes to draw
  for (let k = 0; k < list.length; k++) {
    const part = share >= 1 ? 1 : Math.min(1, (share - k * len / 2) / len);
    if (part <= 0) break;
    const p = list[k].pts, n = p.length / 2, m = Math.min(n, Math.max(2, Math.floor(n * part)));
    if (n < 2) continue;
    ctx.moveTo(X(p[0]), Y(p[1]));
    for (let i = 1; i < m; i++) ctx.lineTo(X(p[2 * i]), Y(p[2 * i + 1]));
  }
  ctx.stroke();
}

export function dot(ctx, x, y, r, color) {   // a filled circle made of lines
  ctx.strokeStyle = color; ctx.lineWidth = r; ctx.lineCap = "round"; ctx.lineJoin = "round"; ctx.beginPath();
  for (let i = 0; i <= 12; i++) { const a = i * Math.PI / 6, q = r / 2; i ? ctx.lineTo(x + q * Math.cos(a), y + q * Math.sin(a)) : ctx.moveTo(x + q, y); }
  ctx.stroke();
}

// A canvas that keeps its own size and redraws itself: paint(ctx, W, H) is called with sizes in CSS pixels.
export class Canvas {
  constructor(el, paint) {
    this.el = el; this.paint = paint;
    new ResizeObserver(() => this.draw()).observe(el);
    addEventListener("themechange", () => this.draw());
  }
  draw() {
    const W = this.el.clientWidth, H = this.el.clientHeight, dpr = Math.min(devicePixelRatio || 1, 2);
    if (!W || !H) return;
    const w = Math.round(W * dpr), h = Math.round(H * dpr);
    if (this.el.width !== w || this.el.height !== h) { this.el.width = w; this.el.height = h; }
    const ctx = this.el.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    this.paint(ctx, W, H);
  }
}

// The family and its trajectories, as on the main page but still
export function paintResult(ctx, W, H, view, r, small) {
  paintGrid(ctx, W, H, view, small);
  if (!r) return;
  paintCurves(ctx, W, H, view, r.family, css("--fam"), small ? 1.4 : 2);
  paintCurves(ctx, W, H, view, r.ortho, css("--ort"), small ? 2.2 : 3);
}
