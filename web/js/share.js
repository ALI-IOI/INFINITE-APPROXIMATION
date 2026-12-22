// share.js - the exports under the graph: LaTeX, TikZ, STL, video, the embed code and "Save to notebook".
import { latexReport, stl, tikzFile } from "./export.js";
import { h } from "./shell.js";
import { toParams } from "./state.js";
import { add } from "./store.js";

function file(app, content, type, name) {
  const url = URL.createObjectURL(new Blob([content], { type }));
  app.download(url, name);
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}

// The flat canvas is recorded while the curves are drawn once.
async function video(app) {
  const types = ["video/mp4;codecs=avc1.42E01E", "video/webm;codecs=vp9", "video/webm"];
  const type = window.MediaRecorder && app.plot.captureStream && types.find((t) => MediaRecorder.isTypeSupported(t));
  if (!type) throw new Error("this browser cannot record a canvas.");
  await app.flat();
  const button = document.querySelector('[data-share="video"]'), stream = app.plot.captureStream(30), parts = [];
  const rec = new MediaRecorder(stream, { mimeType: type, videoBitsPerSecond: 6e6 });
  rec.ondataavailable = (e) => { if (e.data.size) parts.push(e.data); };
  const over = new Promise((ok, no) => { rec.onstop = ok; rec.onerror = () => no(new Error("the recording stopped.")); });
  button.disabled = true;
  try {
    app.setProgress(0);
    rec.start();
    const t0 = performance.now(), DRAW = 5000, HOLD = 1500;
    await new Promise((ok) => {
      const go = (t) => { app.setProgress(Math.min(1, Math.max(0, t - t0) / DRAW)); app.status("ok", `Recording the video: ${Math.min(100, Math.max(0, Math.round((t - t0) / (DRAW + HOLD) * 100)))}%`); t - t0 < DRAW + HOLD ? requestAnimationFrame(go) : ok(); };
      requestAnimationFrame(go);
    });
    rec.stop();
    await over;
  } finally { button.disabled = false; stream.getTracks().forEach((t) => t.stop()); app.setProgress(1); }
  const ext = type.startsWith("video/mp4") ? "mp4" : "webm";
  file(app, new Blob(parts), type.split(";")[0], "orthogonal-trajectories." + ext);
  app.status("ok", `Video saved (${ext}, 6.5 seconds).`);
}

function embed(app) {
  const url = new URL("embed.html", location.href); url.hash = toParams(app.inputs());
  const code = `<iframe src="${url.href.replaceAll("&", "&amp;")}" width="640" height="520" title="A family of curves and its orthogonal trajectories" loading="lazy"></iframe>`;
  const box = h("textarea", { id: "embed-code", class: "r-input", rows: 4, readonly: true, spellcheck: "false" });
  box.value = code;
  const copy = h("button", { type: "button", class: "r-btn r-btn--quiet small-btn", onclick: async () => {
    box.select();
    try { await navigator.clipboard.writeText(code); copy.textContent = "Copied"; } catch { copy.textContent = "Press Ctrl+C to copy"; }
  } }, "Copy the code");
  app.$("share-out").replaceChildren(h("label", { for: "embed-code", class: "help" }, "Paste this into a web page. The graph runs there without cookies and without saving anything."), box, copy);
  box.focus(); box.select();
}

export async function share(app, what) {
  const r = app.data(), inp = app.inputs(), view = app.view();
  app.finished();
  if (what === "tex") { file(app, latexReport(inp, r, view), "application/x-tex", "orthogonal-trajectories.tex"); app.status("ok", "LaTeX report saved. It needs the packages amsmath, amssymb, geometry and tikz."); }
  else if (what === "tikz") { file(app, tikzFile(r, view), "application/x-tex", "orthogonal-trajectories-figure.tex"); app.status("ok", "TikZ figure saved."); }
  else if (what === "stl") { file(app, stl(r, view), "model/stl", "orthogonal-trajectories.stl"); app.status("ok", "STL model saved: a plate about 100 mm long with the curves on it. The tubes overlap; slicing programs join them."); }
  else if (what === "video") await video(app);
  else if (what === "embed") embed(app);
  else if (what === "note") {
    const problem = add(inp);
    app.status(problem ? "bad" : "ok", problem || "Saved in this browser. You find it on the Notebook page.");
  }
}
