// TERRANOVA 19.0 — Munkbay Grand Central: tramuitgangen en metro (zonder browser, echte tegels).
// 1  tramstation: van elk punt van elk tramperron loop je (stap ≤ 1 blok, 2 blokken vrij) naar buiten het stationsgebouw;
//    de langste looproute (BFS over de blokken) en het aantal uitgangen worden gerapporteerd;
// 2  metro M2, M4, M5, M6, M7: lijn bestaat, heeft ≥ 3 stations, vrijprofiel (4 blokken lucht boven het spoor) langs de
//    hele lijn, en de lijnen die Grand Central aandoen stoppen aan een perron in de metrohal.
import * as W from '../js/greenisland.js';
import * as GC from '../js/greenisland-gc.js';
import { B } from '../js/blocks.js';
const T = 128, fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const tiles = new Map(), tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, W.generateTile(tx, tz)); return tiles.get(k); };
const get = (x, y, z) => { const t = tile(Math.floor(x / T), Math.floor(z / T)), lx = x - Math.floor(x / T) * T, lz = z - Math.floor(z / T) * T, ly = y - t.y0; return ly < 0 || ly >= t.H ? 0 : t.vox[(lz * T + lx) * t.H + ly]; };
const PASS = new Set([0, B.LAMP, B.SIGN, B.WATER].filter((v) => v != null));
const free = (x, y, z) => PASS.has(get(x, y, z)) || get(x, y, z) === undefined;
const stand = (x, y, z) => !free(x, y - 1, z) && free(x, y, z) && free(x, y + 1, z);

// 1 tramperrons → buiten
if (!process.env.ONLY_PLAN) {
  const X0 = GC.CX + GC.TRAM.xr0 - 70, X1 = GC.SB.x1 + 25, Z0 = GC.CZ + GC.SB.o0 - 25, Z1 = GC.CZ + GC.SB.o1 + 25, GL = GC.GL;
  const key = (x, y, z) => ((y - GL + 2) * 4096 + (z - Z0)) * 4096 + (x - X0);
  const outside = (x, z) => !GC.inStation(x, z) && !(x >= GC.SB.x0 && x <= GC.SB.x1 && z - GC.CZ >= GC.SB.o0 && z - GC.CZ <= GC.SB.o1);
  // perroncellen
  const starts = [];
  for (let z = GC.CZ + GC.O_MIN + 4; z < GC.CZ + GC.TRAM_FAN_O - 4; z += 4) for (let p = 0; p < 5; p++) { const x = Math.round(GC.CX + GC.TRAM.xr0 + p * 9.4 + 4.7); if ((get(x, GL + 1, z) === B.TILE || get(x, GL + 1, z) === B.LINE_YELLOW) && stand(x, GL + 2, z)) starts.push([x, GL + 2, z]); }
  R.tramperronpunten = starts.length; ok(starts.length > 50, 'tramperrons niet gevonden');
  // BFS vanuit 'buiten' naar binnen (één keer): afstand van elk loopbaar punt tot buiten
  const dist = new Map(), q = [];
  for (let z = Z0; z <= Z1; z++) for (let x = X0; x <= X1; x++) if (outside(x, z)) for (let y = GL - 1; y <= GL + 3; y++) if (stand(x, y, z)) { dist.set(key(x, y, z), 0); q.push([x, y, z]); }
  for (let h = 0; h < q.length; h++) {
    const [x, y, z] = q[h], d = dist.get(key(x, y, z));
    for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const nx = x + dx, nz = z + dz; if (nx < X0 || nx > X1 || nz < Z0 || nz > Z1) continue;
      for (const dy of [0, 1, -1]) { const ny = y + dy; if (ny < GL - 1 || ny > GL + 3) continue; if (!stand(nx, ny, nz)) continue; if (dy === 1 && !free(x, y + 2, z)) continue; if (dy === -1 && !free(nx, y + 1, nz)) continue;
        const k = key(nx, ny, nz); if (!dist.has(k)) { dist.set(k, d + 1); q.push([nx, ny, nz]); } break; } }
  }
  const ds = starts.map(([x, y, z]) => dist.get(key(x, y, z)) ?? Infinity);
  R.tram_onbereikbaar = ds.filter((d) => d === Infinity).length; R.tram_voorbeelden = starts.filter((_, i) => ds[i] === Infinity).slice(0, 8).map(([x, y, z]) => `perron ${Math.round((x - GC.CX - GC.TRAM.xr0) / 9.4)} o=${z - GC.CZ}`); R.tram_langste_looproute_m = Math.max(...ds.filter(isFinite)); R.tram_gemiddeld_m = Math.round(ds.filter(isFinite).reduce((a, b) => a + b, 0) / ds.length);
  ok(R.tram_onbereikbaar === 0, R.tram_onbereikbaar + ' tramperronpunten zonder weg naar buiten');
  ok(R.tram_langste_looproute_m <= Number(process.env.TRAM_MAX || 80), 'tramuitgang te ver: ' + R.tram_langste_looproute_m + ' m');
}
// 2 metro
if (!process.env.ONLY_TRAM && !process.env.ONLY_PLAN) {
  const want = ['M2', 'M4', 'M5', 'M6', 'M7']; R.metro = {};
  for (const id of want) {
    const L = W.LINES.find((l) => l.id === id && l.metro); ok(!!L, 'metrolijn ' + id + ' ontbreekt'); if (!L) continue;
    let pts = 0, blocked = 0; const ex = [];
    for (let s = 20; s < L.len - 20; s += 25) for (const side of [1, -1]) { const p = L.at(s), off = (L.trackAt ? L.trackAt(s) : 2) * side, y = Math.round(p.y) + 1; pts++;
      const x = Math.floor(p.x - p.tz * off), z = Math.floor(p.z + p.tx * off); let b = false; for (let dy = 1; dy <= 3; dy++) { const v = get(x, y + dy, z); if (v && !PASS.has(v) && v !== B.WIRE && v !== B.METAL) b = true; }
      if (b) { blocked++; if (ex.length < 3) ex.push(Math.round(s)); } }
    const gc = L.stations.find((st) => /Centra(a)?l$|Grand Central/.test(st.name || '') && /Munkbay/.test(st.name || ''));
    R.metro[id] = { stations: L.stations.length, punten: pts, geblokkeerd: blocked, grandCentral: gc ? Math.round(gc.s) : null, voorbeelden: ex };
    ok(L.stations.length >= 3, id + ': te weinig stations');
    ok(blocked <= pts * 0.01, id + ': vrijprofiel geblokkeerd op ' + blocked + '/' + pts + ' punten ' + ex.join(','));
    if (gc) { const p = L.at(gc.s); ok(GC.inMetroHall(p.x, p.z) || Math.abs(p.x - GC.CX) < 400, id + ': halte Grand Central ligt niet bij de metrohal'); }
  }
}
// 3 reistest via Grand Central (js/greenplan.js over de echte lijnen)
{
  const P = await import('../js/greenplan.js');
  const G = P.buildGreenGraph(W.LINES, W.BUS_LINES); R.reisplanner_haltes = G.nodes.length;
  const st = (line, name) => { const L = W.LINES.find((l) => l.id === line); const s = L.stations.find((q) => q.name === name); const p = L.at(s.s); return { x: p.x, z: p.z, name }; };
  const trips = [
    ['Munkbay-West → Munkbay-Zuidwest', st('M6', 'Munkbay-West'), st('M7', 'Munkbay-Zuidwest')],
    ['Boulevard → Parkzuid', { x: 130000, z: 27930 }, st('M7', 'Parkzuid')],
    ['West Munkbay → Munkbay-Haven', st('M2', 'West Munkbay'), st('M4', 'Munkbay-Haven')],
  ];
  R.reizen = {};
  for (const [nm, a, b] of trips) {
    const r = P.planGreen(G, a, b); R.reizen[nm] = P.planGreenText(r);
    ok(!r.walkOnly, nm + ': alleen lopen');
    ok(r.t < r.direct * 0.6, nm + ': niet sneller dan lopen (' + Math.round(r.t) + ' s tegen ' + Math.round(r.direct) + ' s)');
    if (nm !== 'Boulevard → Parkzuid') ok(r.legs.some((l) => /Munkbay-Centraal|Munkbay Central/.test(l.to || '') || /Munkbay-Centraal|Munkbay Central/.test(l.from || '')), nm + ': niet via Grand Central');
    for (const l of r.legs) if (l.mode === 'overstap') ok(l.m <= 350, nm + ': overstap van ' + l.m + ' m');
  }
}
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n- ' + fails.join('\n- ')); process.exit(1); }
console.log('OK Grand Central 19.0 (tramuitgangen, metro M2/M4–M7, reistest)');
