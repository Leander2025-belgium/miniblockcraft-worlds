// TERRANOVA 19.0 — reisplanner voor Greenisland over de echte lijnen (trein, metro, tram, bus), zonder verkeersnet.
// Knopen = stations/haltes per lijn; ritten langs de lijn (lengte / gemiddelde snelheid + halteertijd), overstappen
// te voet tussen haltes van andere lijnen binnen 350 m (plus de halve kloktijd als wachttijd), lopen aan begin en einde.
// Gebruikt door tools/check-gc19.mjs (reistest Grand Central) en bruikbaar in het spel (zelfde invoer: LINES, BUS_LINES).
const WALK = 1.35, XFER_R = 350, ACCESS_R = 900;
const SPEED = { trein: 30, metro: 15, tram: 8.5, bus: 8 }; // gemiddeld incl. optrekken en remmen (m/s)
const HEADWAY = { trein: 900, metro: 300, tram: 420, bus: 600 };
const DWELL = 30;

export function buildGreenGraph(lines, busLines = []) {
  const nodes = [];
  const kindOf = (L) => (L.bus ? 'bus' : L.metro ? 'metro' : L.tram ? 'tram' : 'trein');
  for (const L of [...lines, ...busLines]) {
    const kind = kindOf(L), st = (L.stations || []).slice().sort((a, b) => a.s - b.s);
    let prev = null;
    for (const s of st) {
      const p = L.at(s.s), n = { id: nodes.length, line: L.id, kind, name: s.name, s: s.s, x: p.x, z: p.z, y: p.y, adj: [] };
      nodes.push(n);
      if (prev) { const t = Math.abs(s.s - prev.s) / SPEED[kind] + DWELL; prev.adj.push({ n, t, mode: kind }); n.adj.push({ n: prev, t, mode: kind }); }
      prev = n;
    }
  }
  // overstappen: raster van 350 m
  const grid = new Map(), key = (x, z) => Math.floor(x / XFER_R) + ',' + Math.floor(z / XFER_R);
  for (const n of nodes) { const k = key(n.x, n.z); if (!grid.has(k)) grid.set(k, []); grid.get(k).push(n); }
  const near = (x, z, r) => { const out = []; const cx = Math.floor(x / XFER_R), cz = Math.floor(z / XFER_R), m = Math.ceil(r / XFER_R);
    for (let dz = -m; dz <= m; dz++) for (let dx = -m; dx <= m; dx++) for (const n of grid.get(cx + dx + ',' + (cz + dz)) || []) { const d = Math.hypot(n.x - x, n.z - z); if (d <= r) out.push([n, d]); } return out; };
  for (const a of nodes) for (const [b, d] of near(a.x, a.z, XFER_R)) if (b.line !== a.line) a.adj.push({ n: b, t: d / WALK + Math.abs(a.y - b.y) * 1.5 + HEADWAY[b.kind] / 2, mode: 'overstap', m: d });
  return { nodes, near };
}

// reis van punt A naar punt B: { legs: [{ mode, line, from, to, t }], t, walkOnly }
export function planGreen(G, from, to) {
  const direct = Math.hypot(to.x - from.x, to.z - from.z) / WALK;
  const dist = new Float64Array(G.nodes.length).fill(Infinity), prev = new Array(G.nodes.length), done = new Uint8Array(G.nodes.length), heap = [];
  for (const [n, d] of G.near(from.x, from.z, ACCESS_R)) { const t = d / WALK + HEADWAY[n.kind] / 2; if (t < dist[n.id]) { dist[n.id] = t; prev[n.id] = { walk: d }; heap.push([t, n]); } }
  let best = direct, bestEnd = null;
  while (heap.length) {
    let bi = 0; for (let i = 1; i < heap.length; i++) if (heap[i][0] < heap[bi][0]) bi = i;
    const [t, n] = heap[bi]; heap[bi] = heap[heap.length - 1]; heap.pop();
    if (done[n.id] || t > best) continue; done[n.id] = 1;
    const out = Math.hypot(to.x - n.x, to.z - n.z); if (out <= ACCESS_R && t + out / WALK < best) { best = t + out / WALK; bestEnd = n; }
    for (const e of n.adj) { const u = t + e.t; if (u < dist[e.n.id]) { dist[e.n.id] = u; prev[e.n.id] = { p: n, e }; heap.push([u, e.n]); } }
  }
  if (!bestEnd) return { walkOnly: true, t: direct, legs: [{ mode: 'lopen', t: direct }] };
  const chain = []; for (let n = bestEnd; prev[n.id] && prev[n.id].p; n = prev[n.id].p) chain.unshift({ a: prev[n.id].p, b: n, e: prev[n.id].e });
  const legs = [];
  for (const c of chain) {
    const last = legs[legs.length - 1];
    if (c.e.mode !== 'overstap' && last && last.mode === c.e.mode && last.line === c.a.line) { last.to = c.b.name; last.t += c.e.t; continue; }
    legs.push(c.e.mode === 'overstap' ? { mode: 'overstap', from: c.a.name, to: c.b.name, m: Math.round(c.e.m), t: c.e.t } : { mode: c.e.mode, line: c.a.line, from: c.a.name, to: c.b.name, t: c.e.t });
  }
  return { walkOnly: false, t: best, direct, legs };
}

export const planGreenText = (r) => r.walkOnly ? `lopen (${Math.round(r.t / 60)} min)` :
  r.legs.map((l) => l.mode === 'overstap' ? `overstap ${l.m} m` : `${l.mode} ${l.line}: ${l.from} → ${l.to}`).join(' · ') + ` · totaal ${Math.round(r.t / 60)} min`;
