// pages.test.mjs - checks the page modules that need no browser: node --test tests/pages.test.mjs
import assert from "node:assert/strict";
import test from "node:test";
import { clip, latexReport, stl, texText, thin, tikzFile } from "../web/js/export.js";
import { check, fromParams, toFields, toParams } from "../web/js/state.js";
import { FAMILIES, inputsOf } from "../web/js/families.js";
import { LARGE, served, stamped } from "../offline.mjs";
import { readFileSync } from "node:fs";
import { encode } from "../web/js/engine.js";

const memory = new Map();
globalThis.localStorage = { getItem: (k) => memory.get(k) ?? null, setItem: (k, v) => memory.set(k, String(v)), removeItem: (k) => memory.delete(k) };
const store = await import("../web/js/store.js");

const circle = Array.from({ length: 101 }, (_, i) => i === 100 ? [2, 0] : [2 * Math.cos(i * Math.PI / 50), 2 * Math.sin(i * Math.PI / 50)]).flat();
const result = { angle: 90, closedForm: "", steps: [{ title: "Family (parameter c)", math: "x_1 & 50%", tex: "" }, { title: "Slope", math: "", tex: "\\frac{dy}{dx}=1" }], attempts: [{ method: "Exact", outcome: "∂M/∂y ≠ ∂N/∂x" }],
  check: { crossings: 3, maxAbsCos: 0.001 }, verification: { note: "ok" }, family: [{ pts: circle }], ortho: [{ pts: [-9, 0, 0, 0, 9, 0] }] };
const view = [-4, 4, -3, 3];

test("a link round-trips and is checked", () => {
  const inp = check({ type: "polar", eq: "r = c(1 + cos(t))", c: "1, 2", angle: 45, trange: "0 to 6" });
  assert.deepEqual(fromParams(toParams(inp)), inp);
  assert.equal(fromParams("type=polar"), null);
  assert.equal(fromParams("eq=" + "x".repeat(5000)), null);
  const odd = fromParams("eq=" + "y".repeat(900) + "&type=<script>&n=" + "9".repeat(90) + "&s=other");
  assert.equal(odd.eq.length, 300); assert.equal(odd.type, "explicit"); assert.equal(odd.n.length, 40); assert.equal(odd.solver, "");
  assert.equal(check(null), null); assert.equal(check({ eq: {} }), null);
});
test("a request cannot be given extra lines", () => {
  assert.equal(encode("simulate", { eq: "y = c\ndo=field", n: 7, angle: "" }), "do=simulate\neq=y = c do=field\nn=7");
  assert.equal(toFields(check({ eq: "y=c" }), [1, 2, 3, 4], 1.5).xmax, "2");
});
test("curves are cut at the edge of the view", () => {
  assert.deepEqual(clip([-9, 0, 9, 0], view), [[[-4, 0], [4, 0]]]);
  assert.deepEqual(clip([-9, 9, 9, 9], view), []);
  assert.equal(clip([0, 0, 0, 9, 1, 9, 1, 0], view).length, 2);
  assert.deepEqual(thin([[0, 0], [1, 0], [2, 0], [2, 2]], 0.01), [[0, 0], [2, 0], [2, 2]]);
});
test("LaTeX: signs are escaped and braces balance", () => {
  assert.equal(texText("a_b & 50% ∂"), "a\\_b \\& 50\\% $\\partial$");
  for (const t of [latexReport(check({ eq: "y = c x^2 \\input{x}" }), result, view), tikzFile(result, view)]) {
    const plain = t.replace(/\\[{}]/g, "");
    assert.equal(plain.match(/{/g).length, plain.match(/}/g).length);
    assert.ok(!t.includes("\\input{") && !/NaN|undefined|Infinity/.test(t));
  }
});
test("STL: the size is right and every edge belongs to two triangles", () => {
  const buf = stl(result, view), d = new DataView(buf), n = d.getUint32(80, true), edges = new Map();
  assert.equal(buf.byteLength, 84 + 50 * n);
  for (let i = 0; i < n; i++) {
    const p = [0, 1, 2].map((v) => [0, 1, 2].map((c) => d.getFloat32(84 + 50 * i + 12 + 12 * v + 4 * c, true)).join());
    for (let j = 0; j < 3; j++) { const e = p[j] + ">" + p[(j + 1) % 3]; assert.ok(!edges.has(e), "an edge is used twice in one direction"); edges.set(e, 1); }
  }
  for (const e of edges.keys()) assert.ok(edges.has(e.split(">").reverse().join(">")), "an open edge");
});
test("the notebook refuses what is not a notebook", () => {
  assert.equal(store.add(check({ eq: "y = c x" })), "");
  assert.match(store.add(check({ eq: "y = c x" })), /already/);
  assert.equal(store.list().length, 1);
  memory.set("ia-notebook", "not json"); assert.deepEqual(store.list(), []);
  assert.ok(store.fromFile("{", []).error); assert.ok(store.fromFile('{"kind":"x"}', []).error); assert.ok(store.fromFile("x".repeat(600000), []).error);
  const g = store.entry({ id: "a1", name: "n".repeat(500), note: "hello", made: "2026-13-01", inp: { eq: "y=cx", evil: 1 } });
  assert.equal(g.name.length, 80); assert.equal(g.inp.evil, undefined); assert.equal(g.made, "");
  const r = store.fromFile(store.toFile([g, g, { bad: 1 }]), []);
  assert.equal(r.added, 1); assert.equal(r.skipped, 2);
  assert.equal(store.fromFile(JSON.stringify({ kind: "infinite-approximation-notebook", graphs: Array(900).fill({ inp: { eq: "y=cx" } }) }), []).all.length, 200);
});
test("the notebook keeps what another tab saved", () => {
  memory.delete("ia-notebook");
  store.add(check({ eq: "y = c x" })); store.add(check({ eq: "y = c x^2" }));
  const [b, a] = store.list();                                      // this page has read the list
  store.add(check({ eq: "y = c x^3" }));                            // another tab saves one more
  assert.equal(store.change(a.id, { note: "mine" }), "");
  assert.deepEqual(store.list().map((g) => [g.inp.eq, g.note]), [["y = c x^3", ""], ["y = c x^2", ""], ["y = c x", "mine"]]);
  store.change(a.id, { name: "from the other tab" }); store.change(a.id, { note: "again" });
  assert.equal(store.list()[2].name, "from the other tab");         // only the changed field is written
  const taken = store.take([b.id]);
  store.add(check({ eq: "y = c x^4" }));
  assert.equal(store.list().length, 3); assert.equal(store.change(b.id, { note: "x" }), "gone");
  assert.equal(store.putBack(taken), 1); assert.equal(store.putBack(taken), 0);
  assert.deepEqual(store.list().map((g) => g.inp.eq).sort(), ["y = c x", "y = c x^2", "y = c x^3", "y = c x^4"]);
  assert.equal(store.bring(store.toFile([store.entry({ id: "f1", inp: { eq: "y=c+x" } })])).added, 1); assert.equal(store.list().length, 5);
  assert.equal(store.take(store.list().slice(1).map((g) => g.id)).length, 4); assert.equal(store.list().length, 1);
  memory.delete("ia-notebook");
});
test("practice record", () => {
  store.markDone("solved", "lines"); store.markDone("solved", "lines"); assert.deepEqual(store.done().solved, ["lines"]);
  memory.set("ia-practice", '{"solved":[1,"<b>"],"days":3}'); assert.deepEqual(store.done(), { solved: [], days: [] });
});
test("gallery: more than 40 families, unique ids, valid inputs", () => {
  assert.ok(FAMILIES.length >= 40);
  assert.equal(new Set(FAMILIES.map((f) => f.id)).size, FAMILIES.length);
  for (const f of FAMILIES) { assert.ok(check(inputsOf(f)), f.id); assert.ok(f.note && f.name && f.group, f.id); assert.ok(!f.v || f.v[0] < f.v[1] && f.v[2] < f.v[3], f.id); }
});
test("a problem set fits in one link and is checked when it is read", async () => {
  const { pack, unpack, MOST } = await import("../web/js/problems.js"), { byId } = await import("../web/js/families.js");
  const set = { title: "Week 3 & 4", items: [{ id: "lines", inp: inputsOf(byId("lines")) }, { inp: check({ type: "implicit", eq: "x^2 + y = c & 1", c: "1, 2" }) }] };
  assert.deepEqual(unpack(pack(set), byId, inputsOf), set);
  assert.equal(unpack("t=x&i=nothing,<b>", byId, inputsOf), null);
  assert.equal(unpack("q=" + "a".repeat(20000), byId, inputsOf), null);
  const many = unpack("i=" + FAMILIES.map((f) => f.id).join(",") + "&q=eq%3Dy%3Dc" + "&q=eq%3Dy%3Dcx".repeat(40) + "&t=" + "t".repeat(300), byId, inputsOf);
  assert.equal(many.items.length, MOST); assert.equal(many.title.length, 80);
});
test("the offline copy knows the files of this release (run: node offline.mjs)", () => {
  const sw = readFileSync(new URL("../sw.js", import.meta.url), "utf8"), files = served(), name = (s) => s.match(/const CACHE = "(ia-[0-9a-f]{16})"/)[1];
  assert.equal(sw.replaceAll("\r\n", "\n"), stamped(sw));
  for (const f of ["index.html", "gallery.html", "web/app.js", "web/ortho.wasm", "web/js/store.js", ...LARGE]) assert.ok(files.includes(f), f);
  for (const f of files.filter((n) => n.endsWith(".html"))) for (const [, path] of readFileSync(new URL("../" + f, import.meta.url), "utf8").matchAll(/(?:src|href)="((?:web\/|manifest)[^"#?]+)"/g)) assert.ok(files.includes(path), `${f} uses ${path}`);
  const read = (v) => (f) => Buffer.from(f === "web/app.js" ? v : "same");
  assert.notEqual(name(stamped(sw, files, read("a"))), name(stamped(sw, files, read("b"))));            // another file, another name
  assert.equal(name(stamped(sw.replaceAll("\r\n", "\n"))), name(stamped(sw.replaceAll("\r\n", "\n").replaceAll("\n", "\r\n"))));   // line ends do not matter
});
