// The 3D plot. The floor is the same grid the flat graph paints; family curves are inlaid silver wire;
// every orthogonal trajectory is a serpent lying exactly on its curve. All points come from the C++ engine.
import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";
import { skinMaterial, loadHead, eyeMaterial } from "./skin.js";

const SIZE = 10, SIDES = 14, TAU = Math.PI * 2;

export async function createPlot(host, modelUrl) {
  const parts = await loadHead(modelUrl);
  const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: false });
  renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.shadowMap.enabled = true; renderer.shadowMap.type = THREE.PCFShadowMap;
  const canvas = renderer.domElement; canvas.className = "cv3"; canvas.setAttribute("aria-hidden", "true"); canvas.hidden = true; host.append(canvas);
  const scene = new THREE.Scene(), camera = new THREE.PerspectiveCamera(32, 1, .5, 80);
  const pm = new THREE.PMREMGenerator(renderer); scene.environment = pm.fromScene(new RoomEnvironment(), .04).texture; pm.dispose();
  const key = new THREE.DirectionalLight(0xffffff, 2.4); key.position.set(-5, 10, 4); key.castShadow = true; key.shadow.mapSize.set(2048, 2048);
  Object.assign(key.shadow.camera, { left: -8, right: 8, top: 8, bottom: -8, near: 1, far: 25 }); key.shadow.bias = -.0006; key.shadow.normalBias = .02;
  scene.add(key);
  const controls = new OrbitControls(camera, canvas); controls.maxPolarAngle = 1.35; controls.minDistance = 3; controls.enableDamping = false; controls.addEventListener("change", request);

  const floorCanvas = document.createElement("canvas"), floorTex = new THREE.CanvasTexture(floorCanvas); floorTex.colorSpace = THREE.SRGBColorSpace; floorTex.anisotropy = 8;
  const floor = new THREE.Mesh(new THREE.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), new THREE.MeshStandardMaterial({ map: floorTex, roughness: .5, metalness: .1 })); floor.receiveShadow = true;
  const frameMat = new THREE.MeshStandardMaterial({ color: 0xc3ccc8, metalness: 1, roughness: .28 }), rails = new THREE.Group();
  for (let i = 0; i < 4; i++) rails.add(new THREE.Mesh(new THREE.BoxGeometry(1, 1, 1), frameMat));
  scene.add(floor, rails);

  const grow = { value: 1 }, R = { value: .1 };
  const growth = {                                                // tail tapers, the neck follows the growing end, the rest is cut away
    uniforms: { uGrow: grow, uR: R },
    head: `attribute vec3 aCentre; attribute vec4 aRun; uniform float uGrow, uR; varying float vCut;`,
    body: `float reach = clamp((uGrow - aRun.x) / aRun.y, 0., 1.) * aRun.z, s = aRun.w; vCut = reach - s;
      float girth = min(1., .12 + 1.05 * pow(s / (uR * 26.), .7)) * (1. - .22 * smoothstep(uR * 5., 0., reach - s));
      transformed = aCentre + position * uR * girth; transformed.y += uR * girth * .9;`,
    fragHead: `varying float vCut;`, fragBody: `if (vCut < 0.) discard;`,
  };
  const skin = skinMaterial("#1f8a5b", { across: 9, vertex: growth });
  const depth = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking });
  depth.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, growth.uniforms);
    s.vertexShader = s.vertexShader.replace("#include <common>", `#include <common>\n${growth.head}`).replace("#include <begin_vertex>", `#include <begin_vertex>\n${growth.body}`);
    s.fragmentShader = s.fragmentShader.replace("#include <common>", `#include <common>\n${growth.fragHead}`).replace("#include <clipping_planes_fragment>", growth.fragBody);
  };
  const serpents = new THREE.Mesh(new THREE.BufferGeometry(), skin); serpents.castShadow = serpents.receiveShadow = true; serpents.frustumCulled = false; serpents.customDepthMaterial = depth;
  const wireMat = new THREE.MeshStandardMaterial({ metalness: .75, roughness: .32 }), wires = new THREE.Mesh(new THREE.BufferGeometry(), wireMat); wires.frustumCulled = false; wires.receiveShadow = true;
  const markMat = new THREE.LineBasicMaterial(), marks = new THREE.LineSegments(new THREE.BufferGeometry(), markMat); marks.frustumCulled = false;
  scene.add(serpents, wires, marks);
  const heads = [["head", skinMaterial("#1f8a5b", { across: 12, head: true })], ["eyes", eyeMaterial()], ["nostrils", new THREE.MeshStandardMaterial({ color: 0x020403 })]]
    .map(([k, m]) => { const h = new THREE.InstancedMesh(parts[k], m, 240); h.castShadow = k === "head"; h.frustumCulled = false; h.count = 0; scene.add(h); return h; });

  let runs = [], state = null, on = false, queued = false, depthZ = SIZE;
  const M = new THREE.Matrix4(), T = new THREE.Vector3(), UP = new THREE.Vector3(0, 1, 0), S = new THREE.Vector3();

  // Cut a curve at the edges of the view, then space its points evenly along it.
  function pieces(p, view, k, cx, cy) {
    const out = []; let run = [];
    const close = () => { if (run.length > 1) out.push(run); run = []; };
    for (let i = 0; i + 1 < p.length; i += 2) {
      const x = p[i], y = p[i + 1];
      if (x >= view[0] && x <= view[1] && y >= view[2] && y <= view[3]) run.push([(x - cx) * k, -(y - cy) * k]); else close();
    }
    close(); return out;
  }
  function even(run, step) {
    const s = [0]; for (let i = 1; i < run.length; i++) s.push(s[i - 1] + Math.hypot(run[i][0] - run[i - 1][0], run[i][1] - run[i - 1][1]));
    const L = s.at(-1), n = Math.max(6, Math.min(420, Math.ceil(L / step))), pts = []; let j = 0;
    for (let i = 0; i <= n; i++) { const d = L * i / n; while (j < s.length - 2 && s[j + 1] < d) j++; const f = (d - s[j]) / Math.max(1e-9, s[j + 1] - s[j]); pts.push([run[j][0] + (run[j + 1][0] - run[j][0]) * f, run[j][1] + (run[j + 1][1] - run[j][1]) * f]); }
    return { pts, L };
  }
  function tangent(pts, i, closed) {
    const n = pts.length - 1, a = pts[i > 0 ? i - 1 : closed ? n - 1 : 0], b = pts[i < n ? i + 1 : closed ? 1 : n], l = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1; return [(b[0] - a[0]) / l, (b[1] - a[1]) / l];
  }
  function sweep(list, sides, emit) {
    const idx = []; let base = 0;
    for (const c of list) {
      const n = c.pts.length;
      for (let i = 0; i < n; i++) { const [tx, tz] = tangent(c.pts, i, c.closed); for (let j = 0; j <= sides; j++) { const a = TAU * j / sides, h = -Math.cos(a), w = Math.sin(a); emit(c, i, -tz * w, h, tx * w, j / sides); if (i < n - 1 && j < sides) { const q = base + i * (sides + 1) + j; idx.push(q, q + sides + 1, q + 1, q + 1, q + sides + 1, q + sides + 2); } } }
      base += n * (sides + 1);
    }
    return idx;
  }
  const geometry = (o, attrs, idx) => { o.geometry.dispose(); const g = new THREE.BufferGeometry(); for (const [k, [a, s]] of Object.entries(attrs)) g.setAttribute(k, new THREE.Float32BufferAttribute(a, s)); g.setIndex(idx); o.geometry = g; };

  function build() {
    const { data, view } = state, w = view[1] - view[0], h = view[3] - view[2], k = SIZE / w, cx = (view[0] + view[1]) / 2, cy = (view[2] + view[3]) / 2; depthZ = h * k;
    const count = data.ortho.length; R.value = Math.min(.15, .85 / Math.sqrt(count + 14));
    // serpents: longest first keeps the heads budget for the curves that matter
    runs = [];
    data.ortho.forEach((cu, i) => { const span = 2 / (count + 1); for (const r of pieces(cu.pts, view, k, cx, cy)) { const e = even(r, R.value * .8); if (e.L > R.value * 9) runs.push({ ...e, from: i * span / 2, span, closed: Math.hypot(r[0][0] - r.at(-1)[0], r[0][1] - r.at(-1)[1]) < R.value * .6 && e.L > 1 }); } });
    const pos = [], nor = [], cen = [], run = [], sk = [];
    const idx = sweep(runs, SIDES, (c, i, x, y, z, v) => { const s = c.L * i / (c.pts.length - 1); pos.push(x, y, z); nor.push(x, y, z); cen.push(c.pts[i][0], 0, c.pts[i][1]); run.push(c.from, c.span, c.L, s); sk.push((s - c.L) / R.value, v); });
    geometry(serpents, { position: [pos, 3], normal: [nor, 3], aCentre: [cen, 3], aRun: [run, 4], aSkin: [sk, 2] }, idx);
    // family: thin wire half sunk in the floor
    const wire = []; data.family.forEach((cu) => { for (const r of pieces(cu.pts, view, k, cx, cy)) wire.push(even(r, .07)); });
    const wp = [], wn = [], wr = .028; const wi = sweep(wire, 6, (c, i, x, y, z) => { wp.push(c.pts[i][0] + x * wr, .012 + y * wr, c.pts[i][1] + z * wr); wn.push(x, y, z); });
    geometry(wires, { position: [wp, 3], normal: [wn, 3] }, wi);
    // right-angle marks found by the engine
    const mk = data.check.marks || [], q = [], a = R.value * 2.4, y = .03;
    for (let i = 0; i + 3 < mk.length; i += 4) {
      const X = (mk[i] - cx) * k, Z = -(mk[i + 1] - cy) * k, ux = mk[i + 2] * a, uz = -mk[i + 3] * a, vx = -uz, vz = ux;
      q.push(X + ux, y, Z + uz, X + ux + vx, y, Z + uz + vz, X + ux + vx, y, Z + uz + vz, X + vx, y, Z + vz);
    }
    geometry(marks, { position: [q, 3] }, null);
    floor.scale.set(SIZE, 1, depthZ); const b = .09;
    rails.children.forEach((r, i) => { const z = i < 2; r.scale.set(z ? SIZE + 2 * b : b, .16, z ? b : depthZ); r.position.set(z ? 0 : (i === 2 ? -1 : 1) * (SIZE + b) / 2, .02, z ? (i ? 1 : -1) * (depthZ + b) / 2 : 0); });
  }
  function paint() {
    const W = host.clientWidth, H = host.clientHeight; if (!W || !H) return; const s = Math.min(2, 2048 / Math.max(W, H));
    floorCanvas.width = Math.round(W * s); floorCanvas.height = Math.round(H * s); const g = floorCanvas.getContext("2d"); g.setTransform(s, 0, 0, s, 0, 0); state.paintFloor(g, W, H); floorTex.dispose(); floorTex.needsUpdate = true;
    const { dark, ortho, family, axis } = state.colors;
    for (const m of [skin, heads[0].material]) m.userData.u.uBase.value.set(ortho);
    wireMat.color.set(family); markMat.color.set(axis); scene.background = new THREE.Color(dark ? 0x050d0a : 0xcfd7d2);
    scene.environmentIntensity = dark ? .55 : .8; renderer.toneMappingExposure = dark ? 1.1 : 1.05; key.intensity = dark ? 2.6 : 2.2;
  }
  function placeHeads() {
    let n = 0; const k = R.value;
    for (const c of runs) {
      if (n >= 240) break; const f = Math.min(1, Math.max(0, (grow.value - c.from) / c.span)); if (f * c.L < k * 6) continue;
      const u = f * (c.pts.length - 1), i = Math.min(c.pts.length - 2, Math.floor(u)), g = u - i, [tx, tz] = tangent(c.pts, Math.round(u), c.closed);
      T.set(tx, 0, tz); S.crossVectors(T, UP); M.makeBasis(T, UP, S);
      const z = k * 1.12; M.scale(new THREE.Vector3(z, z, z)); M.setPosition(c.pts[i][0] + (c.pts[i + 1][0] - c.pts[i][0]) * g - tx * k * 1.2, k * .86, c.pts[i][1] + (c.pts[i + 1][1] - c.pts[i][1]) * g - tz * k * 1.2);
      for (const h of heads) h.setMatrixAt(n, M); n++;
    }
    for (const h of heads) { h.count = n; h.instanceMatrix.needsUpdate = true; }
  }
  function render() { queued = false; if (on) renderer.render(scene, camera); }
  function request() { if (on && !queued) { queued = true; requestAnimationFrame(render); } }
  function resize() {
    const w = host.clientWidth, h = host.clientHeight; if (!w || !h) return;
    renderer.setPixelRatio(Math.min(devicePixelRatio, 2)); renderer.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix(); request();
  }
  function frameView() {
    const t = Math.tan(THREE.MathUtils.degToRad(16)), d = Math.max(depthZ * .98 / 2 / t, (SIZE + .5) / 2 / t / camera.aspect) + depthZ * .22;
    camera.position.set(0, d * .87, d * .49); controls.target.set(0, 0, depthZ * .015); controls.maxDistance = d * 1.8; controls.update();
  }
  new ResizeObserver(resize).observe(host);
  let lastData = null, lastView = "";
  return {
    canvas,
    show(v) { on = v; canvas.hidden = !v; if (v) { resize(); request(); } },
    // called on every change; only rebuilds what changed
    update(s) {
      state = s; if (!s.data || !s.view || !on) return;
      const v = s.view.join(), fresh = s.data !== lastData || v !== lastView, first = !lastData; lastData = s.data; lastView = v;
      if (fresh) build(); if (fresh || s.repaint) paint(); if (first) frameView();
      const f = Math.min(1, s.progress / .5), o = Math.max(0, (s.progress - .5) / .5); wires.visible = f > 0; wires.geometry.setDrawRange(0, Math.floor((wires.geometry.index?.count ?? 0) * f / 3) * 3);
      grow.value = o >= 1 ? 9 : o; marks.visible = s.progress >= 1; placeHeads(); request();
    },
    frameView() { frameView(); request(); },
    image() { renderer.render(scene, camera); return canvas.toDataURL("image/png"); },
    onLost(fn) { canvas.addEventListener("webglcontextlost", fn); },
  };
}
