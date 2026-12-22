// store.js - the notebook and the practice record, kept in this browser only (localStorage). Nothing is sent anywhere.
import { check } from "./state.js";
const KEY = "ia-notebook", DONE = "ia-practice";
export const LIMIT = 200, MAX_FILE = 500000;

const short = (v, max) => (typeof v === "string" ? v.replace(/[\u0000-\u0008\u000b-\u001f\u007f]/g, " ").slice(0, max) : "");
const day = (v) => (typeof v === "string" && /^\d{4}-(0\d|1[0-2])-[0-3]\d$/.test(v) ? v : "");
let made = 0;
const newId = () => Date.now().toString(36) + "-" + (made++).toString(36) + Math.floor(Math.random() * 1e6).toString(36);

// One saved graph from storage or a file: known fields only, short texts only; null when there is no equation in it.
export function entry(o) {
  const inp = o && typeof o === "object" ? check(o.inp) : null;
  return inp && { id: typeof o.id === "string" && /^[a-z0-9-]{1,40}$/.test(o.id) ? o.id : newId(), name: short(o.name, 80).trim() || inp.eq.slice(0, 80), note: short(o.note, 2000), made: day(o.made), inp };
}
function read(key) { try { return JSON.parse(localStorage.getItem(key)); } catch { return null; } }
function write(key, value) { try { localStorage.setItem(key, JSON.stringify(value)); return true; } catch { return false; } }

export function list() { const a = read(KEY); return Array.isArray(a) ? a.slice(0, LIMIT).map(entry).filter(Boolean) : []; }
const save = (all) => write(KEY, all.slice(0, LIMIT));

// Changes to the notebook. Another tab may have changed it since this page read it, so each one reads the list again and
// changes only the graphs it is about.
// Sets the name or the note of one graph. Returns "" , "gone" (deleted in another tab) or "full" (it could not be saved).
export function change(id, fields) {
  const all = list(), g = all.find((o) => o.id === id);
  if (!g) return "gone";
  Object.assign(g, entry({ ...g, ...fields }));
  return save(all) ? "" : "full";
}
// Takes graphs out. Returns them with their places for putBack, or null when it could not be saved.
export function take(ids) {
  const all = list(), out = all.map((g, at) => ({ g, at })).filter((o) => ids.includes(o.g.id));
  return save(all.filter((g) => !ids.includes(g.id))) ? out : null;
}
// Returns how many graphs came back (none is lost from the list for it), or -1 when it could not be saved.
export function putBack(taken) {
  const all = list(); let n = 0;
  for (const { g, at } of taken) if (all.length < LIMIT && !all.some((o) => o.id === g.id)) { all.splice(at, 0, g); n++; }
  return save(all) ? n : -1;
}
// Adds the graphs of a file. Returns {added, skipped} or {error}.
export function bring(text) {
  const r = fromFile(text, list());
  return r.error || save(r.all) ? r : { error: FULL };
}
// Calls back when another tab changes the notebook.
export const onOtherTab = (f) => addEventListener("storage", (e) => { if (e.key === KEY || e.key === null) f(); });
export const FULL = "This browser does not let the page save anything (private window or full storage).";

// Returns "" when it worked, or what went wrong.
export function add(inp, today = new Date().toLocaleDateString("sv")) {   // "sv" writes 2026-12-31
  const all = list(), e = entry({ inp, made: today });
  if (!e) return "There is no equation to save.";
  if (all.some((o) => JSON.stringify(o.inp) === JSON.stringify(e.inp))) return "This graph is already in the notebook.";
  if (all.length >= LIMIT) return `The notebook is full (${LIMIT} graphs). Delete some first.`;
  return save([e, ...all]) ? "" : FULL;
}
export const toFile = (all) => JSON.stringify({ kind: "infinite-approximation-notebook", version: 1, graphs: all }, null, 1);

// Adds the graphs of a file to all. Returns {all, added, skipped} or {error}.
export function fromFile(text, all) {
  if (text.length > MAX_FILE) return { error: "The file is too large for a notebook (at most 500 kB)." };
  let o; try { o = JSON.parse(text); } catch { return { error: "This is not a notebook file: it is not valid JSON." }; }
  if (o?.kind !== "infinite-approximation-notebook" || !Array.isArray(o.graphs)) return { error: "This is not a notebook file of Infinite Approximation." };
  const out = all.slice(), ids = new Set(out.map((e) => e.id)); let added = 0;
  for (const g of o.graphs) {
    const e = out.length < LIMIT && entry(g);
    if (!e || ids.has(e.id)) continue;
    ids.add(e.id); out.push(e); added++;
  }
  return { all: out, added, skipped: o.graphs.length - added };
}

// ---------- practice: which problems were solved, and on which days the mystery curve was ----------
export function done() {
  const o = read(DONE), ids = (a) => (Array.isArray(a) ? a.filter((s) => typeof s === "string" && /^[a-z0-9-]{1,40}$/.test(s)).slice(-400) : []);
  return { solved: ids(o?.solved), days: ids(o?.days) };
}
export function markDone(kind, id) { const d = done(); if (!d[kind].includes(id)) { d[kind].push(id); write(DONE, d); } }
export function clearDone() { try { localStorage.removeItem(DONE); } catch { /* storage is off */ } }
