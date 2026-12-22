// engine.js - talks to the C++ engine in its Web Worker (web/worker.js).
// Requests wait in a queue and are sent one at a time, so the 4-second limit counts only the time a request really runs.
export const TIMEOUT_MS = 4000;
const TOO_LONG = "The calculation took longer than 4 seconds, so it was stopped. Try a simpler equation, fewer curves or a smaller view.";
const NO_START = "The C++ engine could not start. Please reload the page or update the browser.";

// {eq: "y = c x^2", n: 7}  ->  "do=simulate\neq=y = c x^2\nn=7"
export function encode(command, fields) {
  const lines = ["do=" + command];
  for (const [key, value] of Object.entries(fields)) {
    if (value === undefined || value === null || value === "") continue;
    lines.push(key + "=" + String(value).replace(/[\r\n]+/g, " "));
  }
  return lines.join("\n");
}

export class Engine {
  constructor() {
    this.queue = []; this.current = null; this.live = false; this.failed = "";
    this.ready = new Promise((ok, no) => { this.ok = ok; this.no = no; });
    this.ready.catch(() => {});   // a page that does not wait for it must not log an unhandled error
    if (typeof Worker !== "function" || typeof WebAssembly !== "object")
      this.fail("This browser cannot run the C++ engine (WebAssembly in a worker). Please update the browser (Chrome, Edge, Firefox or Safari).");
    else this.start();
  }

  start() {
    this.live = false;
    try { this.worker = new Worker("web/worker.js"); }
    catch { this.fail("The C++ engine could not start. Open the page from a web server (for example the live site), not as a file."); return; }
    this.worker.onmessage = (e) => {
      const m = e.data;
      if (m.ready) { this.live = true; this.ok(); this.next(); return; }
      if (m.failed) { this.fail(NO_START); return; }
      if (!this.current || m.id !== this.current.id) return;
      let r;
      try { r = JSON.parse(m.json); } catch { r = { ok: false, error: "Invalid information: the C++ engine gave an unreadable answer." }; }
      if (m.dead) { this.worker.terminate(); this.finish(r); this.start(); }
      else this.finish(r);
    };
    this.worker.onerror = (e) => { e.preventDefault(); if (!this.live) this.fail(NO_START); };
  }

  fail(message) {
    this.failed = message; this.no(new Error(message));
    for (const job of this.queue.splice(0)) job.resolve({ ok: false, error: message });
  }

  finish(result) {
    const job = this.current;
    clearTimeout(this.timer);
    this.current = null;
    job.resolve(result);
    this.next();
  }

  next() {
    if (!this.live || this.current || !this.queue.length) return;
    this.current = this.queue.shift();
    this.timer = setTimeout(() => {   // too slow: stop the worker, answer this request, go on with a new one
      this.worker.terminate();
      this.live = false;
      this.finish({ ok: false, timeout: true, error: TOO_LONG });
      this.start();
    }, TIMEOUT_MS);
    this.worker.postMessage({ id: this.current.id, text: this.current.text });
  }

  // Resolves to the engine's answer. lane: a newer request in the same lane replaces one that still waits (for sliders);
  // the replaced one resolves to {ok: false, stale: true}.
  ask(command, fields, lane) {
    if (this.failed) return Promise.resolve({ ok: false, error: this.failed });
    return new Promise((resolve) => {
      if (lane) this.queue = this.queue.filter((j) => { if (j.lane === lane) j.resolve({ ok: false, stale: true }); return j.lane !== lane; });
      this.queue.push({ id: Engine.id = (Engine.id || 0) + 1, text: encode(command, fields), lane, resolve });
      this.next();
    });
  }
}
