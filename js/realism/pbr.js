// TERRANOVA 18.0 — realistische laag: één fysisch gebaseerd materiaal (PBR-achtig) voor alle procedurele
// geometrie bovenop de voxelwereld (bestrating, bomen, banken, lantaarns, fontein, plantenbakken ...).
//
// - Deelt de uniforms van de wereldshader (js/game.js): zon, hemel, mist, schaduwkaart, natheid, sneeuw, tijd,
//   grafisch niveau. Daardoor vallen de nieuwe objecten in precies hetzelfde licht als de voxels, ontvangen ze de
//   schaduw van de zon en werpen ze die zelf (laag 1 = schaduwpas).
// - Het materiaal per hoekpunt zit in een attribuut (aM = materiaal-id, ruwheid): alle objecten van een gebied
//   kunnen in één tekenopdracht, en de details (voegen, korrel, schors, nerven) worden in de shader berekend uit
//   wereld- of objectcoördinaten. Geen fototexturen: alles is procedureel en eigen werk (geen licentiekwesties).
// - Dezelfde rekenwijze als de wereld (sRGB-ruimte, gedeelde tonemapping uit js/materials.js), zodat er geen
//   naad in kleur of helderheid ontstaat tussen voxel en realistisch object.
import * as THREE from 'three';
import { TONE_GLSL } from '../materials.js';

// materiaal-id's (attribuut aM.x)
export const M = {
  PLAIN: 0, PAVING: 1, ASPHALT: 2, CONCRETE: 3, METAL: 4, BARK: 5, LEAVES: 6, WATER: 7, LAMP: 8, WOOD: 9,
  SOIL: 10, BUSH: 11, POLISHED: 12, GRATE: 13, JET: 14, CURB: 15, SLAB: 16, SETT: 17,
};

export const MAX_LAMPS = 12;

const VERT = /* glsl */`
attribute vec2 aM;
attribute vec3 aCol;
varying vec2 vM;
varying vec3 vCol;
varying vec3 vWorld;
varying vec3 vNrm;
varying vec3 vView;
varying float vDist;
varying vec2 vUv;
varying vec3 vObj;
uniform float time;
void main() {
  vec4 p = vec4(position, 1.0);
  vec3 nn = normal;
#ifdef USE_INSTANCING
  p = instanceMatrix * p;
  nn = mat3(instanceMatrix) * nn;
#endif
  vec4 wp = modelMatrix * p;
  vObj = position;
  // wind: bladeren en struiken bewegen een beetje (meer hoger in de kruin)
  if (aM.x > 5.5 && aM.x < 6.5 || aM.x > 10.5 && aM.x < 11.5) {
    float sway = sin(time * 1.3 + wp.x * 0.21 + wp.z * 0.17) * 0.5 + sin(time * 2.9 + wp.x * 0.9 + wp.y * 0.7) * 0.25;
    wp.xz += vec2(0.06, 0.045) * sway * clamp(position.y * 0.12, 0.0, 1.0);
  }
  vWorld = wp.xyz;
  vNrm = normalize(mat3(modelMatrix) * nn);
  vM = aM;
  vCol = aCol;
#ifdef USE_INSTANCING_COLOR
  vCol *= instanceColor;
#endif
  vUv = uv;
  vec4 mv = viewMatrix * wp;
  vDist = length(mv.xyz);
  vView = cameraPosition - wp.xyz;
  gl_Position = projectionMatrix * mv;
}`;

const FRAG = /* glsl */`
uniform sampler2D leafMap;
uniform sampler2D shadowMap;
uniform mat4 shadowMatrix;
uniform float shadowOn;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyTop;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float day;
uniform float time;
uniform float wet;
uniform float snowCover;
uniform float fx;
uniform float streetY;
uniform vec4 lampP[${MAX_LAMPS}];
uniform float lampN;
uniform vec4 fountain;   // xyz = midden, w = straal van het bassin
varying vec2 vM;
varying vec3 vCol;
varying vec3 vWorld;
varying vec3 vNrm;
varying vec3 vView;
varying float vDist;
varying vec2 vUv;
varying vec3 vObj;
${TONE_GLSL}
float h3(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }
float h2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
  vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h2(i), h2(i + vec2(1.0, 0.0)), f.x), mix(h2(i + vec2(0.0, 1.0)), h2(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p) { return 0.62 * vnoise(p) + 0.38 * vnoise(p * 2.03 + 17.1); } // 2 octaven (goedkoop genoeg voor elke pixel)
// dezelfde schaduw als de wereld (js/game.js)
float shadowAt(vec3 wp, vec3 n) {
  if (shadowOn < 0.5) return 1.0;
  vec4 sc = shadowMatrix * vec4(wp + n * 0.06, 1.0);
  vec3 p = sc.xyz / sc.w;
  if (p.x < 0.0 || p.y < 0.0 || p.x > 1.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
  vec2 px = vec2(1.0) / vec2(textureSize(shadowMap, 0));
  float s = 0.0;
  if (fx > 1.5) {
    float a0 = h3(floor(wp * 4.0)) * 6.2832;
    for (int i = 0; i < 16; i++) { float f = sqrt((float(i) + 0.5) / 16.0), a = a0 + float(i) * 2.39996; s += (p.z - 0.0009 > texture(shadowMap, p.xy + vec2(cos(a), sin(a)) * f * px * 2.2).r) ? 0.0 : 1.0; }
    s /= 16.0;
  } else {
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) s += (p.z - 0.0009 > texture(shadowMap, p.xy + vec2(float(i), float(j)) * px).r) ? 0.0 : 1.0;
    s /= 9.0;
  }
  vec2 e = min(p.xy, 1.0 - p.xy);
  return mix(1.0, s, smoothstep(0.0, 0.08, min(e.x, e.y)));
}
vec3 envRefl(vec3 r, float rough, float daylight, vec3 L) {
  float y = r.y, az = atan(r.z, r.x);
  vec3 sky = mix(fogColor, skyTop, clamp(y * 1.6, 0.0, 1.0)) * daylight;
  float colA = floor(az * 26.0), hgt = 0.03 + 0.16 * h3(vec3(colA, 1.0, 2.0)) * h3(vec3(colA, 3.0, 1.0));
  float bld = step(y, hgt) * step(-0.02, y);
  float win = step(0.72, h3(vec3(floor(az * 210.0), floor(y * 90.0), 7.0))) * (1.0 - day);
  vec3 city = mix(vec3(0.20, 0.23, 0.28) * (0.35 + 0.65 * daylight), vec3(1.0, 0.82, 0.55), win * 0.8);
  vec3 env = mix(sky, mix(city, fogColor * daylight, 0.25 + 0.35 * smoothstep(0.0, hgt, y)), bld);
  env = mix(env, vec3(0.13, 0.13, 0.14) * (0.3 + 0.7 * daylight), smoothstep(-0.01, -0.12, y));
  env += sunColor * pow(max(dot(r, L), 0.0), mix(900.0, 12.0, rough)) * mix(6.0, 0.4, rough) * day;
  return mix(env, mix(fogColor, skyTop, 0.45) * daylight * 0.9, rough * 0.7);
}
vec3 ggxSpec(vec3 n, vec3 v, vec3 L, float rough, vec3 F0) {
  vec3 H = normalize(L + v); float NdL = max(dot(n, L), 0.0), NdV = max(dot(n, v), 1e-3), NdH = max(dot(n, H), 0.0);
  float a = max(0.045, rough * rough), a2 = a * a, d = NdH * NdH * (a2 - 1.0) + 1.0, D = a2 / (3.14159 * d * d);
  float k = a * 0.5, Vis = 0.25 / ((NdL * (1.0 - k) + k) * (NdV * (1.0 - k) + k));
  vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, v), 0.0), 5.0);
  return min(D * Vis, 40.0) * F * NdL;
}
// voeg tussen platen: 0 midden in de plaat, 1 in de voeg (anti-aliased met de pixelgrootte)
float joint(vec2 q, float w) {
  vec2 f = abs(fract(q) - 0.5) * 2.0;          // 1 aan de rand
  vec2 fw = fwidth(q) * 2.0 + 1e-4;
  vec2 j = smoothstep(vec2(1.0 - w) - fw, vec2(1.0 - w), f);
  return max(j.x, j.y);
}

void main() {
  float mid = floor(vM.x + 0.5);
  float rough = vM.y;
  vec3 alb = vCol;
  vec3 n = normalize(vNrm);
  if (!gl_FrontFacing && mid != 6.0) n = -n; // bladkaarten: gebogen normaal van de kruin, niet omdraaien
  vec3 V = normalize(vView);
  vec3 L = normalize(sunDir);
  float metal = 0.0, emit = 0.0, alpha = 1.0, cavity = 1.0, trans = 0.0, porous = 0.0;
  float detail = clamp(1.0 - vDist / 90.0, 0.0, 1.0); // fijne korrel alleen dichtbij (geen flikkering veraf)
  vec2 wxz = vWorld.xz;

  if (mid == 1.0) {
    // ---- natuursteen bestrating (Megatower Plaza) ----
    porous = 1.0;
    float fd = length(wxz - fountain.xz);
    vec2 cxz = vec2(5184.0, 5184.0);
    float cheb = max(abs(wxz.x - cxz.x), abs(wxz.y - cxz.y));
    vec2 q; vec2 id; float jw = 0.022;
    if (fd < fountain.w + 12.0) {
      // rond de fontein: concentrische ringen van kasseien (polair)
      float ang = atan(wxz.y - fountain.z, wxz.x - fountain.x);
      float ring = fd / 0.55;
      float per = max(6.0, floor(6.2832 * fd / 0.6));
      q = vec2(ring, ang / 6.2832 * per + floor(ring) * 0.5);
      id = floor(q);
      alb = mix(vec3(0.30, 0.30, 0.31), vec3(0.42, 0.40, 0.38), h2(id));
      if (mod(floor(ring), 7.0) < 1.0) alb = vec3(0.62, 0.60, 0.56);
      rough = 0.82; jw = 0.09;
    } else if (cheb < 58.0) {
      // voorplein van de toren: grote gepolijste granietplaten 1,2 × 1,2 m
      q = (wxz - cxz) / 1.2;
      id = floor(q);
      alb = mix(vec3(0.66, 0.66, 0.65), vec3(0.76, 0.75, 0.73), h2(id));
      if (mod(id.x + id.y, 2.0) < 1.0) alb *= 0.93;
      rough = 0.32; jw = 0.02;
    } else {
      // het grote plein: platen 1,5 × 0,75 m in halfsteensverband, lengte naar de toren toe
      bool ns = abs(wxz.x - cxz.x) < abs(wxz.y - cxz.y);
      vec2 p = ns ? wxz.yx : wxz;
      q = vec2(p.x / 1.5, p.y / 0.75);
      q.x += mod(floor(q.y), 2.0) * 0.5;
      id = floor(q);
      float v = h2(id + 3.1);
      alb = mix(vec3(0.55, 0.53, 0.50), vec3(0.67, 0.64, 0.60), v);
      // donkere banden van basalt langs de bomenrijen (elke 18 m)
      float band = abs(mod(p.y - cxz.y + 9.0, 18.0) - 9.0);
      if (band < 0.75) alb = mix(vec3(0.24, 0.24, 0.25), vec3(0.30, 0.29, 0.29), v);
      rough = 0.72;
    }
    // granietkorrel: zwarte en witte spikkels, iets glanzende kristallen
    float sp = h2(floor(wxz * 38.0));
    alb *= mix(1.0, 0.72 + 0.5 * step(0.9, sp) + 0.18 * sp, detail * 0.6);
    alb *= 0.94 + 0.12 * fbm(wxz * 0.35);
    rough = mix(rough, rough * 0.6, step(0.97, sp) * detail);
    float j = joint(q, jw) * mix(0.35, 1.0, detail); // veraf vervagen de voegen (anders een raster van lijnen)
    // voegen: donker, ruw, licht verzonken (de normaal kantelt naar de voeg toe)
    alb = mix(alb, alb * 0.45, j * 0.8);
    rough = mix(rough, 0.95, j);
    cavity = 1.0 - j * 0.35;
    if (fx > 0.5) {
      vec2 f = fract(q) - 0.5;
      vec2 fw = fwidth(q);
      vec2 bev = smoothstep(vec2(0.48) - fw * 3.0, vec2(0.5), abs(f)) * sign(f);
      n = normalize(n + vec3(bev.x, 0.0, bev.y) * 0.35 * detail);
    }
    // vuil en slijtage: iets donkerder waar veel gelopen wordt (vlakke, lage frequentie)
    alb *= 0.92 + 0.08 * vnoise(wxz * 0.05);
  } else if (mid == 2.0) {
    // ---- asfalt: fijne steenslag, teervlekken ----
    porous = 1.0;
    float g = h2(floor(wxz * 24.0));
    alb = vec3(0.17, 0.17, 0.18) * (0.85 + 0.3 * mix(0.5, g, detail)) * (0.9 + 0.2 * fbm(wxz * 0.25));
    rough = 0.9 - 0.25 * step(0.96, g) * detail;
  } else if (mid == 3.0 || mid == 15.0) {
    // ---- beton (gestraald): korrel en luchtbelletjes; banden licht afgerond ----
    porous = 1.0;
    vec2 tp = abs(n.y) > 0.5 ? wxz : (abs(n.x) > 0.5 ? vWorld.zy : vWorld.xy);
    float g = h2(floor(tp * 30.0));
    alb *= (0.9 + 0.12 * fbm(tp * 1.7)) * mix(1.0, 0.86 + 0.2 * g, detail);
    if (g > 0.985) alb *= mix(1.0, 0.5, detail);
    rough = 0.85;
  } else if (mid == 4.0) {
    // ---- metaal (gepoederlakt of geborsteld) ----
    metal = rough < 0.35 ? 1.0 : 0.25;
    alb *= 0.95 + 0.05 * vnoise(vObj.xy * 40.0);
  } else if (mid == 5.0) {
    // ---- schors: verticale groeven, schubben; uv.x rond de stam, uv.y langs de stam ----
    float ridge = abs(fract(vUv.x * 9.0 + vnoise(vUv * vec2(4.0, 1.2)) * 0.8) - 0.5) * 2.0;
    float plate = vnoise(vec2(vUv.x * 14.0, vUv.y * 3.5));
    alb *= mix(0.55, 1.08, smoothstep(0.15, 0.7, ridge)) * (0.85 + 0.3 * plate);
    rough = 0.95; cavity = 0.75 + 0.25 * ridge;
  } else if (mid == 6.0 || mid == 11.0) {
    // ---- blad: textuur met bladvormen (blad-kaarten) of dicht struikgewas; licht schijnt erdoor ----
    if (mid == 6.0) {
      vec4 lt = texture(leafMap, vUv);
      if (lt.a < 0.5) discard;
      alb *= lt.rgb * 1.6;
    } else {
      alb *= 0.8 + 0.4 * vnoise(vWorld.xz * 6.0 + vWorld.y * 3.0);
    }
    trans = 0.55; rough = 0.7;
    // binnenkant van de kruin donkerder (zelfschaduw): via de hoogte in het object
    cavity = mix(0.55, 1.0, clamp(vObj.y / 9.0, 0.0, 1.0));
  } else if (mid == 7.0) {
    // ---- water van de fontein ----
    float t = time;
    vec2 w = vec2(sin(wxz.x * 2.1 + t * 1.7) + sin(wxz.y * 2.7 - t * 1.3), sin(wxz.y * 1.9 + t * 1.5) + sin(wxz.x * 3.1 + t * 2.1));
    // kringen rond de straal in het midden
    float fd = length(wxz - fountain.xz);
    w += normalize(wxz - fountain.xz + 1e-4) * sin(fd * 5.0 - t * 4.0) * 1.5 * exp(-fd * 0.25);
    n = normalize(vec3(w.x * 0.06, 1.0, w.y * 0.06));
    alb = vec3(0.04, 0.16, 0.18);
    rough = 0.03;
  } else if (mid == 8.0) {
    // ---- lamp (led-armatuur): 's avonds fel ----
    emit = mix(0.25, 2.4, clamp(1.0 - day * 1.5, 0.0, 1.0));
  } else if (mid == 9.0) {
    // ---- hout (hardhout latten): nerf langs de lat ----
    float grain = vnoise(vec2(vObj.x * 1.0 + vObj.z * 1.0, (vObj.y) * 40.0) * vec2(2.0, 1.0));
    alb *= 0.82 + 0.3 * grain;
    rough = 0.6; porous = 0.6;
  } else if (mid == 10.0) {
    // ---- aarde met mulch ----
    float g = h2(floor(wxz * 20.0));
    alb = mix(vec3(0.17, 0.12, 0.08), vec3(0.32, 0.22, 0.13), g) * (0.85 + 0.3 * fbm(wxz * 2.0));
    rough = 0.98; porous = 1.0;
  } else if (mid == 12.0) {
    // ---- gepolijst donker graniet (fontein, sokkels) ----
    float g = h2(floor(vWorld.xz * 40.0 + vWorld.y * 13.0));
    alb *= mix(1.0, 0.75 + 0.5 * step(0.88, g), detail * 0.7);
    rough = 0.18;
  } else if (mid == 13.0) {
    // ---- boomrooster (gietijzer): ringen van sleuven ----
    vec2 d = vUv; // -1..1 over het rooster
    float r = max(abs(d.x), abs(d.y));
    float slot = step(0.55, fract(r * 7.0)) * step(0.3, r) * step(r, 0.96);
    if (slot > 0.5) alb = vec3(0.08, 0.06, 0.04);
    metal = 0.6; rough = 0.55;
  } else if (mid == 16.0 || mid == 17.0) {
    // ---- TERRANOVA 19.0: generieke stoeptegels (16, 0,6 × 0,6 m, halfsteens) en kasseien (17, 0,22 × 0,15 m);
    // kleur uit aCol, zodat elk wereld zijn eigen steen kan kiezen (js/realism/surface.js) ----
    porous = 1.0;
    vec2 q = mid == 16.0 ? wxz / 0.6 : vec2(wxz.x / 0.22, wxz.y / 0.15);
    q.x += mod(floor(q.y), 2.0) * 0.5;
    vec2 id = floor(q);
    float v = h2(id + 7.3);
    alb *= (mid == 16.0 ? 0.92 + 0.14 * v : 0.78 + 0.4 * v) * (0.93 + 0.12 * fbm(wxz * 0.3));
    float sp = h2(floor(wxz * 34.0));
    alb *= mix(1.0, 0.86 + 0.24 * sp, detail * 0.5);
    rough = mid == 16.0 ? 0.8 : 0.7;
    float j = joint(q, mid == 16.0 ? 0.025 : 0.09) * mix(0.35, 1.0, detail);
    alb = mix(alb, alb * 0.5, j * 0.8);
    rough = mix(rough, 0.95, j);
    cavity = 1.0 - j * 0.35;
    if (fx > 0.5 && mid == 17.0) { vec2 f = fract(q) - 0.5; n = normalize(n + vec3(f.x, 0.0, f.y) * 0.5 * detail); } // bolle kasseien
  } else if (mid == 14.0) {
    // ---- waterstraal: half doorzichtig, stromend ----
    float s = vnoise(vec2(vUv.x * 6.0, vUv.y * 8.0 - time * 6.0));
    alpha = 0.35 + 0.4 * s;
    alb = vec3(0.85, 0.93, 0.98);
    emit = 0.15;
    rough = 0.05;
  }

  float daylight = mix(0.13, 1.0, day);
  float NdL = dot(n, L);
  float sunF = max(NdL, 0.0);
  float sh = (sunF > 0.0 || trans > 0.0) ? shadowAt(vWorld, n) : 1.0;
  float upF = n.y * 0.5 + 0.5;
  vec3 ambientC = mix(vec3(0.42, 0.40, 0.36), mix(fogColor, skyTop, 0.5) * 0.95 + 0.12, upF);
  vec3 light = ambientC * (0.5 + 0.4 * daylight) * daylight * cavity + sunColor * (0.78 * sunF * sh * day) * (0.55 + 0.45 * cavity);
  // licht door bladeren heen (achterlicht)
  if (trans > 0.0) light += sunColor * max(-NdL, 0.0) * trans * 0.5 * sh * day * vec3(0.9, 1.0, 0.6);
  float nightF = clamp(1.0 - day * 1.6, 0.0, 1.0);
  light += (vec3(0.05, 0.065, 0.1) * upF + vec3(0.09, 0.065, 0.035) * (1.0 - smoothstep(4.0, 40.0, vWorld.y - streetY)) * (0.6 + 0.4 * upF)) * nightF * cavity;
  // lantaarns op het plein: echte lichtplassen (afstand², hoek), alleen 's avonds en 's nachts
  vec3 lampSpec = vec3(0.0);
  if (lampN > 0.5 && nightF > 0.0) {
    for (int i = 0; i < ${MAX_LAMPS}; i++) {
      if (float(i) >= lampN) break;
      vec3 d = lampP[i].xyz - vWorld; float dd = dot(d, d); vec3 ld = d * inversesqrt(dd);
      float att = lampP[i].w * 26.0 / (dd + 4.0) * smoothstep(900.0, 300.0, dd);
      float cone = smoothstep(0.2, 0.75, ld.y); // naar beneden gericht armatuur
      vec3 lc = vec3(1.0, 0.82, 0.58);
      light += lc * att * cone * (max(dot(n, ld), 0.0) + trans * 0.4) * nightF;
      lampSpec += lc * att * cone * ggxSpec(n, V, ld, max(rough, 0.12), vec3(0.04)) * nightF * 0.6;
    }
  }
  vec3 col = alb * light * 1.12;

  // weerspiegeling en glans
  vec3 F0 = mix(vec3(0.04), clamp(alb * 1.25 + 0.05, 0.0, 1.0), metal);
  float NdV = max(dot(n, V), 0.0);
  float wetF = (porous > 0.0 && n.y > 0.5) ? wet : 0.0;
  if (wetF > 0.01) {
    // nat: donkerder, gladder, plassen in de voegen en kuilen
    float puddle = smoothstep(0.55, 0.8, fbm(wxz * 0.18)) + (1.0 - cavity) * 0.8;
    col *= 1.0 - 0.3 * wetF * porous;
    rough = mix(rough, 0.05, clamp(wetF * (0.4 + 0.6 * puddle), 0.0, 1.0));
    if (puddle > 0.5) n = normalize(mix(n, vec3(0.0, 1.0, 0.0), wetF));
  }
  if (mid == 7.0) {
    vec3 r = reflect(-V, n);
    float fr = 0.02 + 0.98 * pow(1.0 - NdV, 5.0);
    vec3 deep = vec3(0.03, 0.12, 0.13) * light;
    col = mix(deep, envRefl(r, 0.02, daylight, L), clamp(fr * 1.4 + 0.1, 0.0, 1.0));
    col += sunColor * ggxSpec(n, V, L, 0.04, vec3(0.02)) * day * sh;
  } else {
    vec3 Fe = F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(1.0 - NdV, 5.0);
    float envAmt = metal > 0.5 ? 0.35 + 0.65 * (1.0 - rough) : (1.0 - rough) * 0.8;
    // ruwe, niet-metalen oppervlakken weerspiegelen nauwelijks: dan alleen een egale hemelkleur (scheelt per pixel veel rekenwerk)
    vec3 env = (rough > 0.62 && metal < 0.5) ? mix(fogColor, skyTop, 0.45) * daylight * 0.9 : envRefl(reflect(-V, n), rough, daylight, L);
    col = mix(col * (1.0 - metal * 0.45), env * mix(vec3(1.0), alb * 1.5 + 0.08, metal), Fe * envAmt * cavity);
    col += sunColor * ggxSpec(n, V, L, max(rough, 0.06), F0) * day * sh * (1.0 - trans * 0.8);
  }
  col += lampSpec;
  if (emit > 0.0) col = max(col, vCol * emit);
  // sneeuw op bovenkanten
  if (snowCover > 0.01 && n.y > 0.6 && emit == 0.0 && mid != 7.0) {
    float k = smoothstep(0.35, 0.65, snowCover * 1.3 - 0.1 + (vnoise(wxz * 1.3) - 0.5) * 0.3);
    col = mix(col, vec3(0.92, 0.94, 0.98) * (0.22 + 0.78 * day) * (0.65 + 0.35 * sh), k * 0.92);
  }
  float fog = smoothstep(fogNear, fogFar, vDist);
  fog = clamp(fog * (1.0 - 0.12 * clamp((vWorld.y - cameraPosition.y) / 180.0, 0.0, 1.0)), 0.0, 1.0);
  vec3 fc = mix(fogColor, sunColor * 0.9 + fogColor * 0.3, pow(max(dot(-V, L), 0.0), 6.0) * 0.35 * day);
  gl_FragColor = vec4(tnToneSrgb(mix(max(col, vec3(0.0)), fc, fog)), alpha);
}`;

// procedurele bladtextuur (eigen werk): honderden kleine bladeren in verschillende groentinten op een
// doorzichtige achtergrond; gebruikt op de blad-kaarten van de bomen
export function leafTexture() {
  const S = 256, c = document.createElement('canvas'); c.width = c.height = S;
  const x = c.getContext('2d');
  let seed = 7; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  x.clearRect(0, 0, S, S);
  for (let i = 0; i < 520; i++) {
    const r = Math.hypot(rnd() - 0.5, rnd() - 0.5);
    const px = S / 2 + (rnd() - 0.5) * S * 0.92 * (1 - r * 0.3), py = S / 2 + (rnd() - 0.5) * S * 0.92 * (1 - r * 0.3);
    if (Math.hypot(px - S / 2, py - S / 2) > S * 0.47) continue;
    const a = rnd() * Math.PI * 2, len = 9 + rnd() * 9, w = len * (0.42 + rnd() * 0.18);
    const g = 0.55 + rnd() * 0.45, y = 0.75 + rnd() * 0.3;
    x.save(); x.translate(px, py); x.rotate(a);
    x.fillStyle = `rgb(${Math.round(70 * g * y)},${Math.round(120 * g)},${Math.round(40 * g)})`;
    x.beginPath(); x.moveTo(-len / 2, 0); x.quadraticCurveTo(0, -w, len / 2, 0); x.quadraticCurveTo(0, w, -len / 2, 0); x.fill();
    x.strokeStyle = `rgba(30,50,20,0.5)`; x.lineWidth = 0.7; x.beginPath(); x.moveTo(-len / 2, 0); x.lineTo(len / 2, 0); x.stroke();
    x.restore();
  }
  // takjes
  x.strokeStyle = 'rgb(60,45,30)'; x.lineWidth = 1.6;
  for (let i = 0; i < 6; i++) { x.beginPath(); x.moveTo(S / 2, S / 2); x.lineTo(S / 2 + (rnd() - 0.5) * S * 0.7, S / 2 + (rnd() - 0.5) * S * 0.7); x.stroke(); }
  const t = new THREE.CanvasTexture(c);
  t.generateMipmaps = true; t.minFilter = THREE.LinearMipmapLinearFilter; t.anisotropy = 4;
  return t;
}

// het materiaal maken; `world` = de uniforms van de wereldshader (g.matOpaque.uniforms): gedeeld, niet gekopieerd
export function makeRealMaterial(world, opt = {}) {
  const shared = ['shadowMap', 'shadowMatrix', 'shadowOn', 'sunDir', 'sunColor', 'skyTop', 'fogColor', 'fogNear', 'fogFar', 'day', 'time', 'wet', 'snowCover', 'fx', 'streetY'];
  const uniforms = {
    leafMap: { value: opt.leafMap || null },
    lampP: opt.lampP || { value: Array.from({ length: MAX_LAMPS }, () => new THREE.Vector4()) },
    lampN: opt.lampN || { value: 0 },
    fountain: opt.fountain || { value: new THREE.Vector4(0, -1e5, 0, 0) },
  };
  for (const k of shared) uniforms[k] = world[k] || { value: k === 'fx' ? 1 : 0 };
  const m = new THREE.ShaderMaterial({ vertexShader: VERT, fragmentShader: FRAG, uniforms, transparent: !!opt.transparent, depthWrite: !opt.transparent, side: opt.side ?? THREE.FrontSide });
  m.extensions = { derivatives: true };
  return m;
}
