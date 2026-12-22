// live.js - a small live graph for the pages: asks the engine for a family and draws it. overlay(ctx, W, H, live) adds more.
import { css, Canvas, paintCurves, paintGrid, scales } from "./plot.js";
import { toFields } from "./state.js";

export class Live {
  // click(x, y): called with the point of the plane that was clicked
  constructor(engine, el, { overlay, click, small, only } = {}) {
    this.engine = engine; this.el = el; this.overlay = overlay; this.only = only; this.result = null; this.view = null;
    this.canvas = new Canvas(el, (ctx, W, H) => this.paint(ctx, W, H, small));
    if (click) el.addEventListener("click", (e) => { const p = this.at(e); if (p) click(...p); });
  }
  at(e) {   // the point of the plane under the pointer
    if (!this.view) return null;
    const b = this.el.getBoundingClientRect(), v = this.view;
    return [v[0] + (e.clientX - b.left) / b.width * (v[1] - v[0]), v[3] - (e.clientY - b.top) / b.height * (v[3] - v[2])];
  }
  // Draws the family inp. Resolves to the engine's answer, or to null when a newer call has replaced this one.
  async show(inp, lane) {
    this.inp = inp;
    const aspect = this.el.clientWidth / Math.max(1, this.el.clientHeight);
    const r = await this.engine.ask("simulate", toFields(inp, null, aspect), lane);
    if (r.stale || this.inp !== inp) return null;
    if (r.ok) { this.result = r; this.view = r.view; }
    this.draw();
    return r;
  }
  fields() { return toFields(this.inp, this.view); }
  draw() { this.canvas.draw(); }
  paint(ctx, W, H, small) {
    if (!this.view) { ctx.fillStyle = css("--plot-bg"); ctx.fillRect(0, 0, W, H); return; }
    paintGrid(ctx, W, H, this.view, small);
    const r = this.result, show = this.only ? this.only() : { family: true, ortho: true };
    if (r && show.family) paintCurves(ctx, W, H, this.view, r.family, css("--fam"), small ? 1.4 : 2);
    if (r && show.ortho) paintCurves(ctx, W, H, this.view, r.ortho, css("--ort"), small ? 2.2 : 3);
    this.overlay?.(ctx, W, H, this);
  }
  scales(W, H) { return scales(this.view, W, H); }
}

export const say = (error) => error.replace("Invalid information: ", "");
