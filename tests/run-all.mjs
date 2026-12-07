// Alle automatische controles zonder browser (node tests/run-all.mjs):
// Reuzenberg-vorm, Alpengebouwen, Alpenspoor, echte steden op een helling, Nova Metropool, Greenisland.
// Browsertests (Playwright, met een lokale server op poort 8765): zie tests/browser/ en tests/worker-shared-tile.html.
import { spawnSync } from 'child_process';
const checks = [
  ['Reuzenberg: vorm exact behouden', 'tools/check-reuzenberg.mjs'],
  ['Alpen: gebouwen (zwevend, in de grond, ingangen)', 'tools/check-alpen-buildings.mjs'],
  ['Alpen: spoor, perrons, kabelbaanstations', 'tools/check-alpen-rail.mjs'],
  ['Echte steden: funderingen en tegelnaden op een helling', 'tools/check-osm-terrain.mjs'],
  ['Heel België: Ardennen-tegels (niets afgesneden, y0)', 'tools/check-belgie.mjs'],
  ['Nova Metropool: gebouwen, naden, startbanen', 'tools/check-metropool.mjs'],
  ['Greenisland: spoor, gebouwen, wegen, naden', 'tools/check-green.mjs'],
  ['Megatower: 1.000 m, kamers bereikbaar, deuren, liften, snelreizen', 'tools/check-megatower.mjs'],
  ['Megatower 16.1: nieuwe gevel, ribben, lichtbanden, sky gardens, luifel, exact 1.000 m', 'tools/check-megagevel.mjs'],
  ['Savegames 16.1: bewerkte stukken behouden, eigen blokken bij vernieuwen', 'tools/check-migratie.mjs'],
  ['16.2: unieke winkelnamen, treinlijnen met vast spoor, bewoners winkelen, Galleria-schil', 'tools/check-162.mjs'],
  ['17.0: vier treinlijnen, galerijen en hal van Grand Central, winkelgedrag, hyperloop in het midden van de buis', 'tools/check-17.mjs'],
  ['17.0: carrières piloot, vrachtwagen en scheepskapitein (diensten, rijbewijzen, uitdagingen)', 'tools/check-carriere17.mjs'],
  ['17.0: zelfgebouwde wegen in het verkeer (middenstreep, rijstroken, kruispunt, helling, foutmelding)', 'tools/check-builtroads.mjs'],
  ['Megatower Grand Central: 22/10/6 perronsporen bereikbaar, vrijprofiel, liften, winkels, hyperloopbuis', 'tools/check-grandcentral.mjs'],
  ['Megatower City: lanen, gaten, bruggen, sporen, determinisme', 'tools/check-megacity.mjs'],
  ['18.0 hybride renderer: Megatower Plaza volgt de voxels, verbergt alleen wat vervangen is, wereld ongewijzigd', 'tools/check-plaza18.mjs'],
  ['18.1 Munkbay Grand Central: 30 sporen, rijwegen, sporentoewijzing, vergrendeling, borden, vaste diensten', 'tools/check-gc181.mjs'],
  ['Munkbay 18.1: Grand Mall, hotels, galerijen, promenade, palmen, jachthaven, toerisme', 'tools/check-gi181-city.mjs'],
  ['Diepe ondergrond: geen achtergebleven rots in tunnels', 'tools/check-underground.mjs'],
  ['Tunnels Megatower City: vrijprofiel van de metro', 'tools/check-tunnels.mjs', ['megatower']],
  ['Tunnels Greenisland: vrijprofiel trein (4,06 m breed, dak 5,5 m)', 'tools/check-tunnels.mjs', ['greenisland', '--snel']],
  ['Tunnels Alpen: vrijprofiel trein (4,06 m breed, dak 5,5 m)', 'tools/check-tunnels.mjs', ['alpen', '--snel']],
  ['Greenisland: automatische treinen over de wissels, rijwegen zonder conflict', 'tools/check-wisselroutes.mjs'],
  ['Greenisland: remises (vrije plek, ballast en hal, uit- en inrukken zonder conflict)', 'tools/check-depots.mjs'],
  ['Megatower City: gevels (alle soorten, niet meer driehoeken dan vroeger)', 'tools/check-gevels.mjs'],
  ['Dubbeldekker: beide verdiepingen bereikbaar via de trap, elke zitplaats bij een loopplek', 'tools/check-dubbeldekker.mjs'],
  ['Multiplayerserver (proef): aanmelden, posities, bouwvolgorde, weigeringen, ratelimiet, opslag', 'tools/check-multiplayer.mjs'],
  ['Economie: uitdagingen, examen en rijbewijs, loon, bouwopdrachten (ViridCoin)', 'tools/check-economy.mjs'],
  ['Reisplanner: voorkeuren (snelste, overstappen, wandelen, toegankelijk) en alternatieven', 'tools/check-planner.mjs'],
  ['Reisplanner over een verkeersnet (Nova Metropool, echte steden): lopen, metro, tram, bus, overstappen', 'tools/check-localplan.mjs'],
  ['Treinbeveiliging: seinen, remcurve, ATB (waarschuwing, ingreep), STS, waakinrichting', 'tools/check-atb.mjs'],
  ['Adaptieve kwaliteit: 60 of stabiele 30 FPS op nagebootste toestellen, vaste grens Batterijbesparing', 'tools/check-adaptive.mjs'],
  ['18.2: verre LOD van Munkbay zonder spitse objecten (torens als rechte blokken)', 'tools/check-lod-spikes.mjs'],
  ['18.2: Munkbay megastad (dichtheid, variatie, Grand Mall, boulevard, strandhotels, bewoners)', 'tools/check-gi182-city.mjs'],
  ['19.0: herbruikbare realistische laag (Greenisland-boulevard) volgt de voxels en bouwmodus; Plaza-bewerkingen niet meer overschilderd', 'tools/check-realism19.mjs'],
  ['19.0: Greenisland interieurs (Grand Mall: supermarkt, kleding, elektronica, restaurants, bioscoopfoyer; hotelkamertypes)', 'tools/check-gi19-interiors.mjs'],
  ['19.0: savegamemigratie Greenisland v13 → v14 (back-ups, niets overschreven)', 'tools/check-mig19.mjs'],
  ['19.0: Munkbay Grand Central: tramuitgangen, metro M2/M4–M7 vrijprofiel, reistest via Grand Central', 'tools/check-gc19.mjs'],
  ['19.0: LOD reizigers (silhouet vanaf 70 m) en voertuigen', 'tools/check-lod19.mjs'],
  ['19.0: bouwmodus gebogen onderdelen (ronde muur, boog)', 'tools/check-build19.mjs'],
  ['19.0: carrière: bouwopdracht ronde uitkijktoren (ViridCoin, spelgeld)', 'tools/check-carriere19.mjs'],
  ['19.0: geluid: gemurmel op drukke plekken van Greenisland', 'tools/check-audio19.mjs'],
];
let fail = 0;
for (const [name, file, extra] of checks) {
  const t = Date.now(), r = spawnSync(process.execPath, [file, ...(extra || [])], { encoding: 'utf8', cwd: new URL('..', import.meta.url).pathname });
  const ok = r.status === 0;
  if (!ok) fail++;
  console.log(`${ok ? '✓' : '✗'} ${name} (${((Date.now() - t) / 1000).toFixed(0)} s)\n   ${(r.stdout || '').trim().split('\n').slice(0, ok ? 2 : 12).join('\n   ')}${r.stderr && !ok ? '\n   ' + r.stderr.trim().split('\n').slice(0, 5).join('\n   ') : ''}`);
}
console.log(fail ? `${fail} controle(s) mislukt` : 'Alle controles geslaagd');
process.exitCode = fail ? 1 : 0;
