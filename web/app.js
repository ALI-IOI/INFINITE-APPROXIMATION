/* app.js - page script: reads the form, asks the C++ engine (in a Web Worker) to simulate, draws the result.
   No mathematics happens here: every number on the graph comes from C++ (src/, built to web/ortho.wasm). */
(function () {
  "use strict";
  var $ = function (id) { return document.getElementById(id); };
  var cv = $("cv"), ctx = cv.getContext("2d");
  var data = null;            // last result from C++
  var lastInputs = null;      // the inputs of the last successful simulation
  var view = null;
  var REDUCE = window.matchMedia && matchMedia("(prefers-reduced-motion: reduce)").matches;
  var progress = 1, animStart = 0, ANIM_MS = REDUCE ? 350 : 3200;  // reduced motion: a short reveal

  var EXAMPLES = [
    // v = view [x min, x max, y min, y max], chosen so the curves fill the graph (default −5…5, −4…4)
    { label: "y = c x²", type: "explicit", eq: "y = c x^2", c: "-2, -1, -0.5, -0.25, 0.25, 0.5, 1, 2", n: 8, v: [-4, 4, -3, 3] },
    { label: "x² + y² = c", type: "implicit", eq: "x^2 + y^2 = c", c: "1 to 16", n: 6 },
    { label: "xy = c", type: "implicit", eq: "xy = c", c: "-4, -2, -1, 1, 2, 4", n: 6 },
    { label: "y = c eˣ", type: "explicit", eq: "y = c e^x", c: "-2 to 2", n: 9 },
    { label: "y² = 4cx", type: "implicit", eq: "y^2 = 4cx", c: "-2 to 2", n: 8 },
    { label: "y = cx", type: "explicit", eq: "y = cx", c: "-3 to 3", n: 7, v: [-4, 4, -3, 3] },
    { label: "(x − c)² + y² = 1", type: "implicit", eq: "(x-c)^2 + y^2 = 1", c: "-3 to 3", n: 7, v: [-4, 4, -1.5, 1.5] }
  ];

  // ---------- the C++ engine in a Web Worker, with a time limit ----------
  var TIMEOUT_MS = 4000;
  var TOO_LONG = "The calculation took longer than 4 seconds, so it was stopped. Try a simpler equation, fewer curves or a smaller view.";
  var worker = null, workerReady = false, workerLive = false, pending = {}, nextId = 1;
  // The 4 s clock for a call starts only once the current worker has loaded the engine,
  // so a restart's load time never counts against the next calculation.
  function arm(id) { if (pending[id] && !pending[id].timer) pending[id].timer = setTimeout(restartWorker, TIMEOUT_MS); }
  function fail(msg) { var el = $("loading"); el.hidden = false; el.textContent = msg; }
  function startWorker() {
    workerLive = false;
    try {
      worker = new Worker("web/worker.js");
    } catch (e) {   // e.g. the page was opened as a file: browsers do not start workers from disk
      fail("The C++ engine could not start. Open the page from a web server (for example the live site), not as a file.");
      return;
    }
    worker.onmessage = function (e) {
      var m = e.data;
      if (m.ready) { workerLive = true; Object.keys(pending).forEach(arm); if (!workerReady) { workerReady = true; engineReady(); } return; }
      if (m.failed) { fail("The C++ engine could not start. Please reload the page or update the browser."); return; }
      var p = pending[m.id];
      if (!p) return;
      delete pending[m.id];
      clearTimeout(p.timer);
      var r;
      try { r = JSON.parse(m.json); } catch (err) { r = { ok: false, error: "Invalid information: the C++ engine gave an unreadable answer." }; }
      p.resolve(r);
    };
    worker.onerror = function (e) {
      e.preventDefault();
      if (!workerReady) fail("The C++ engine could not start. Please reload the page or update the browser.");
    };
  }
  function restartWorker() {   // stops a calculation that runs too long; every waiting call gets the time-out answer
    worker.terminate();
    var list = pending;
    pending = {};
    Object.keys(list).forEach(function (id) { clearTimeout(list[id].timer); list[id].resolve({ ok: false, timeout: true, error: TOO_LONG }); });
    startWorker();
  }
  function aspect() { return cv.clientWidth / Math.max(1, cv.clientHeight); }
  function callCpp(inp, v) {
    var s = String;
    var args = [inp.type, inp.eq, inp.param, inp.c, s(inp.n), v ? s(v[0]) : inp.xmin, v ? s(v[1]) : inp.xmax,
                v ? s(v[2]) : inp.ymin, v ? s(v[3]) : inp.ymax, s(inp.traj), aspect()];
    return new Promise(function (resolve) {
      var id = nextId++;
      pending[id] = { resolve: resolve, timer: null };
      if (workerLive) arm(id);
      worker.postMessage({ id: id, args: args });
    });
  }

  // ---------- form helpers ----------
  function typeValue() { return document.querySelector("input[name=type]:checked").value; }
  function setType(t) { document.querySelector("input[name=type][value=" + t + "]").checked = true; syncSeg(); }
  function syncSeg() {   // fallback for browsers without :has()
    Array.prototype.forEach.call(document.querySelectorAll(".seg label"), function (l) {
      l.className = l.querySelector("input").checked ? "on" : "";
    });
  }
  function readForm() {
    return { type: typeValue(), eq: $("eq").value, param: $("param").value, c: $("cvals").value,
             n: $("ncurves").value, xmin: $("xmin").value, xmax: $("xmax").value,
             ymin: $("ymin").value, ymax: $("ymax").value, traj: $("ntraj").value.trim() || "12" };  // optional: empty means the default 12
  }
  function fillForm(f) {
    setType(f.type);
    $("eq").value = f.eq; $("param").value = f.param; $("cvals").value = f.c; $("ncurves").value = f.n;
    $("xmin").value = f.xmin; $("xmax").value = f.xmax; $("ymin").value = f.ymin; $("ymax").value = f.ymax;
    $("ntraj").value = f.traj;
  }
  function submitForm() { $("form").dispatchEvent(new Event("submit", { cancelable: true })); }
  function showGraph() {   // phones/tablets: bring the graph into view
    if (window.innerWidth <= 1020) $("plot").scrollIntoView({ behavior: REDUCE ? "auto" : "smooth", block: "center" });
  }
  EXAMPLES.forEach(function (ex) {
    var b = document.createElement("button");
    b.type = "button"; b.className = "ex"; b.textContent = ex.label;
    b.disabled = true;   // enabled once the C++ engine has loaded
    b.addEventListener("click", function (e) {
      var v = ex.v || [-5, 5, -4, 4];
      fillForm({ type: ex.type, eq: ex.eq, param: "c", c: ex.c, n: ex.n, xmin: v[0], xmax: v[1], ymin: v[2], ymax: v[3], traj: $("ntraj").value });
      lastAdjustedEq = norm(ex.eq);   // an example's own values already work: do not auto-adjust them
      clearTimeout(eqTimer); clearErrors(); autoNote = "";
      submitForm();   // the form keeps its scroll position (no focus jump to the equation box)
      if (e.isTrusted) showGraph();
    });
    $("examples").appendChild(b);
  });
  Array.prototype.forEach.call(document.querySelectorAll("input[name=type]"), function (r) { r.addEventListener("change", syncSeg); });
  syncSeg();

  // ---------- the state in the address (#type=...&eq=...): a link opens the same graph ----------
  var FIELDS = { type: "type", eq: "eq", p: "param", c: "c", n: "n", xmin: "xmin", xmax: "xmax", ymin: "ymin", ymax: "ymax", k: "traj" };
  function stateHash(inp) {
    var q = new URLSearchParams();
    Object.keys(FIELDS).forEach(function (k) { q.set(k, String(inp[FIELDS[k]])); });
    return "#" + q.toString();
  }
  function stateFromHash(hash) {
    var q = new URLSearchParams(hash.replace(/^#/, "")), f = {};
    if (!q.get("eq")) return null;
    var defaults = readForm();
    Object.keys(FIELDS).forEach(function (k) {
      var v = q.get(k);
      f[FIELDS[k]] = v === null ? defaults[FIELDS[k]] : v.slice(0, 300);   // the C++ engine refuses more anyway
    });
    if (f.type !== "explicit" && f.type !== "implicit") f.type = defaults.type;
    return f;
  }
  var writtenHash = "";
  function writeHash(inp) {
    writtenHash = stateHash(inp);
    if (location.hash !== writtenHash) history.replaceState(null, "", writtenHash);
  }
  function restoreFromHash() {   // true when the address held a state
    var f = stateFromHash(location.hash);
    if (!f) return false;
    fillForm(f);
    lastAdjustedEq = norm(f.eq);   // values from a link are used as they are
    clearErrors(); autoNote = "";
    submitForm();
    return true;
  }
  window.addEventListener("hashchange", function () {
    if (workerReady && location.hash !== writtenHash) restoreFromHash();
  });

  // ---------- display only: write x^2 as x with a raised 2 ----------
  function pretty(el, text) {
    el.textContent = "";
    var re = /\^(\((?:[^()]|\([^()]*\))*\)|[0-9.]+|[a-zA-Z])/g, last = 0, m;
    while ((m = re.exec(text))) {
      el.appendChild(document.createTextNode(text.slice(last, m.index)));
      var e = m[1];
      if (e.charAt(0) === "(" && /^\([^()]*\)$/.test(e)) e = e.slice(1, -1);
      var sup = document.createElement("sup"); sup.textContent = e; el.appendChild(sup);
      last = re.lastIndex;
    }
    el.appendChild(document.createTextNode(text.slice(last)));
  }

  // ---------- messages: errors appear next to the box they are about ----------
  function status(kind, text) { var el = $("status"); el.className = "status " + kind; el.textContent = text; }
  function clearErrors() {
    $("eq").removeAttribute("aria-invalid");
    $("eq-err").textContent = "";
    if ($("status").classList.contains("bad")) status("", "");
  }
  function showError(r) {
    var msg = r.error || "Invalid information.";
    if (r.field !== "equation" && msg.indexOf("'Equation of the family'") < 0) { status("bad", msg); $("tuning").open = true; return; }   // every other box is under Fine tuning
    status("", "");
    var box = $("eq-err"), eq = $("eq").value, m = /at position (\d+)/.exec(msg);
    box.textContent = "";
    var p = document.createElement("p"); p.textContent = msg; box.appendChild(p);
    if (m && +m[1] >= 1 && +m[1] <= eq.length) {   // show where: the equation with the character marked
      var i = +m[1] - 1, from = Math.max(0, i - 24), to = Math.min(eq.length, i + 25);
      var code = document.createElement("code"), mark = document.createElement("mark");
      code.appendChild(document.createTextNode((from > 0 ? "…" : "") + eq.slice(from, i)));
      mark.textContent = eq.charAt(i) === " " ? " " : eq.charAt(i);
      code.appendChild(mark);
      code.appendChild(document.createTextNode(eq.slice(i + 1, to) + (to < eq.length ? "…" : "")));
      box.appendChild(code);
    }
    $("eq").setAttribute("aria-invalid", "true");
  }

  // ---------- New equation: choose the type, parameter letter and values automatically ----------
  // The C++ engine judges every try; this code only keeps the try that shows the most curves.
  var FUNCS = ["asinh", "acosh", "atanh", "asin", "acos", "atan", "sinh", "cosh", "tanh", "sqrt", "sin", "cos", "tan", "exp", "log", "abs", "ln", "pi"];
  var TRIES = [
    { c: "-3 to 3", n: 7 }, { c: "1 to 16", n: 6 }, { c: "-4, -2, -1, 1, 2, 4", n: 6 }, { c: "-2 to 2", n: 9 }, { c: "0.5 to 4", n: 8 },
    { c: "1 to 9", n: 9 }, { c: "-1 to 1", n: 9 }, { c: "-10 to 10", n: 9 }, { c: "0.1 to 1", n: 7 }, { c: "1 to 50", n: 8 }
  ];
  function norm(s) { return s.replace(/\s+/g, "").toLowerCase(); }
  var lastAdjustedEq = norm($("eq").value);
  function letters(s) {          // the one-letter names left after removing function names and numbers such as 1e-3
    s = s.toLowerCase().replace(/[0-9.]+e[+-]?[0-9]+/g, " ");
    FUNCS.forEach(function (f) { s = s.split(f).join(" "); });
    var out = {}; (s.match(/[a-z]/g) || []).forEach(function (ch) { out[ch] = true; });
    return out;
  }
  function guessForm(eq) {       // y = f(x) alone on the left -> explicit; a single unknown letter -> the parameter
    var parts = eq.split("="), all = letters(eq);
    var names = Object.keys(all).filter(function (ch) { return "xye".indexOf(ch) < 0; });
    var cur = $("param").value.trim().toLowerCase();
    var param = names.indexOf(cur) >= 0 ? cur : names.length === 1 ? names[0] :
      names.indexOf("c") >= 0 ? "c" : names.indexOf("k") >= 0 ? "k" : names[0] || cur;
    var explicit = parts.length === 2 && /^\s*y\s*$/.test(parts[0]) && !letters(parts[1]).y;
    return { type: explicit ? "explicit" : "implicit", param: param };
  }
  function score(r) {            // how much of the result is on screen; 0 = nothing useful
    if (!r.ok) return 0;
    var v = r.view;
    function seen(list) {
      var k = 0;
      list.forEach(function (cu) {
        var p = cu.pts, inside = 0;
        for (var i = 0; i + 1 < p.length; i += 2)
          if (p[i] >= v[0] && p[i] <= v[1] && p[i + 1] >= v[2] && p[i + 1] <= v[3]) inside++;
        if (inside >= 8) k++;
      });
      return k;
    }
    var fam = seen(r.family), ort = seen(r.ortho);
    if (fam < 2 || ort < 1) return 0;
    return 2 * Math.min(fam, 9) + Math.min(ort, 12) + Math.min(r.check.crossings || 0, 40) / 4;
  }
  async function autoAdjust(token) {   // fills the form with the best try; returns {note}, {error} or {stale}
    var base = readForm(), g = guessForm(base.eq), best = null, bestScore = 0, firstError = null;
    for (var i = 0; i < TRIES.length; i++) {
      var inp = { type: g.type, eq: base.eq, param: g.param, c: TRIES[i].c, n: TRIES[i].n,
                  xmin: base.xmin, xmax: base.xmax, ymin: base.ymin, ymax: base.ymax, traj: "6" };
      var r = await callCpp(inp, null);
      if (token !== runToken) return { stale: true };
      if (r.timeout) return { error: r };
      var sc = score(r);
      if (!r.ok && !firstError) firstError = r;
      if (!r.ok && r.field === "equation") break;   // the equation itself is wrong: other values cannot help
      if (sc > bestScore) { bestScore = sc; best = inp; }
    }
    lastAdjustedEq = norm(base.eq);
    if (!best) return { error: firstError || { ok: false, error: "Invalid information: no values of the parameter draw curves in this view." } };
    setType(best.type);
    $("param").value = best.param; $("cvals").value = best.c; $("ncurves").value = best.n;
    return { note: "Set automatically: " + best.type + ", parameter " + best.param + " = " + best.c + " (" + best.n + " curves)." };
  }
  var eqTimer = 0, autoNote = "", runToken = 0;
  // once the user edits the type, letter or values themselves, their values win over the automatic ones
  ["param", "cvals", "ncurves"].forEach(function (id) {
    $(id).addEventListener("input", function () { clearTimeout(eqTimer); lastAdjustedEq = norm($("eq").value); });
  });
  Array.prototype.forEach.call(document.querySelectorAll("input[name=type]"), function (r) {
    r.addEventListener("change", function () { clearTimeout(eqTimer); lastAdjustedEq = norm($("eq").value); });
  });
  $("eq").addEventListener("input", function () {
    clearTimeout(eqTimer);
    eqTimer = setTimeout(async function () {   // runs 0.9 s after the last key
      if (!workerReady || !$("eq").value.trim() || norm($("eq").value) === lastAdjustedEq) return;
      var token = ++runToken;
      var a = await autoAdjust(token);
      if (a.stale) return;
      if (a.error) { setBusy(false); showError(a.error); return; }   // still typing: say what is wrong, no pop-up
      clearErrors();
      autoNote = a.note;
      submitForm();
    }, 900);
  });

  // ---------- Simulate ----------
  function setBusy(on) { $("simulate").disabled = on; $("simulate").textContent = on ? "Simulating…" : "Simulate"; }
  $("form").addEventListener("submit", async function (e) {
    e.preventDefault();
    if (!workerReady) return;
    var user = e.isTrusted, token = ++runToken;
    clearTimeout(eqTimer);
    setBusy(true);
    if (header) header.work();                      // the serpent moves while the engine works and the curves grow
    if (norm($("eq").value) !== lastAdjustedEq) {   // a new equation submitted before the pause ended
      var a = await autoAdjust(token);
      if (a.stale) return;
      if (a.note) autoNote = a.note;
      if (a.error && a.error.timeout) { setBusy(false); showError(a.error); return; }
    }
    var inp = readForm();
    var r = await callCpp(inp, null);
    if (token !== runToken) return;
    setBusy(false);
    if (!r.ok) { autoNote = ""; showError(r); return; }
    clearErrors();
    status("ok", "The information is valid. " + (autoNote ? autoNote + " " : "") + "Drawing the simulation…");
    lastInputs = inp;
    writeHash(inp);
    if (user) showGraph();
    setResult(r, true);
  });

  function setResult(r, animate) {
    data = r;
    view = r.view.slice();
    pretty($("lg-fam-eq"), r.steps[0] ? r.steps[0].math : "");
    pretty($("lg-ort-eq"), r.closedForm ? r.closedForm.split("⇒").pop().replace(/\(k = .*\)/, "").trim() : "(RK4, numerical)");
    cv.setAttribute("aria-label", "Graph of the family " + $("lg-fam-eq").textContent + " and its orthogonal trajectories " + $("lg-ort-eq").textContent);
    var ol = $("steps"); ol.textContent = "";
    var jobs = [];   // math to typeset with KaTeX once it has loaded; the plain text shows until then (and stays if KaTeX cannot load)
    r.steps.forEach(function (st) {
      var li = document.createElement("li");
      var t = document.createElement("span"); t.className = "t"; t.textContent = st.title;
      var m = document.createElement("span"); m.className = "m"; pretty(m, st.math);
      li.appendChild(t); li.appendChild(m); ol.appendChild(li);
      if (st.tex) jobs.push({ el: m, tex: st.tex, say: st.say });
    });
    showCheck(r);
    jobs = jobs.concat(showVerification(r));
    typesetAll(jobs, r);
    ["copy-link", "save-png", "save-svg"].forEach(function (id) { $(id).disabled = false; });
    playAnyway = false;
    if (animate) { progress = 0; animStart = performance.now(); requestAnimationFrame(tick); }
    else tick(Infinity);   // straight to the finished picture and its message
  }
  function showCheck(r) {
    var c = r.check, el = $("check");
    el.textContent = "";
    if (!(c.crossings > 0)) { el.textContent = "No crossings inside the view to check."; return; }
    function b(t) { var x = document.createElement("b"); x.textContent = t; el.appendChild(x); }
    function t(s) { el.appendChild(document.createTextNode(s)); }
    t("Perpendicularity check (C++): "); b(String(c.crossings)); t(" crossings tested, largest |cos θ| = ");
    b(Number(c.maxAbsCos).toPrecision(2));
    t(" (smallest angle " + Number(c.minAngleDeg).toFixed(2) + "°), average |cos θ| = " + Number(c.meanAbsCos).toPrecision(2) +
      (c.skipped ? ". Skipped " + c.skipped + " crossings at singular points or sharp bends." : ".") +
      " Computed in " + Math.round(r.ms) + " ms.");
  }

  // ---------- verification by substitution (the numbers and the LaTeX come from C++) ----------
  function showVerification(r) {
    var v = r.verification, el = $("verify"), jobs = [];
    el.textContent = "";
    el.hidden = !v;
    if (!v) return jobs;
    function node(tag, text, cls) { var x = document.createElement(tag); if (cls) x.className = cls; x.textContent = text; return x; }
    var head = node("b", "Verification by substitution (C++): ");
    var body = document.createElement("span");
    if (v.method === "symbolic") {
      head.appendChild(document.createTextNode(v.holds ? "exact" : "not confirmed"));
      body.appendChild(document.createTextNode(" The slope of the family times the slope of the trajectories simplifies to " + v.product +
        ", using the trajectory slope from " + v.against + ": "));
      var eq = node("span", "(" + v.familySlope + ")·(" + v.trajectorySlope + ") = " + v.product, "veq");
      body.appendChild(eq);
      jobs.push({ el: eq, tex: v.equationTex, say: v.say });
    } else if (v.method === "numeric") {
      head.appendChild(document.createTextNode(v.holds ? "numerical" : "not confirmed"));
      body.appendChild(document.createTextNode(" At " + v.samples + " points along the trajectories the angle between the two curves " +
        (v.samples ? "is within " + (Math.asin(Math.min(1, v.maxDeviation)) * 180 / Math.PI).toPrecision(2) + "° of a right angle (accepted: under " + (Math.asin(v.tolerance) * 180 / Math.PI).toFixed(1) + "°). " : "could not be measured. ") +
        (v.skippedSamples ? v.skippedSamples + " points were skipped at singular points or sharp bends. " : "") + v.note));
    } else {
      head.appendChild(document.createTextNode("by direction"));
      body.appendChild(document.createTextNode(" " + v.note));
    }
    el.appendChild(head); el.appendChild(body);
    return jobs;
  }

  // ---------- KaTeX: loaded only when there is math to show, so the first paint stays light ----------
  var katexPromise = null;
  function loadKatex() {
    if (window.katex) return Promise.resolve(window.katex);
    if (!katexPromise) katexPromise = new Promise(function (resolve) {
      var link = document.createElement("link");
      link.rel = "stylesheet"; link.href = "web/vendor/katex/katex.min.css";
      document.head.appendChild(link);
      var sc = document.createElement("script");
      sc.src = "web/vendor/katex/katex.min.js";
      sc.onload = function () { resolve(window.katex || null); };
      sc.onerror = function () { katexPromise = null; resolve(null); };
      document.head.appendChild(sc);
    });
    return katexPromise;
  }
  // Replaces the plain text in job.el by KaTeX output (HTML for the eyes, MathML for assistive technology)
  // plus a hidden plain-English reading written by the engine.
  function typesetAll(jobs, forResult) {
    if (!jobs.length) return;
    loadKatex().then(function (katex) {
      if (!katex || data !== forResult) return;   // KaTeX did not load: the plain text stays; or a newer result replaced this one
      jobs.forEach(function (j) {
        var span = document.createElement("span"); span.className = "tex";
        try { katex.render(j.tex, span, { throwOnError: false, output: "htmlAndMathml" }); } catch (e) { return; }
        var say = document.createElement("span"); say.className = "r-sr"; say.textContent = j.say;
        j.el.textContent = "";
        j.el.appendChild(say); j.el.appendChild(span);
        if (span.scrollWidth > span.clientWidth + 1) {   // a long formula scrolls sideways: let the keyboard reach it
          span.tabIndex = 0; span.setAttribute("role", "group"); span.setAttribute("aria-label", "Formula, scrolls sideways");
        }
      });
    });
  }

  // ---------- animation ----------
  // "Pause motion" (web/journey.js) jumps to the finished picture; Replay, pressed while paused, still plays: it was asked for
  var playAnyway = false;
  function paused() { return document.documentElement.classList.contains("jr-paused"); }
  function tick(now) {
    progress = paused() && !playAnyway ? 1 : Math.min(1, (now - animStart) / ANIM_MS);
    draw();
    if (progress < 1) requestAnimationFrame(tick);
    else if ($("status").classList.contains("ok")) { status("ok", "The information is valid." + (autoNote ? " " + autoNote : "")); autoNote = ""; }
  }
  $("replay").addEventListener("click", function () {
    if (!data) return; playAnyway = paused(); progress = 0; animStart = performance.now(); requestAnimationFrame(tick);
  });

  // ---------- drawing (the same code draws on the canvas and into the SVG file) ----------
  var needsDraw = false;
  function requestDraw() { if (!needsDraw) { needsDraw = true; requestAnimationFrame(function () { needsDraw = false; draw(); }); } }
  function requestRepaint() { requestAnimationFrame(function () { draw(true); }); }   // new colours: the 3D floor and skins change too
  function css(name) { return getComputedStyle(document.documentElement).getPropertyValue(name).trim(); }
  function niceStep(raw) {
    var p = Math.pow(10, Math.floor(Math.log(raw) / Math.LN10)), f = raw / p;
    return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
  }
  function fmt(v, step) {
    if (Math.abs(v) < step * 1e-6) return "0";
    var d = Math.max(0, -Math.floor(Math.log(step) / Math.LN10 + 1e-9));
    return v.toFixed(d).replace("-", "−");
  }
  function resize() {
    var dpr = Math.min(window.devicePixelRatio || 1, 2);
    var w = Math.round(cv.clientWidth * dpr), h = Math.round(cv.clientHeight * dpr);
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  function draw(repaint) { resize(); paint(ctx, cv.clientWidth, cv.clientHeight); sync3d(repaint === true); }
  function paint(ctx, W, H, gridOnly) {   // gridOnly: the floor of the 3D plot
    ctx.fillStyle = css("--plot-bg"); ctx.fillRect(0, 0, W, H);
    if (!view) return;
    var sx = W / (view[1] - view[0]), sy = H / (view[3] - view[2]);
    var X = function (x) { return (x - view[0]) * sx; }, Y = function (y) { return H - (y - view[2]) * sy; };

    // grid
    var step = niceStep((view[1] - view[0]) / Math.max(2, W / 95));
    var minor = step / ((step / Math.pow(10, Math.floor(Math.log(step) / Math.LN10 + 1e-9))) === 2 ? 4 : 5);
    function lines(s, color) {
      ctx.strokeStyle = color; ctx.lineWidth = 1; ctx.beginPath();
      for (var x = Math.ceil(view[0] / s) * s; x <= view[1]; x += s) { var px = Math.round(X(x)) + 0.5; ctx.moveTo(px, 0); ctx.lineTo(px, H); }
      for (var y = Math.ceil(view[2] / s) * s; y <= view[3]; y += s) { var py = Math.round(Y(y)) + 0.5; ctx.moveTo(0, py); ctx.lineTo(W, py); }
      ctx.stroke();
    }
    lines(minor, css("--grid-minor"));
    lines(step, css("--grid-major"));
    // axes
    var ax = Math.min(Math.max(X(0), 0), W), ay = Math.min(Math.max(Y(0), 0), H);
    ctx.strokeStyle = css("--axis"); ctx.lineWidth = 1.5; ctx.beginPath();
    if (X(0) >= 0 && X(0) <= W) { ctx.moveTo(X(0), 0); ctx.lineTo(X(0), H); }
    if (Y(0) >= 0 && Y(0) <= H) { ctx.moveTo(0, Y(0)); ctx.lineTo(W, Y(0)); }
    ctx.stroke();
    // labels (stay on screen when an axis is off-screen, like Desmos)
    ctx.fillStyle = css("--label"); ctx.font = "12px " + css("--r-mono");
    ctx.textAlign = "center"; ctx.textBaseline = "top";
    var ly = Math.min(Math.max(ay + 5, 4), H - 18);
    for (var x = Math.ceil(view[0] / step) * step; x <= view[1]; x += step)
      if (Math.abs(x) > step * 1e-6 && X(x) > 12 && X(x) < W - 12) ctx.fillText(fmt(x, step), X(x), ly);  // not cut off at the sides
    ctx.textAlign = "right"; ctx.textBaseline = "middle";
    var lx = Math.min(Math.max(ax - 6, 30), W - 4);
    for (var y = Math.ceil(view[2] / step) * step; y <= view[3]; y += step)
      if (Math.abs(y) > step * 1e-6 && Y(y) > 26 && Y(y) < H - 10) ctx.fillText(fmt(y, step), lx, Y(y));  // clear of the edges and the "y"
    ctx.textAlign = "right"; ctx.textBaseline = "top";
    if (X(0) >= 0 && X(0) <= W && Y(0) >= 0 && Y(0) <= H) ctx.fillText("0", X(0) - 5, Y(0) + 5);
    // axis names
    ctx.font = "italic 15px " + css("--r-serif");
    ctx.textAlign = "right"; ctx.textBaseline = "bottom"; ctx.fillText("x", W - 6, ly - 4);
    ctx.textAlign = "left"; ctx.textBaseline = "top"; ctx.fillText("y", lx + 6, 6);

    if (!data || gridOnly) return;
    // curves: the family first, then the trajectories, one curve at a time (each starts as the previous is half drawn)
    var pf = Math.min(1, progress / 0.5), po = Math.max(0, Math.min(1, (progress - 0.5) / 0.5));
    ctx.lineJoin = "round"; ctx.lineCap = "round";
    function curves(list, frac, color, width) {
      if (frac <= 0) return;
      ctx.strokeStyle = color; ctx.lineWidth = width; ctx.beginPath();
      var len = 2 / (list.length + 1);          // share of the phase each curve takes to draw
      for (var k = 0; k < list.length; k++) {
        var fk = Math.min(1, (frac - k * len / 2) / len);
        if (fk <= 0) break;
        var p = list[k].pts, n = p.length / 2, m = Math.max(2, Math.floor(n * fk));
        ctx.moveTo(X(p[0]), Y(p[1]));
        for (var i = 1; i < m && i < n; i++) ctx.lineTo(X(p[2 * i]), Y(p[2 * i + 1]));
      }
      ctx.stroke();
    }
    curves(data.family, pf, $("col-fam").value, 2.2);
    curves(data.ortho, po, $("col-ort").value, 3.4);   // a bit thicker than the family

    // right-angle marks (small squares) at some crossings found by C++, once both families are drawn
    var mk = data.check.marks || [];
    if (progress < 1 || !mk.length) return;
    var s = 11;   // side of the square in pixels
    ctx.strokeStyle = css("--axis"); ctx.lineWidth = 1.6; ctx.lineJoin = "miter"; ctx.beginPath();
    for (var j = 0; j + 3 < mk.length; j += 4) {
      var px = X(mk[j]), py = Y(mk[j + 1]);
      var ux = mk[j + 2], uy = -mk[j + 3], vx = -uy, vy = ux;   // screen y points down; v is u turned 90°
      ctx.moveTo(px + s * ux, py + s * uy);
      ctx.lineTo(px + s * (ux + vx), py + s * (uy + vy));
      ctx.lineTo(px + s * vx, py + s * vy);
    }
    ctx.stroke();
  }
  $("col-fam").addEventListener("input", function () { $("lg-fam").style.background = this.value; requestRepaint(); });
  $("col-ort").addEventListener("input", function () { $("lg-ort").style.background = this.value; requestRepaint(); });

  // ---------- 3D: the serpents (web/serpent.js, built from scene/) are loaded after the engine has answered ----------
  var scene3d = null, plot3d = null, in3d = false, THREE_D_KEY = "ortho-view";
  function can3d() {
    try { var g = document.createElement("canvas").getContext("webgl2"); if (!g) return false; var x = g.getExtension("WEBGL_lose_context"); if (x) x.loseContext(); return true; } catch (e) { return false; }
  }
  function load3d() { return scene3d || (scene3d = import("./serpent.js")); }
  function sync3d(repaint) {
    if (!plot3d || !in3d || !data) return;
    plot3d.update({ data: data, view: view, progress: progress, repaint: repaint,
      paintFloor: function (g, W, H) { paint(g, W, H, true); },
      colors: { dark: isDark(), ortho: $("col-ort").value, family: $("col-fam").value, axis: css("--axis") } });
  }
  function hint() { $("hint").textContent = in3d ? "Drag to turn · wheel or pinch to come closer" : "Drag to move · wheel or pinch to zoom"; }
  async function set3d(on, remember) {
    if (on && !plot3d) {
      $("mode3d").disabled = true;
      try { plot3d = await (await load3d()).createPlot($("plot"), "web/serpent.glb"); plot3d.onLost(function () { set3d(false); $("mode3d").hidden = true; }); }
      catch (e) { console.warn("The 3D plot could not start; the flat graph stays.", e); $("mode3d").hidden = true; return; }
      $("mode3d").disabled = false;
    }
    in3d = on;
    if (plot3d) plot3d.show(on);
    $("mode3d").textContent = on ? "Flat view" : "3D view";
    $("save-svg").title = on ? "Saves the flat graph" : "";
    hint(); draw(true);
    if (remember) try { localStorage.setItem(THREE_D_KEY, on ? "3d" : "flat"); } catch (e) {}
  }
  var header = null;
  async function start3d() {
    if (!can3d()) return;
    $("mode3d").hidden = false;
    var choice = null; try { choice = localStorage.getItem(THREE_D_KEY); } catch (e) {}
    var light = REDUCE || (navigator.connection && navigator.connection.saveData);
    if (!light) load3d().then(function (m) { return m.createHeader($("serpent"), "web/serpent.glb"); })
      .then(function (h) { header = h; h.setTheme(isDark()); }).catch(function (e) { console.warn("The header serpent could not start; its picture stays.", e); });
    if (choice === "3d" || (!light && choice !== "flat")) await set3d(true);
  }
  $("mode3d").addEventListener("click", function () { set3d(!in3d, true); });

  // ---------- export: PNG from the canvas, SVG drawn by paint() into a small canvas-like recorder ----------
  function download(href, name) {
    var a = document.createElement("a");
    a.href = href; a.download = name;
    document.body.appendChild(a); a.click(); a.remove();
  }
  function finished() { progress = 1; draw(); }   // export the whole picture, even during the animation
  $("save-png").addEventListener("click", function () {
    if (!data) return;
    finished();
    download(in3d ? plot3d.image() : cv.toDataURL("image/png"), "orthogonal-trajectories.png");
  });
  function SvgRecorder() { this.out = []; this.d = []; }
  SvgRecorder.prototype = {
    fillRect: function (x, y, w, h) { this.out.push('<rect x="' + n2(x) + '" y="' + n2(y) + '" width="' + n2(w) + '" height="' + n2(h) + '" fill="' + attr(this.fillStyle) + '"/>'); },
    beginPath: function () { this.d = []; },
    moveTo: function (x, y) { this.d.push("M" + n2(x) + " " + n2(y)); },
    lineTo: function (x, y) { this.d.push("L" + n2(x) + " " + n2(y)); },
    stroke: function () {
      if (!this.d.length) return;
      this.out.push('<path d="' + this.d.join("") + '" fill="none" stroke="' + attr(this.strokeStyle) + '" stroke-width="' + this.lineWidth +
                    '" stroke-linejoin="' + (this.lineJoin || "miter") + '" stroke-linecap="' + (this.lineCap || "butt") + '"/>');
    },
    fillText: function (t, x, y) {
      var anchor = { center: "middle", right: "end", left: "start" }[this.textAlign] || "start";
      var base = { top: "hanging", middle: "central", bottom: "text-after-edge" }[this.textBaseline] || "auto";
      this.out.push('<text x="' + n2(x) + '" y="' + n2(y) + '" fill="' + attr(this.fillStyle) + '" text-anchor="' + anchor +
                    '" dominant-baseline="' + base + '" style="font:' + attr(this.font) + '">' + attr(t) + "</text>");
    }
  };
  function n2(v) { return String(Math.round(v * 100) / 100); }
  function attr(s) { return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;"); }
  $("save-svg").addEventListener("click", function () {
    if (!data) return;
    finished();
    var W = cv.clientWidth, H = cv.clientHeight, rec = new SvgRecorder();
    paint(rec, W, H);
    var svg = '<svg xmlns="http://www.w3.org/2000/svg" width="' + W + '" height="' + H + '" viewBox="0 0 ' + W + " " + H + '">\n' +
              "<title>" + attr("Family " + $("lg-fam-eq").textContent + " and its orthogonal trajectories " + $("lg-ort-eq").textContent) + "</title>\n" +
              rec.out.join("\n") + "\n</svg>\n";
    var url = URL.createObjectURL(new Blob([svg], { type: "image/svg+xml" }));
    download(url, "orthogonal-trajectories.svg");
    setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
  });
  $("copy-link").addEventListener("click", function () {
    var url = location.href;
    function shown() { status("ok", "Copy this link to share the graph: " + url); }
    if (navigator.clipboard && navigator.clipboard.writeText)
      navigator.clipboard.writeText(url).then(function () { status("ok", "Link copied. It opens this graph with the same inputs."); }, shown);
    else shown();
  });

  // ---------- pan and zoom ----------
  var recomputeTimer = 0;
  function afterViewChange() {
    requestDraw();
    clearTimeout(recomputeTimer);
    recomputeTimer = setTimeout(async function () {
      if (!data || !lastInputs) return;
      var a = data.area, w = view[1] - view[0], aw = a[1] - a[0];
      var outside = view[0] < a[0] || view[1] > a[1] || view[2] < a[2] || view[3] > a[3];
      if (outside || w < aw / 4) {          // ask C++ for curves of the new region
        var token = runToken, keep = view.slice();
        var r = await callCpp(lastInputs, keep);
        if (token !== runToken) return;    // a new simulation started meanwhile
        if (r.ok) { setResult(r, false); view = keep; draw(); }
        else status("bad", r.error);
      }
    }, 220);
  }
  function zoomAt(px, py, factor) {
    if (!view) return;
    var W = cv.clientWidth, H = cv.clientHeight;
    var wx = view[0] + px / W * (view[1] - view[0]), wy = view[3] - py / H * (view[3] - view[2]);
    view = [wx + (view[0] - wx) * factor, wx + (view[1] - wx) * factor, wy + (view[2] - wy) * factor, wy + (view[3] - wy) * factor];
    afterViewChange();
  }
  function panBy(dx, dy) {
    var kx = (view[1] - view[0]) / cv.clientWidth, ky = (view[3] - view[2]) / cv.clientHeight;
    view = [view[0] - dx * kx, view[1] - dx * kx, view[2] + dy * ky, view[3] + dy * ky];
    afterViewChange();
  }
  cv.addEventListener("wheel", function (e) {
    if (!view) return;
    e.preventDefault();
    var r = cv.getBoundingClientRect();
    zoomAt(e.clientX - r.left, e.clientY - r.top, Math.exp(e.deltaY * (e.deltaMode === 1 ? 0.05 : 0.0015)));
  }, { passive: false });
  var pts = {}, pinchDist = 0;
  function count() { return Object.keys(pts).length; }
  cv.addEventListener("pointerdown", function (e) {
    if (!view) return;
    cv.setPointerCapture(e.pointerId); pts[e.pointerId] = { x: e.clientX, y: e.clientY };
    cv.className = "drag"; pinchDist = 0;
  });
  cv.addEventListener("pointermove", function (e) {
    var p = pts[e.pointerId]; if (!p) return;
    var ids = Object.keys(pts);
    if (ids.length === 1) { panBy(e.clientX - p.x, e.clientY - p.y); }
    else if (ids.length === 2) {
      var o = pts[ids[0] == e.pointerId ? ids[1] : ids[0]];
      var d = Math.hypot(e.clientX - o.x, e.clientY - o.y);
      if (pinchDist > 0 && d > 0) {
        var r = cv.getBoundingClientRect();
        zoomAt((e.clientX + o.x) / 2 - r.left, (e.clientY + o.y) / 2 - r.top, pinchDist / d);
      }
      pinchDist = d;
    }
    p.x = e.clientX; p.y = e.clientY;
  });
  function up(e) { delete pts[e.pointerId]; pinchDist = 0; if (!count()) cv.className = ""; }
  cv.addEventListener("pointerup", up); cv.addEventListener("pointercancel", up);
  $("zoom-in").addEventListener("click", function () { zoomAt(cv.clientWidth / 2, cv.clientHeight / 2, 1 / 1.4); });
  $("zoom-out").addEventListener("click", function () { zoomAt(cv.clientWidth / 2, cv.clientHeight / 2, 1.4); });
  $("reset").addEventListener("click", async function () {
    if (!lastInputs) return;
    var token = runToken, r = await callCpp(lastInputs, null);
    if (r.ok && token === runToken) { setResult(r, false); if (in3d) plot3d.frameView(); }
  });
  var lastW = 0, lastH = 0;
  window.addEventListener("resize", function () {
    if (cv.clientWidth === lastW && cv.clientHeight === lastH) return;
    lastW = cv.clientWidth; lastH = cv.clientHeight;
    if (view) {  // keep the centre and the scale, change only the visible size
      var cx = (view[0] + view[1]) / 2, cy = (view[2] + view[3]) / 2, k = (view[1] - view[0]) / Math.max(1, cv.width / Math.min(window.devicePixelRatio || 1, 2));
      view = [cx - k * cv.clientWidth / 2, cx + k * cv.clientWidth / 2, cy - k * cv.clientHeight / 2, cy + k * cv.clientHeight / 2];
      afterViewChange();
    } else requestDraw();
  });

  // ---------- light / dark theme (remembered in this browser) ----------
  var colorsTouched = false;
  function isDark() {
    var t = document.documentElement.getAttribute("data-theme");
    return t ? t === "dark" : window.matchMedia && matchMedia("(prefers-color-scheme: dark)").matches;
  }
  function applyTheme(t) {
    if (t) document.documentElement.setAttribute("data-theme", t);
    $("theme-label").textContent = isDark() ? "Dark" : "Light";
    document.querySelector('meta[name="theme-color"]').setAttribute("content", css("--r-bg"));  // the phone's browser bar
    if (!colorsTouched) {           // follow the theme's own curve colours
      $("col-fam").value = css("--fam").toLowerCase(); $("col-ort").value = css("--ort").toLowerCase();
    }
    $("lg-fam").style.background = $("col-fam").value; $("lg-ort").style.background = $("col-ort").value;
    if (header) header.setTheme(isDark());
    requestRepaint();
  }
  try { var saved = localStorage.getItem("ortho-theme"); if (saved === "dark" || saved === "light") applyTheme(saved); } catch (e) {}
  $("theme-btn").addEventListener("click", function () {
    var t = isDark() ? "light" : "dark";
    applyTheme(t);
    try { localStorage.setItem("ortho-theme", t); } catch (e) {}
  });
  ["col-fam", "col-ort"].forEach(function (id) { $(id).addEventListener("input", function () { colorsTouched = true; }); });
  applyTheme(null);
  if (window.matchMedia) matchMedia("(prefers-color-scheme: dark)").addEventListener("change", function () {
    if (!document.documentElement.getAttribute("data-theme")) applyTheme(null);
  });

  // ---------- start: load the C++ engine ----------
  draw();
  function engineReady() {
    $("loading").hidden = true;
    $("simulate").disabled = false;
    Array.prototype.forEach.call(document.querySelectorAll(".ex"), function (b) { b.disabled = false; });
    if (!restoreFromHash()) document.querySelector(".ex").click();  // a shared link, or the first example with its own values
    start3d();
  }
  if (typeof Worker !== "function" || typeof WebAssembly !== "object") {
    fail("This browser cannot run the C++ engine (WebAssembly in a worker). Please update the browser (Chrome, Edge, Firefox or Safari).");
    return;
  }
  startWorker();
})();
