// Snake skin: two interlocking diamond grids give overlapping scales; their height drives the bump, the colour and the gloss.
// uv.x = distance along the body in body radii, uv.y = turn round it from the belly (0 and 1) over the back (0.5).
import * as THREE from "three";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";

const GLSL = `
  varying vec2 vSkin;
  uniform vec3 uBase; uniform float uHead, uAcross;
  float scaleHeight(vec2 p, out float id) {
    vec2 a = fract(p) - .5, b = fract(p + .5) - .5;
    float da = abs(a.x) + abs(a.y), db = abs(b.x) + abs(b.y);
    bool A = da < db; vec2 f = A ? a : b; float d = min(da, db);
    vec2 c = floor(A ? p : p + .5); id = fract(sin(dot(c, vec2(12.99, 78.23)) + (A ? 0. : 3.7)) * 43758.5);
    float body = smoothstep(.5, .36, d), keel = exp(-abs(f.x) * 22.) * .35;
    return body * (.62 + f.y * .75) + keel * body;                 // each scale rises towards the tail and overlaps the next
  }`;

export function skinMaterial(base, { head = false, across = 18, vertex = null } = {}) {
  const m = new THREE.MeshStandardMaterial({ roughness: .36, metalness: .28 });
  m.userData.u = { uBase: { value: new THREE.Color(base) }, uHead: { value: head ? 1 : 0 }, uAcross: { value: across }, ...(vertex?.uniforms ?? {}) };
  m.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, m.userData.u);
    s.vertexShader = s.vertexShader
      .replace("#include <common>", `#include <common>\nvarying vec2 vSkin; attribute vec2 aSkin;\n${vertex?.head ?? ""}`)
      .replace("#include <begin_vertex>", `#include <begin_vertex>\nvSkin = aSkin;\n${vertex?.body ?? ""}`);
    s.fragmentShader = s.fragmentShader
      .replace("#include <common>", `#include <common>\n${GLSL}\n${vertex?.fragHead ?? ""}`)
      .replace("#include <clipping_planes_fragment>", `#include <clipping_planes_fragment>\n${vertex?.fragBody ?? ""}`)
      .replace("#include <color_fragment>", `#include <color_fragment>
        float back = 1. - abs(vSkin.y - .5) * 2.;                                      // 0 belly, 1 crown
        float fine = 1. + uHead * smoothstep(.8, 4., vSkin.x) * .7;
        vec2 sp = vec2(vSkin.y * uAcross, vSkin.x * uAcross / 6.9 * fine);
        float sid, sh = scaleHeight(sp, sid);
        float px = max(fwidth(sp.x), fwidth(sp.y)), near = 1. - smoothstep(.16, .5, px);   // fade before the pattern aliases
        float saddle = smoothstep(.2, -.25, abs(fract(vSkin.x / 9.) - .5) * 2. - back * 1.05 + .12) * (1. - uHead * .75);
        float stripe = uHead * smoothstep(.05, .0, abs(back - .56 - .02 * vSkin.x)) * smoothstep(1., 2.4, vSkin.x);
        vec3 silver = mix(uBase, vec3(.80, .86, .83), .82);
        vec3 col = mix(silver, uBase, smoothstep(.10, .34, back));
        col = mix(col, uBase * .16, saddle * .9); col = mix(col, uBase * .12, stripe * .85);
        col *= mix(1., mix(.72, 1.18, sid), near * .7);
        col = mix(col, col * mix(.18, 1.25, sh), near);
        col = mix(col, vec3(.78, .86, .82), near * .14 * smoothstep(.75, 1.05, sh));   // worn silver tips
        diffuseColor.rgb *= col;`)
      .replace("#include <roughnessmap_fragment>", `float roughnessFactor = mix(roughness, mix(.72, .24, sh), near);`)
      .replace("#include <normal_fragment_maps>", `
        { vec3 sx = dFdx(-vViewPosition), sy = dFdy(-vViewPosition); vec2 dh = vec2(dFdx(sh), dFdy(sh)) * near * length(sx) * mix(5., 4., uHead);
          vec3 r1 = cross(sy, normal), r2 = cross(normal, sx); float det = dot(sx, r1);
          normal = normalize(abs(det) * normal - sign(det) * (dh.x * r1 + dh.y * r2) * .5); }`)
      .replace("#include <emissivemap_fragment>", `#include <emissivemap_fragment>
        float fr = pow(1. - abs(dot(normalize(normal), normalize(vViewPosition))), 3.);
        totalEmissiveRadiance += fr * mix(uBase, vec3(.35, .75, .72), .5) * .30;`);
  };
  return m;
}

// The Blender head, as float geometry in units of the neck radius: nose along +x, up +y.
function bake(mesh) {
  const g = new THREE.BufferGeometry(), src = mesh.geometry;
  for (const name of ["position", "normal", "uv"]) {
    const a = src.attributes[name]; if (!a) continue;
    const f = new Float32Array(a.count * a.itemSize);
    for (let i = 0; i < a.count; i++) for (let c = 0; c < a.itemSize; c++) f[i * a.itemSize + c] = a.getComponent(i, c);
    g.setAttribute(name === "uv" ? "aSkin" : name, new THREE.BufferAttribute(f, a.itemSize));
  }
  g.setIndex(src.index.clone()); g.applyMatrix4(mesh.matrixWorld);
  if (g.attributes.aSkin) { const s = g.attributes.aSkin; for (let i = 0; i < s.count; i++) s.setY(i, 1 - s.getY(i)); }  // glTF flips v
  return g;
}
let headPromise = null;
export function loadHead(url) {
  headPromise ??= new GLTFLoader().loadAsync(url).then(({ scene }) => {
    scene.updateMatrixWorld(true);
    const get = (n) => bake(scene.getObjectByName(n));
    return { head: get("Head"), eyes: get("Eyes"), nostrils: get("Nostrils"), tongue: get("Tongue") };
  });
  return headPromise;
}
export function eyeMaterial() {
  const m = new THREE.MeshStandardMaterial({ roughness: .06, metalness: 0 });
  m.onBeforeCompile = (s) => {
    s.vertexShader = s.vertexShader.replace("#include <common>", "#include <common>\nvarying vec3 vEye;").replace("#include <begin_vertex>", "#include <begin_vertex>\nvEye = position;");
    s.fragmentShader = s.fragmentShader.replace("#include <common>", "#include <common>\nvarying vec3 vEye;").replace("#include <color_fragment>", `#include <color_fragment>
      vec2 e = vec2(vEye.x - 3.06, vEye.y - .36) / .25; float r = length(e);
      float slit = smoothstep(.0, .07, abs(e.x) - .17 * sqrt(max(0., 1. - e.y * e.y * 1.3)));
      vec3 iris = mix(vec3(.93, .97, .80), vec3(.42, .60, .30), smoothstep(.15, .9, r)) * (.85 + .15 * sin(atan(e.y, e.x) * 34.));
      diffuseColor.rgb = mix(vec3(.004), iris, slit) * smoothstep(1.02, .86, r);`);
  };
  return m;
}
