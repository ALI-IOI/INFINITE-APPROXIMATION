// math.js - shows formulas: x^2 with a raised 2 at once, and KaTeX when it has loaded.
export function pretty(el, text) {
  el.textContent = "";
  const re = /\^(\((?:[^()]|\([^()]*\))*\)|[0-9.]+|[a-zA-Z])/g;
  let last = 0, m;
  while ((m = re.exec(text))) {
    el.append(text.slice(last, m.index));
    let e = m[1];
    if (e.charAt(0) === "(" && /^\([^()]*\)$/.test(e)) e = e.slice(1, -1);
    const sup = document.createElement("sup"); sup.textContent = e; el.append(sup);
    last = re.lastIndex;
  }
  el.append(text.slice(last));
}

// Loaded only when there is math to show, so the first paint stays light.
let katexPromise = null;
export function loadKatex() {
  if (window.katex) return Promise.resolve(window.katex);
  katexPromise ||= new Promise((resolve) => {
    const link = document.createElement("link");
    link.rel = "stylesheet"; link.href = "web/vendor/katex/katex.min.css";
    const sc = document.createElement("script");
    sc.src = "web/vendor/katex/katex.min.js";
    sc.onload = () => resolve(window.katex || null);
    sc.onerror = () => { katexPromise = null; resolve(null); };
    document.head.append(link, sc);
  });
  return katexPromise;
}

// jobs: [{el, tex, say}]. Replaces the plain text of el by KaTeX output (HTML for the eyes, MathML for assistive
// technology) plus a hidden plain-English reading. valid(): false when a newer result has replaced this one.
export async function typeset(jobs, valid = () => true) {
  jobs = jobs.filter((j) => j.tex);
  if (!jobs.length) return;
  const katex = await loadKatex();
  if (!katex || !valid()) return;   // the plain text stays
  for (const j of jobs) {
    const span = document.createElement("span"); span.className = "tex";
    try { katex.render(j.tex, span, { throwOnError: false, output: "htmlAndMathml", trust: false }); } catch { continue; }
    j.el.textContent = "";
    if (j.say) { const say = document.createElement("span"); say.className = "r-sr"; say.textContent = j.say; j.el.append(say); }
    j.el.append(span);
    if (span.scrollWidth > span.clientWidth + 1) {   // a long formula scrolls sideways: let the keyboard reach it
      span.tabIndex = 0; span.setAttribute("role", "group"); span.setAttribute("aria-label", "Formula, scrolls sideways");
    }
  }
}

// The answer without its derivation: "ln|y| = K   ⇒   y = kx   (k = ±e^K, any constant)"  ->  "y = kx"
export const shortAnswer = (s) => s.split("⇒").pop().replace(/\s*\(k = .*\)\s*$/, "").trim();
export const shortTex = (s) => s.split("\\Rightarrow\\;").pop().replace(/\s*\\quad \\left\(k = .*$/, "").trim();
