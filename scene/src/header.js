// The serpent in the header: a body that follows a lemniscate (the infinity sign) and slithers while there is work to show.
import * as THREE from "three";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";
import { skinMaterial, loadHead, eyeMaterial } from "./skin.js";

const RINGS = 300, SIDES = 26, R = .235, SAMPLES = 900;
const TAU = Math.PI * 2;

export async function createHeader(host, modelUrl) {
  const parts = await loadHead(modelUrl);
  const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, powerPreference: "low-power" });
  renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 1.05;
  const scene = new THREE.Scene(), camera = new THREE.PerspectiveCamera(26, 1, 1, 40);
  const pm = new THREE.PMREMGenerator(renderer); scene.environment = pm.fromScene(new RoomEnvironment(), .04).texture; pm.dispose();
  scene.environmentIntensity = .55;
  const key = new THREE.DirectionalLight(0xf2fff8, 2.6); key.position.set(-3, 6, 5);
  const rim = new THREE.DirectionalLight(0x63ffb8, 2.2); rim.position.set(5, 1.5, -4);
  scene.add(key, rim);

  // the path, sampled once by arc length
  const A = 2.9, P = [], S = [0];
  for (let i = 0; i <= SAMPLES; i++) {
    const t = TAU * i / SAMPLES, d = 1 + Math.sin(t) ** 2;
    P.push(new THREE.Vector3(A * Math.cos(t) / d, .30 * Math.sin(t) + .05 * Math.sin(3 * t), A * 1.12 * Math.sin(t) * Math.cos(t) / d));
    if (i) S.push(S[i - 1] + P[i].distanceTo(P[i - 1]));
  }
  const L = S[SAMPLES], BODY = L * .80;
  const at = (s, out) => {
    s = ((s % L) + L) % L; let a = 0, b = SAMPLES;
    while (b - a > 1) { const m = (a + b) >> 1; if (S[m] <= s) a = m; else b = m; }
    return out.lerpVectors(P[a], P[b], (s - S[a]) / (S[b] - S[a]));
  };

  const geo = new THREE.BufferGeometry(), V = (RINGS + 1) * (SIDES + 1);
  const pos = new THREE.BufferAttribute(new Float32Array(V * 3), 3).setUsage(THREE.DynamicDrawUsage), nor = new THREE.BufferAttribute(new Float32Array(V * 3), 3).setUsage(THREE.DynamicDrawUsage);
  const skin = new Float32Array(V * 2), idx = [];
  for (let i = 0; i <= RINGS; i++) for (let j = 0; j <= SIDES; j++) {
    const k = i * (SIDES + 1) + j; skin[k * 2] = -(1 - i / RINGS) * BODY / R; skin[k * 2 + 1] = j / SIDES;
    if (i < RINGS && j < SIDES) idx.push(k, k + SIDES + 1, k + 1, k + 1, k + SIDES + 1, k + SIDES + 2);
  }
  geo.setAttribute("position", pos); geo.setAttribute("normal", nor); geo.setAttribute("aSkin", new THREE.BufferAttribute(skin, 2)); geo.setIndex(idx);
  const bodyMat = skinMaterial("#1f8a5b", { across: 16 }), headMat = skinMaterial("#1f8a5b", { across: 16, head: true });
  const body = new THREE.Mesh(geo, bodyMat); body.frustumCulled = false;
  const head = new THREE.Group(), tongue = new THREE.Mesh(parts.tongue, new THREE.MeshStandardMaterial({ color: 0x2a0508, roughness: .4 }));
  head.add(new THREE.Mesh(parts.head, headMat), new THREE.Mesh(parts.eyes, eyeMaterial()), new THREE.Mesh(parts.nostrils, new THREE.MeshStandardMaterial({ color: 0x020403 })), tongue);
  head.scale.setScalar(R * .98);
  const snake = new THREE.Group(); snake.add(body, head); scene.add(snake);

  const c = new THREE.Vector3(), n = new THREE.Vector3(), t = new THREE.Vector3(), side = new THREE.Vector3(), up = new THREE.Vector3(), Y = new THREE.Vector3(0, 1, 0), M = new THREE.Matrix4();
  function pose(front) {
    for (let i = 0; i <= RINGS; i++) {
      const u = i / RINGS, s = front - (1 - u) * BODY;
      at(s, c); at(s + .03, n); t.subVectors(n, c).normalize(); side.crossVectors(t, Y).normalize(); up.crossVectors(side, t);
      const r = R * Math.min(1, .05 + 1.25 * Math.pow(u * 1.15, .62)) * (1 + .16 * Math.sin(Math.PI * Math.min(1, u * 1.05)) - .12 * Math.max(0, u - .9) * 10);
      for (let j = 0; j <= SIDES; j++) {
        const a = TAU * j / SIDES, h = -Math.cos(a), w = Math.sin(a), k = i * (SIDES + 1) + j;
        const nx = up.x * h + side.x * w, ny = up.y * h + side.y * w, nz = up.z * h + side.z * w;
        pos.setXYZ(k, c.x + nx * r, c.y + ny * r * .92, c.z + nz * r); nor.setXYZ(k, nx, ny, nz);
      }
      if (i === RINGS) { M.makeBasis(t, up, side); head.quaternion.setFromRotationMatrix(M); head.position.copy(c).addScaledVector(t, -R * .35); }
    }
    pos.needsUpdate = nor.needsUpdate = true;
  }

  let front = L * .30, speed = 0, energy = 4.5, last = performance.now(), raf = 0, visible = true, first = true, px = 0, py = 0, lx = 0, ly = 0, time = 0;
  function resize() {
    const w = host.clientWidth, h = host.clientHeight; if (!w || !h) return;
    renderer.setPixelRatio(Math.min(devicePixelRatio, 1.75)); renderer.setSize(w, h, false); camera.aspect = w / h;
    const half = Math.tan(THREE.MathUtils.degToRad(13)); camera.userData.d = Math.max(3.5 / 2 / half, 7.3 / 2 / half / camera.aspect);
    camera.updateProjectionMatrix(); wake(.1, true);
  }
  function frame(now) {
    let dt = Math.min(.05, (now - last) / 1000); last = now; if (paused()) { dt = 0; energy = speed = 0; } energy -= dt; time += dt;
    speed += ((energy > .9 ? .62 : 0) - speed) * (1 - Math.exp(-2.6 * dt)); front += speed * dt;
    lx += (px - lx) * (1 - Math.exp(-4 * dt)); ly += (py - ly) * (1 - Math.exp(-4 * dt));
    pose(front);
    const flick = Math.max(0, Math.sin(time * 1.5) - .72) * 3.5; tongue.scale.set(1, 1, 1); tongue.position.x = -2.1 * (1 - Math.min(1, flick)); 
    tongue.rotation.z = Math.sin(time * 34) * .03 * flick;
    const d = camera.userData.d ?? 14; const way = Math.min(1, scrollY / innerHeight);   // the eye swings round the serpent as the page goes by
    camera.position.set(lx * 2 + Math.sin(way * 2.2) * d * .3, d * .62 - ly + way * d * .12, d * .79); camera.lookAt(0, -.05, .1);
    renderer.render(scene, camera);
    if (first) { first = false; host.append(renderer.domElement); host.classList.add("is-live"); }
    raf = energy > 0 && visible ? requestAnimationFrame(frame) : 0;
  }
  // "Pause motion" (web/journey.js): the serpent is drawn once more when its size, colours or place on screen need it, and otherwise holds
  const paused = () => document.documentElement.classList.contains("jr-paused");
  function wake(seconds, must) { if (paused() && !must) return; energy = Math.max(energy, seconds); if (!raf && visible) { last = performance.now(); raf = requestAnimationFrame(frame); } }
  new ResizeObserver(resize).observe(host);
  addEventListener("scroll", () => wake(.1), { passive: true });
  new IntersectionObserver(([e]) => { visible = e.isIntersecting; if (visible) wake(.1, true); }).observe(host);
  host.parentElement.addEventListener("pointermove", (e) => { if (e.pointerType !== "mouse") return; const b = host.getBoundingClientRect(); px = (e.clientX - b.left) / b.width - .5; py = (e.clientY - b.top) / b.height - .5; wake(1.4); }, { passive: true });
  renderer.domElement.addEventListener("webglcontextlost", () => { cancelAnimationFrame(raf); visible = false; host.classList.remove("is-live"); });
  resize();
  return { work: () => wake(4.6), setTheme(dark) { renderer.toneMappingExposure = dark ? 1.05 : 1.2; wake(.1, true); } };
}
