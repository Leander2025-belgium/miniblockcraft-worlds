# TERRANOVA 18.1 — Greenisland Mega Revolution

Branch `terranova-greenisland-revolution`, basis `main` 4f89351. Alles in deze versie is een **voorstel** (`canon: false`) bovenop de bestaande Greenisland-canon; bestaande lijnen, stations en opslagbestanden blijven werken.

## Wat er gebouwd is

| Fase | Onderdeel | Status |
|---|---|---|
| 1 | Audit, netkaart Munkbay Central, savegame-back-up v11 vóór elke migratie | klaar |
| 2a | Grand Central treinniveau: 30 sporen, 15 eilandperrons, wisselstraten aan beide kanten, sporentoewijzing, rijwegvergrendeling | klaar |
| 2b | Straatniveau: busstation met 15 perrons, tramstation met 10 sporen, winkelgalerij langs beide gevels (46 units) | klaar (zie beperkingen) |
| 3 | Metrohal onder het station: 10 sporen, 5 trappenhuizen; extra treindiensten in de dienstregeling; streekbussen X10/R31/R32 starten in het busstation | klaar (zie beperkingen) |
| 4 | Groter centrum: Galerij Centraal, Passage Stationsplein, Grand Central Hotel | klaar |
| 5 | Munkbay Mega Mall (240 × 130 m, 4 lagen): winkelstraten, atrium, foodcourt op de bovenste laag | klaar |
| 6 | Baai: promenade met palmen (treeKind 9), jachthaven met steigers, 4 hotels met kamers en bedden | klaar |
| 7 | Toerisme: toeristische plekken; reizigers tussen 9 en 20 u nabij die plekken zijn voor 45 % toeristen | klaar (beperkt) |
| 8 | Tests, 16 schermafdrukken vóór/na, dit rapport | klaar |

## Tests

| Test | Resultaat |
|---|---|
| `tools/check-gc181.mjs` | OK — 30 sporen met diensten, 15 busperrons, 10 tramsporen, 10 metrosporen, 5 metrotrappen, 46 winkels, X10/R31/R32 vanaf GC, 0 geplande conflicten in de rijwegvergrendeling |
| `tools/check-green.mjs` | exit 0 — bus 37 meldingen (main: 35), tram 5 (main: 3), spoor 0 fouten |
| `tools/check-tunnels.mjs greenisland` | 0 geblokkeerd |
| `tools/check-depots.mjs` | alles in orde |
| `tools/check-gi181-city.mjs` (nieuw) | OK — 5 hotels met bedden, mall met rekken, promenade, 1326 palmblokken, jachthaven |
| `tests/run-all.mjs` | alle controles geslaagd |
| browsertest `tests/browser/gc181.cjs` (SwiftShader) | alles in orde — perron, spoor, overkapping, lift, 2 treinen op spoor (max. afwijking 1,99 m), vertrekbord met geldige sporen, 0 JS-fouten |

Gevraagde tests 1 (alle 30 sporen), 5 (wissels), 6 (geen vergrendelingsconflicten), 10 (borden), 21 (bestaande lijnen), 22 (oude opslag intact) en 23 (geen JS-fouten) zitten in bovenstaande checks en de browsertest.

## Schermafdrukken

`terranova-greenisland-revolution/voor/` (main) en `…/na/` (deze branch), 8 standpunten: GC-perron, GC vanuit de lucht, busstation, tramstation, metrohal, Mega Mall, promenade/jachthaven, baaihotels. Gemaakt met `tools/shots-gir.cjs` (serveert de map rechtstreeks van schijf). Op een aantal standpunten was de 3D-geometrie na 150 s nog niet volledig opgebouwd (teller onderaan in beeld); verre gebouwen kunnen dus ontbreken.

**Let op:** alle beelden en eventuele fps-cijfers komen uit headless Chromium met **SwiftShader (software-rendering)**. Dat zegt niets over prestaties op echte hardware.

## Eerlijke beperkingen

- Alleen **X10, R31 en R32** gebruiken de busperrons; de andere 12 perrons zijn infrastructuur zonder lijn.
- **Tramstation en metrohal zijn alleen infrastructuur**: er zijn geen tram- of metrolijnen naar die sporen omgelegd.
- Met realistische vertragingen blijft er **510 s per dag** aan overlap op perronsporen over (gepland: 0).
- Het **M4-depot** naast het station is weggehaald om ruimte te maken.
- Eén ICEF-onderdoorgang bij (131411, 27487) heeft minder vrije hoogte dan de check wil (geen slaagcriterium).
- Greenisland heeft **geen bewoners met dagritme** (samenleving); alleen een toeristenvoorkeur bij het kiezen van reizigerstypes.
- Grafische veranderingen zijn **minimaal**: nieuwe materialen voor mall en hotels, palmen; geen nieuwe shaders.
- check-green meldt 2 bus- en 2 trammeldingen meer dan main (gevolg van de nieuwe straat onder het viaduct); geen fouten.

## Savegames

Opslag gaat vóór migratie als back-up v11 opzij; oude opslagbestanden laden ongewijzigd (test 22).
