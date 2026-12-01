// TERRANOVA 17.0 — nabewerking voor de zware profielen (Ultra en Cinematic). Alleen ingeschakeld als het profiel het
// vraagt: de lichtere profielen tekenen rechtstreeks naar het scherm zoals vroeger (geen extra kosten).
//  - ambient occlusion uit de diepte (schermruimte, 12 monsters op een gedraaide spiraal, met afstandscontrole zodat
//    voorwerpen ver achter elkaar elkaar niet verduisteren): hoeken, voegen, onder meubels en tussen gebouwen;
//  - gloed rond felle lichtpunten (lampen, schermen, ledlijnen, zon op glas): helder deel op 1/4 resolutie, twee
//    vervagingsrondes, zacht opgeteld (alleen Cinematic);
//  - kleurcorrectie: licht S-vormig contrast, iets meer verzadiging, een lichte vignet.
// Kleurruimte: de scène wordt in een doel getekend dat zich als het scherm gedraagt (zelfde tonemapping en sRGB-uitvoer
// voor de Three.js-materialen, zie isXRRenderTarget hieronder); de nabewerking rekent de kleuren terug naar lineair waar
// dat nodig is (gloed optellen) en schrijft opnieuw sRGB.
import * as THREE from 'three';

const QUAD_VERT = `varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }`;
const BRIGHT = `uniform sampler2D tColor; uniform vec2 px; varying vec2 vUv;
vec3 lin(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }
void main() {
  vec3 s = vec3(0.0);
  for (int i = 0; i < 4; i++) { vec2 o = vec2(float(i - (i / 2) * 2) - 0.5, float(i / 2) - 0.5) * px * 2.0; s += lin(texture2D(tColor, vUv + o).rgb); }
  s *= 0.25; float l = max(s.r, max(s.g, s.b));
  gl_FragColor = vec4(s * smoothstep(0.72, 1.0, l), 1.0);
}`;
const BLUR = `uniform sampler2D tSrc; uniform vec2 dir; varying vec2 vUv;
void main() {
  vec3 s = texture2D(tSrc, vUv).rgb * 0.227;
  s += (texture2D(tSrc, vUv + dir * 1.385).rgb + texture2D(tSrc, vUv - dir * 1.385).rgb) * 0.316;
  s += (texture2D(tSrc, vUv + dir * 3.231).rgb + texture2D(tSrc, vUv - dir * 3.231).rgb) * 0.070;
  gl_FragColor = vec4(s, 1.0);
}`;
const COMPOSITE = `uniform sampler2D tColor; uniform sampler2D tDepth; uniform sampler2D tBloom;
uniform vec2 px; uniform float near; uniform float far; uniform float aoOn; uniform float bloomOn; uniform float grade;
uniform float aoRadius; uniform float tanHalf; uniform float aspect; uniform float day;
varying vec2 vUv;
float viewZ(vec2 uv) { float d = texture2D(tDepth, uv).r; return (near * far) / ((far - near) * d - far); } // negatief (camera kijkt langs -z)
vec3 viewPos(vec2 uv) { float z = viewZ(uv); return vec3((uv * 2.0 - 1.0) * vec2(tanHalf * aspect, tanHalf) * -z, z); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
vec3 lin(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }
vec3 srgb(vec3 c) { return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)); }
void main() {
  vec3 col = texture2D(tColor, vUv).rgb;
  float d0 = texture2D(tDepth, vUv).r;
  float ao = 1.0;
  if (aoOn > 0.5 && d0 < 0.9999) {
    vec3 P = viewPos(vUv);
    // normaal uit de buren (scherp genoeg voor blokken)
    vec3 Px = viewPos(vUv + vec2(px.x, 0.0)), Py = viewPos(vUv + vec2(0.0, px.y));
    vec3 N = normalize(cross(Px - P, Py - P));
    float dist = -P.z, rad = aoRadius / max(dist, 0.5) / (tanHalf * 2.0); // straal in schermeenheden (± aoRadius meter)
    rad = clamp(rad, 3.0 * px.y, 0.12);
    float occ = 0.0, ang = hash(gl_FragCoord.xy) * 6.2832;
    for (int i = 0; i < 12; i++) {
      float f = (float(i) + 0.5) / 12.0, a = ang + float(i) * 2.39996;
      vec2 o = vec2(cos(a), sin(a) / aspect) * rad * f;
      vec3 S = viewPos(vUv + o), v = S - P; float l = length(v);
      float range = 1.0 - smoothstep(aoRadius * 0.6, aoRadius * 1.6, l);
      occ += max(dot(N, v / max(l, 1e-3)) - 0.12, 0.0) * range;
    }
    ao = 1.0 - clamp(occ / 12.0 * 1.6, 0.0, 0.7) * (1.0 - smoothstep(120.0, 260.0, dist));
  }
  vec3 c = lin(col) * ao;
  if (bloomOn > 0.5) c += texture2D(tBloom, vUv).rgb * mix(0.35, 0.55, 1.0 - day);
  c = srgb(c);
  if (grade > 0.5) {
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(l), c, 1.07);                          // iets meer verzadiging
    c = c + (c - 0.5) * 0.06 * (1.0 - abs(c - 0.5) * 2.0); // zacht S-contrast in de middentonen
    vec2 q = vUv - 0.5; c *= 1.0 - 0.22 * smoothstep(0.32, 0.85, dot(q, q) * 2.0); // vignet
  }
  gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}`;

export class PostFX {
  constructor(renderer) {
    this.r = renderer; this.w = 0; this.h = 0; this.mode = null;
    this.scene = new THREE.Scene(); this.cam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    this.quad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2)); this.quad.frustumCulled = false; this.scene.add(this.quad);
    const mk = (frag, u) => new THREE.ShaderMaterial({ vertexShader: QUAD_VERT, fragmentShader: frag, uniforms: u, depthTest: false, depthWrite: false, toneMapped: false });
    this.mBright = mk(BRIGHT, { tColor: { value: null }, px: { value: new THREE.Vector2() } });
    this.mBlur = mk(BLUR, { tSrc: { value: null }, dir: { value: new THREE.Vector2() } });
    this.mComp = mk(COMPOSITE, { tColor: { value: null }, tDepth: { value: null }, tBloom: { value: null }, px: { value: new THREE.Vector2() }, near: { value: 0.1 }, far: { value: 1000 },
      aoOn: { value: 1 }, bloomOn: { value: 0 }, grade: { value: 1 }, aoRadius: { value: 1.6 }, tanHalf: { value: 0.6 }, aspect: { value: 1 }, day: { value: 1 } });
    this.stats = { frames: 0 };
  }
  // mode: null (uit), 'ultra' (AO + kleur), 'cinematic' (AO + gloed + kleur, multisampling)
  setMode(mode) { if (mode === this.mode) return; this.mode = mode; this.dispose(true); }
  ensure(w, h) {
    if (this.rt && w === this.w && h === this.h) return;
    this.dispose(true); this.w = w; this.h = h;
    const rt = new THREE.WebGLRenderTarget(w, h, { depthBuffer: true, samples: 0 }); // geen multisampling: met een dieptetextuur gaf dat een zwart beeld in WebGL2 (SwiftShader); randen worden in de compositie verzacht
    rt.depthTexture = new THREE.DepthTexture(w, h); rt.depthTexture.type = THREE.UnsignedIntType;
    // gedraagt zich als het scherm: Three.js past tonemapping en sRGB-uitvoer toe zoals bij rechtstreeks tekenen
    rt.isXRRenderTarget = true; rt.texture.colorSpace = THREE.SRGBColorSpace;
    this.rt = rt;
    if (this.mode === 'cinematic') {
      const bw = Math.max(1, w >> 2), bh = Math.max(1, h >> 2);
      this.b1 = new THREE.WebGLRenderTarget(bw, bh, { type: THREE.HalfFloatType, depthBuffer: false });
      this.b2 = new THREE.WebGLRenderTarget(bw, bh, { type: THREE.HalfFloatType, depthBuffer: false });
    }
  }
  // vóór het tekenen van de scène: doel kiezen
  begin() {
    if (!this.mode) return false;
    const s = this.r.getDrawingBufferSize(this._v || (this._v = new THREE.Vector2()));
    this.ensure(s.x, s.y);
    this.r.setRenderTarget(this.rt); return true;
  }
  // na het tekenen: nabewerking naar het scherm
  end(camera, env) {
    const r = this.r, u = this.mComp.uniforms;
    if (this.mode === 'cinematic') {
      this.mBright.uniforms.tColor.value = this.rt.texture; this.mBright.uniforms.px.value.set(1 / this.w, 1 / this.h);
      this.pass(this.mBright, this.b1);
      for (let i = 0; i < 2; i++) {
        this.mBlur.uniforms.tSrc.value = this.b1.texture; this.mBlur.uniforms.dir.value.set(1 / this.b1.width, 0); this.pass(this.mBlur, this.b2);
        this.mBlur.uniforms.tSrc.value = this.b2.texture; this.mBlur.uniforms.dir.value.set(0, 1 / this.b1.height); this.pass(this.mBlur, this.b1);
      }
    }
    u.tColor.value = this.rt.texture; u.tDepth.value = this.rt.depthTexture; u.tBloom.value = this.b1 ? this.b1.texture : null;
    u.px.value.set(1 / this.w, 1 / this.h); u.near.value = camera.near; u.far.value = camera.far;
    u.tanHalf.value = Math.tan(THREE.MathUtils.degToRad(camera.fov) / 2); u.aspect.value = camera.aspect;
    u.bloomOn.value = this.mode === 'cinematic' ? 1 : 0; u.day.value = env ? env.day : 1;
    this.pass(this.mComp, null);
    this.stats.frames++;
  }
  pass(mat, target) { this.quad.material = mat; this.r.setRenderTarget(target); this.r.render(this.scene, this.cam); }
  dispose(keepMats) {
    for (const k of ['rt', 'b1', 'b2']) { if (this[k]) { this[k].depthTexture?.dispose(); this[k].dispose(); this[k] = null; } }
    this.w = this.h = 0;
    if (!keepMats) { this.mBright.dispose(); this.mBlur.dispose(); this.mComp.dispose(); this.quad.geometry.dispose(); }
  }
}
