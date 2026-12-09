/* worker.js - runs the C++ engine (WebAssembly) off the main thread.
   The page sends {id, args} (the text of the input boxes); the worker answers {id, json}.
   If a calculation runs too long, the page terminates this worker and starts a new one. */
"use strict";
importScripts("ortho.js");

var TYPES = ["string", "string", "string", "string", "string", "string", "string", "string", "string", "string", "number"];
var engine = createOrthoModule();

engine.then(function () { postMessage({ ready: true }); },
            function (err) { postMessage({ failed: String(err) }); });

onmessage = function (e) {
  var d = e.data;
  engine.then(function (m) {
    var json;
    try {
      json = m.ccall("simulate", "string", TYPES, d.args);
    } catch (err) {   // e.g. out of memory: report it like any other problem
      json = JSON.stringify({ ok: false, error: "Invalid information: the C++ engine stopped (" + String(err) + ")." });
    }
    postMessage({ id: d.id, json: json });
  });
};
