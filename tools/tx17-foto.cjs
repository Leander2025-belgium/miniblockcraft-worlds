// Foto's van het referentietreinmodel (Terranova Express) los van de wereld: kop van voren-opzij, zijkant, en de drie
// detailniveaus naast elkaar. Gebruik: node tools/tx17-foto.cjs map  (testserver op :8765)
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const OUT = process.argv[2] || 'docs/terranova-17';
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 1100, height: 620 } });
  const errs = []; p.on('pageerror', e => errs.push(e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(path.join(__dirname, '../node_modules/three/build/three.module.js')), contentType: 'application/javascript' }));
  await p.goto('http://localhost:8765/tools/blank.html').catch(() => {});
  await p.setContent('<html><body style="margin:0;background:#cfd8e0"></body></html>');
  await p.addScriptTag({ type: 'importmap', content: JSON.stringify({ imports: { three: 'http://localhost:8765/node_modules/three/build/three.module.js' } }) });
  await p.evaluate(async () => {
    const THREE = await import('three'), { shellParts } = await import('http://localhost:8765/js/trainshell.js');
    const r = new THREE.WebGLRenderer({ antialias: true }); r.setSize(1100, 620); document.body.appendChild(r.domElement);
    const mat = new THREE.MeshBasicMaterial({ vertexColors: true });
    const add = (o, x, z, ry = 0, grp = new THREE.Group()) => { for (const k of ['paint', 'trim', 'light', 'win']) if (o && o[k]) grp.add(new THREE.Mesh(o[k], mat)); grp.position.set(x, 0, z); grp.rotation.y = ry; return grp; };
    const car = (type, z, level = 0) => { const s = shellParts({ type, L: 26, doors: type === 'txCab' ? [2, 17] : [2, 23] }, [1, 2]), g = new THREE.Group();
      if (level === 0) { add(s.body, 0, 0, 0, g); for (const bz of s.bogieZ) { const bb = add(s.bogie, 0, bz); g.add(bb); } if (s.panto) { const pp = add(s.panto, 0, 0); pp.position.set(...s.pantoAt); g.add(pp); } }
      else add(level === 1 ? s.mid : s.lod, 0, 0, 0, g);
      g.position.z = z; return g; };
    window.__shot = (which) => {
      const sc = new THREE.Scene(); sc.background = new THREE.Color(0xcfd8e0);
      const ground = new THREE.Mesh(new THREE.PlaneGeometry(400, 400), new THREE.MeshBasicMaterial({ color: 0x8c8f86 })); ground.rotation.x = -Math.PI / 2; ground.position.y = -0.02; sc.add(ground);
      for (const x of [-0.75, 0.75]) { const rl = new THREE.Mesh(new THREE.BoxGeometry(0.08, 0.16, 300), new THREE.MeshBasicMaterial({ color: 0x5b5f66 })); rl.position.set(x, 0.08, 0); sc.add(rl); }
      const cam = new THREE.PerspectiveCamera(40, 1100 / 620, 0.1, 1000);
      if (which === 'kop') { sc.add(car('txCab', 0), car('txMid', -26.6)); cam.position.set(9, 4.2, 26); cam.lookAt(0, 2.6, 6); }
      if (which === 'zijkant') { sc.add(car('txCab', 13.3), car('txMid', -13.3)); cam.position.set(30, 4, 2); cam.lookAt(0, 2.8, 2); }
      if (which === 'niveaus') { for (const [lv, x] of [[0, -6], [1, 0], [2, 6]]) { const c = car('txCab', 0, lv); c.position.x = x; sc.add(c); } cam.position.set(4, 7, 34); cam.lookAt(0, 2.5, 4); }
      r.render(sc, cam);
    };
  });
  fs.mkdirSync(OUT, { recursive: true });
  for (const w of ['kop', 'zijkant', 'niveaus']) { await p.evaluate((w) => window.__shot(w), w); await p.screenshot({ path: path.join(OUT, `tx17-${w}.png`) }); }
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  await b.close();
})();
