// The page as a journey: blocks come into focus as you reach them, a rail of marks shows where you are,
// pieces drift down past the reader, and a ring trails the pointer. All of it is extra: the page reads the
// same without this file, and under reduced motion or Save-Data none of it runs.
// Optional attributes on its script tag: data-drift (pages, scales or glyphs), data-reveal and data-marks (selectors).
(() => {
  const me = document.currentScript, root = document.documentElement;
  if (matchMedia("(prefers-reduced-motion: reduce)").matches || navigator.connection?.saveData) return;
  const kind = me?.dataset.drift || "glyphs", reveal = me?.dataset.reveal || "main .view-head, main h2, main .r-card, main .card", marksAt = me?.dataset.marks || "main h1, main h2";
  root.classList.add("jr");

  // ---- blocks come into focus: once, as each first comes on screen
  const seen = new WeakSet();
  const arrive = (el) => {
    el.classList.add("jr-in"); show.unobserve(el);
    // once it has arrived the element gets its own transitions back
    setTimeout(() => el.classList.remove("jr-wait", "jr-in"), 900);
  };
  const show = new IntersectionObserver((es) => es.forEach((e) => { if (e.isIntersecting) arrive(e.target); }));
  const sweep = () => { if (innerHeight + scrollY >= root.scrollHeight - 4) document.querySelectorAll(".jr-wait:not(.jr-in)").forEach((el) => { if (el.offsetParent && el.getBoundingClientRect().top < innerHeight + 60) arrive(el); }); };
  const watch = () => document.querySelectorAll(reveal).forEach((el) => {
    if (seen.has(el)) return; seen.add(el);
    // what is already on screen at first sight stays as it is: nothing that was readable disappears
    const r = el.getBoundingClientRect(); if (r.height && r.top < innerHeight && r.bottom > 0) return;
    el.classList.add("jr-wait"); show.observe(el);
  });
  addEventListener("beforeprint", () => document.querySelectorAll(".jr-wait").forEach((el) => el.classList.add("jr-in")));

  // ---- the rail: one mark per heading on show
  const rail = document.createElement("nav"); rail.className = "jr-rail"; rail.setAttribute("aria-label", "Sections of this page"); rail.hidden = true;
  let marks = [];
  const rebuild = () => {
    const heads = [...document.querySelectorAll(marksAt)].filter((h) => h.offsetParent && h.textContent.trim());
    const want = heads.length < 3 ? [] : heads.slice(0, 12);
    if (want.length === marks.length && want.every((h, i) => marks[i].head === h)) return;
    rail.replaceChildren();
    marks = want.map((head) => {
      const b = document.createElement("button"), label = document.createElement("span");
      b.type = "button"; label.textContent = head.textContent.trim().slice(0, 48); b.append(label);
      b.addEventListener("click", () => head.scrollIntoView({ behavior: "smooth", block: "start" }));
      rail.append(b); return { head, b };
    });
    rail.hidden = !marks.length; mark();
  };
  const mark = () => {
    let on = marks[0];
    for (const m of marks) if (m.head.getBoundingClientRect().top < innerHeight * .45) on = m;
    if (marks.length && innerHeight + scrollY >= root.scrollHeight - 4) on = marks.at(-1);
    for (const m of marks) m === on ? m.b.setAttribute("aria-current", "true") : m.b.removeAttribute("aria-current");
  };

  // ---- what drifts: torn slips of pages, serpent scales, or the characters the drone is drawn with.
  // Each piece is one element moved by CSS alone (css/journey.css), so the page does no work for it.
  const sky = document.createElement("div"); sky.className = `jr-sky jr-${kind}`; sky.setAttribute("aria-hidden", "true");
  const rnd = (a, b) => a + Math.random() * (b - a), GLYPHS = "01+:/<>#%";
  for (let i = 0, n = innerWidth < 700 ? 9 : 18; i < n; i++) {
    const bit = document.createElement("i"), near = rnd(.35, 1);
    if (kind === "glyphs") bit.textContent = GLYPHS[Math.floor(rnd(0, GLYPHS.length))];
    bit.style.left = `${rnd(0, 100)}%`; bit.style.opacity = (.14 + .36 * near).toFixed(2); bit.style.scale = near.toFixed(2);
    const fall = rnd(17, 34) / (.6 + near); bit.style.animationDuration = `${fall}s`; bit.style.animationDelay = `${-rnd(0, fall)}s`;
    sky.append(bit);
  }

  // ---- the pointer ring (a mouse only)
  const fine = matchMedia("(hover: hover) and (pointer: fine)").matches, ring = document.createElement("div");
  ring.className = "jr-ring"; ring.setAttribute("aria-hidden", "true");
  if (fine) addEventListener("pointermove", (e) => {
    ring.style.translate = `${e.clientX}px ${e.clientY}px`;
    ring.classList.add("jr-on"); ring.classList.toggle("jr-hot", !!e.target.closest?.("a, button, input, select, textarea, summary, label"));
  }, { passive: true });
  root.addEventListener("pointerleave", () => ring.classList.remove("jr-on"));

  // one switch holds everything still; the 3D scenes read the same class. A page with its own "Stop time" uses that.
  const hold = document.createElement("button"); hold.type = "button"; hold.className = "jr-pause";
  const setHold = (on) => { root.classList.toggle("jr-paused", on); hold.textContent = on ? "Resume motion" : "Pause motion"; };
  setHold((() => { try { return localStorage.getItem("jr-paused") === "1"; } catch { return false; } })());
  hold.addEventListener("click", () => { const on = !root.classList.contains("jr-paused"); setHold(on); try { localStorage.setItem("jr-paused", on ? "1" : "0"); } catch { /* this visit only */ } });

  let due = 0;
  const later = () => { if (!due) due = setTimeout(() => { due = 0; watch(); rebuild(); }, 120); };
  const start = () => {
    document.body.append(sky, rail); if (fine) document.body.append(ring);
    if (!document.getElementById("stop-time")) document.body.append(hold);
    watch(); rebuild();
    addEventListener("resize", later);
    addEventListener("scroll", () => { mark(); sweep(); }, { passive: true });
    // pages that redraw themselves
    new MutationObserver(later).observe(document.querySelector("main") || document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["hidden"] });
  };
  document.readyState === "loading" ? addEventListener("DOMContentLoaded", start, { once: true }) : start();
})();
