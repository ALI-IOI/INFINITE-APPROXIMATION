// sw.js - keeps a copy of the site so that it opens without a network.
// The network always comes first, so a new version is never hidden behind an old copy. The copy is one whole release: all
// files are fetched together when this worker is installed, and nothing is added later, so old and new files never mix.
// offline.mjs writes the name and the two lists; the name changes whenever one of the files does.
const CACHE = "ia-9cf18bae90972380";   // caches of this site start with "ia-"; other sites on the same address keep theirs
const FILES = [
  "embed.html",
  "gallery.html",
  "history.html",
  "./",
  "lab.html",
  "learn.html",
  "manifest.webmanifest",
  "notebook.html",
  "practice.html",
  "web/app.css",
  "web/app.js",
  "web/ds/fonts/jetbrains-mono.woff2",
  "web/ds/fonts/newsreader-italic.woff2",
  "web/ds/fonts/newsreader.woff2",
  "web/ds/rihito.css",
  "web/fonts/marcellus.woff2",
  "web/icon.svg",
  "web/journey.css",
  "web/journey.js",
  "web/js/embed.js",
  "web/js/engine.js",
  "web/js/export.js",
  "web/js/families.js",
  "web/js/gallery.js",
  "web/js/lab.js",
  "web/js/learn.js",
  "web/js/live.js",
  "web/js/math.js",
  "web/js/notebook.js",
  "web/js/plot.js",
  "web/js/practice.js",
  "web/js/problems.js",
  "web/js/share.js",
  "web/js/shell.js",
  "web/js/state.js",
  "web/js/store.js",
  "web/js/tools.js",
  "web/js/worksheet.js",
  "web/ortho.js",
  "web/ortho.wasm",
  "web/pages.css",
  "web/qr-live.js",
  "web/scales.svg",
  "web/serpent.webp",
  "web/vendor/katex/fonts/KaTeX_AMS-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Caligraphic-Bold.woff2",
  "web/vendor/katex/fonts/KaTeX_Caligraphic-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Fraktur-Bold.woff2",
  "web/vendor/katex/fonts/KaTeX_Fraktur-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Main-Bold.woff2",
  "web/vendor/katex/fonts/KaTeX_Main-BoldItalic.woff2",
  "web/vendor/katex/fonts/KaTeX_Main-Italic.woff2",
  "web/vendor/katex/fonts/KaTeX_Main-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Math-BoldItalic.woff2",
  "web/vendor/katex/fonts/KaTeX_Math-Italic.woff2",
  "web/vendor/katex/fonts/KaTeX_SansSerif-Bold.woff2",
  "web/vendor/katex/fonts/KaTeX_SansSerif-Italic.woff2",
  "web/vendor/katex/fonts/KaTeX_SansSerif-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Script-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Size1-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Size2-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Size3-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Size4-Regular.woff2",
  "web/vendor/katex/fonts/KaTeX_Typewriter-Regular.woff2",
  "web/vendor/katex/katex.min.css",
  "web/vendor/katex/katex.min.js",
  "web/worker.js",
  "worksheet.html",
];
const LARGE = [
  "web/serpent.glb",
  "web/serpent.js",
];

// Without one of the FILES this copy is not used and the last one stays. The 3D files are allowed to fail: then the
// still picture and the flat graph are shown. "reload" goes past the browser's own cache, which may hold older files.
const fresh = (file) => new Request(file, { cache: "reload" });
addEventListener("install", (e) => e.waitUntil(caches.open(CACHE).then(async (c) => {
  await c.addAll(FILES.map(fresh));
  await Promise.allSettled(LARGE.map((f) => c.add(fresh(f))));
})));

// A new copy takes over when no page of the last release is open any more.
addEventListener("activate", (e) => e.waitUntil(caches.keys()
  .then((keys) => Promise.all(keys.filter((k) => k.startsWith("ia-") && k !== CACHE).map((k) => caches.delete(k))))
  .then(() => clients.claim())));

addEventListener("fetch", (e) => {
  const { request } = e, url = new URL(request.url);
  if (request.method !== "GET" || url.origin !== location.origin || !url.href.startsWith(registration.scope) || request.headers.has("range")) return;
  const saved = () => caches.match(url.pathname.endsWith("/index.html") ? "./" : request, { ignoreSearch: true, cacheName: CACHE });
  e.respondWith(fetch(request).catch(async () => (await saved()) || Response.error()));
});
