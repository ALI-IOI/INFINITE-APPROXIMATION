// shell.js - what every page shares: the light/dark button, remembered in this browser, and the offline copy.
const root = document.documentElement, KEY = "ortho-theme";

export const isDark = () => {
  const t = root.getAttribute("data-theme");
  return t ? t === "dark" : matchMedia("(prefers-color-scheme: dark)").matches;
};
function show() {
  const label = document.getElementById("theme-label"), bar = document.querySelector('meta[name="theme-color"]');
  if (label) label.textContent = isDark() ? "Dark" : "Light";
  if (bar) bar.setAttribute("content", getComputedStyle(root).getPropertyValue("--r-bg").trim());  // the phone's browser bar
  dispatchEvent(new Event("themechange"));
}
try { const saved = localStorage.getItem(KEY); if (saved === "dark" || saved === "light") root.setAttribute("data-theme", saved); } catch { /* storage is off */ }
document.getElementById("theme-btn")?.addEventListener("click", () => {
  const t = isDark() ? "light" : "dark";
  root.setAttribute("data-theme", t);
  try { localStorage.setItem(KEY, t); } catch { /* this visit only */ }
  show();
});
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", () => { if (!root.getAttribute("data-theme")) show(); });
show();
const here = document.querySelector('.r-nav [aria-current="page"]');   // on a phone the links scroll sideways: bring this page's link into view
if (here) here.parentElement.scrollLeft = here.offsetLeft - here.parentElement.offsetLeft - 24;
document.fonts?.ready.then(() => dispatchEvent(new Event("themechange")));   // canvases drew their labels in a fallback font

// The page works offline after the first visit (sw.js). Not inside a frame: an embedded graph leaves nothing behind.
if ("serviceWorker" in navigator && isSecureContext && window === top)
  addEventListener("load", () => navigator.serviceWorker.register("sw.js").catch(() => { /* the page works without it */ }));

// A small element builder: h("p", {class: "help"}, "text", child). Text is always inserted as text.
export function h(tag, props = {}, ...children) {
  const el = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) {
    if (v === undefined || v === null || v === false) continue;
    if (k.startsWith("on")) el.addEventListener(k.slice(2), v);
    else el.setAttribute(k, v === true ? "" : v);
  }
  el.append(...children.filter((c) => c !== null && c !== undefined));
  return el;
}
