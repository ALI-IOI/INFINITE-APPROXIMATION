/* worker.js - runs the C++ engine (WebAssembly) off the main thread.
   The page sends {id, text}: "key=value" lines, for example "do=simulate\neq=y = c x^2" (see src/Request.h).
   The worker answers {id, json}. If a calculation runs too long, the page terminates this worker and starts a new one. */
"use strict";
importScripts("ortho.js");

var MAX_REQUEST = 20000;   // the engine has the same limit; refusing here saves copying a huge text into its memory
var engine = createOrthoModule();

engine.then(function () { postMessage({ ready: true }); },
            function (err) { postMessage({ failed: String(err) }); });

function refuse(why) { return JSON.stringify({ ok: false, error: "Invalid information: " + why }); }

onmessage = function (e) {
  var d = e.data;
  if (!d || typeof d.id !== "number") return;
  if (typeof d.text !== "string" || d.text.length > MAX_REQUEST) { postMessage({ id: d.id, json: refuse("the request is too long.") }); return; }
  engine.then(function (m) {
    try {
      postMessage({ id: d.id, json: m.ccall("ask", "string", ["string"], [d.text]) });
    } catch (err) {   // e.g. out of memory: the engine cannot be used again, so the page starts a new worker
      postMessage({ id: d.id, dead: true, json: refuse("the C++ engine stopped (" + String(err).slice(0, 120) + ").") });
    }
  });
};
