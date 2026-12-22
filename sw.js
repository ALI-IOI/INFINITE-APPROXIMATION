// sw.js - keeps a copy of the site so that it opens without a network.
// The network always comes first, so a new version is never hidden behind an old copy.
const CACHE = "ia-1";   // caches of this site start with "ia-"; other sites on the same address keep theirs
const CORE = ["./", "gallery.html", "learn.html", "practice.html", "worksheet.html", "lab.html", "notebook.html", "history.html", "embed.html", "manifest.webmanifest",
  "web/app.css", "web/pages.css", "web/ds/rihito.css", "web/journey.css", "web/journey.js", "web/app.js", "web/worker.js", "web/ortho.js", "web/ortho.wasm", "web/icon.svg", "web/fonts/marcellus.woff2", "web/serpent.webp", "web/scales.svg",
  "web/ds/fonts/jetbrains-mono.woff2", "web/ds/fonts/newsreader.woff2", "web/vendor/katex/katex.min.css", "web/vendor/katex/katex.min.js",
  ...["Main-Regular", "Math-Italic", "Main-Bold", "Size1-Regular", "Size2-Regular"].map((n) => `web/vendor/katex/fonts/KaTeX_${n}.woff2`),
  ...["embed", "engine", "export", "families", "gallery", "lab", "learn", "live", "math", "notebook", "plot", "practice", "problems", "share", "shell", "state", "store", "tools", "worksheet"].map((n) => `web/js/${n}.js`)];

addEventListener("install", (e) => { skipWaiting(); e.waitUntil(caches.open(CACHE).then((c) => Promise.allSettled(CORE.map((u) => c.add(u))))); });

addEventListener("activate", (e) => e.waitUntil(caches.keys()
  .then((keys) => Promise.all(keys.filter((k) => k.startsWith("ia-") && k !== CACHE).map((k) => caches.delete(k))))
  .then(() => clients.claim())));

addEventListener("fetch", (e) => {
  const { request } = e, url = new URL(request.url);
  if (request.method !== "GET" || url.origin !== location.origin || !url.href.startsWith(registration.scope) || request.headers.has("range")) return;
  e.respondWith(fetch(request).then((r) => {
    if (r.ok && r.type === "basic" && !url.search) { const copy = r.clone(); e.waitUntil(caches.open(CACHE).then((c) => c.put(request, copy)).catch(() => {})); }
    return r;
  }).catch(async () => (await caches.match(request, { ignoreSearch: true, cacheName: CACHE })) || Response.error()));
});
