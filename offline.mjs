// offline.mjs - writes the list of files and their hash into sw.js: node offline.mjs
// Run it after a change to any page, script, style, font or the engine (build.sh does). tests/pages.test.mjs fails when it
// was forgotten: a visitor without a network would go on with the copy of the last release.
import { createHash } from "node:crypto";
import { readdirSync, readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

const root = new URL("./", import.meta.url), TEXT = /\.(html|css|js|svg|webmanifest)$/, KINDS = /\.(html|css|js|svg|webmanifest|wasm|woff2|webp|glb)$/;
const NOT = /^google[0-9a-f]+\.html$/;                    // the search engine's proof of ownership
export const LARGE = ["web/serpent.glb", "web/serpent.js"];   // the 3D view: the page works without it

const walk = (dir) => readdirSync(new URL(dir, root), { withFileTypes: true }).flatMap((f) => f.isDirectory() ? walk(dir + f.name + "/") : dir + f.name);
export const served = () => [...readdirSync(root).filter((n) => /\.(html|webmanifest)$/.test(n) && !NOT.test(n)), ...walk("web/").filter((n) => KINDS.test(n))].sort();

// Git may write other line ends on another computer, so they are made equal before hashing.
const bytes = (file) => { const b = readFileSync(new URL(file, root)); return TEXT.test(file) ? Buffer.from(b.toString("utf8").replaceAll("\r\n", "\n")) : b; };

// sw.js as it has to be for the files that are here now.
export function stamped(sw, files = served(), read = bytes) {
  const list = (name, items) => `const ${name} = [\n${items.map((f) => `  ${JSON.stringify(f === "index.html" ? "./" : f)},\n`).join("")}];`;
  const body = `${list("FILES", files.filter((f) => !LARGE.includes(f)))}\n${list("LARGE", files.filter((f) => LARGE.includes(f)))}`;
  const code = sw.replaceAll("\r\n", "\n").replace(/const FILES = \[[^\]]*\];\nconst LARGE = \[[^\]]*\];/, () => body);
  const hash = createHash("sha256").update(code.replace(/const CACHE = "[^"]*"/, ""));
  for (const f of files) hash.update(`\0${f}\0`).update(read(f));
  return code.replace(/const CACHE = "[^"]*"/, `const CACHE = "ia-${hash.digest("hex").slice(0, 16)}"`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const file = new URL("sw.js", root), old = readFileSync(file, "utf8"), now = stamped(old);
  if (old.replaceAll("\r\n", "\n") !== now) writeFileSync(file, now);
  console.log("sw.js: " + now.match(/const CACHE = "([^"]*)"/)[1]);
}
