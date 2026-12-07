# TERRANOVA 19.0 — ONTWIKKELVERSIE (ronde 1)

Branch `terranova-19`, versie `2026-12-07a`. Alleen singleplayer. **Niet samengevoegd met `main`**: dat gebeurt pas
na een expliciete "go". Deze versie is niet af. Hieronder staat per onderdeel wat gebouwd en getest is, wat
gedeeltelijk klaar is en wat nog niet gebouwd is.

## Audit en baseline
- De basis is `main` @ `b07ccb1` (18.2): run-all 35/35 groen.
- Er zijn twee realistische lagen:
  - **Megatower Plaza** (18.0, `js/realism/plaza*.js`): een vaste indeling uit de generator.
  - **De nieuwe per-chunk-laag** (`js/realism/surface.js`): deze leest bij het meshen de actuele voxels.
- Busdiagnose Greenisland (`tools/diag-bus19.mjs`, dezelfde regels als `check-green`):
  - baseline: **215** van 200 164 punten niet vrij of niet op het wegdek;
  - na deze ronde: **152**.

## Gebouwd en getest
| Onderdeel | Wat | Controle |
|---|---|---|
| Herbruikbare realistische laag | `RealSurface` maakt per chunk tegels, kasseien, asfalt, fietspad en busbaan met markering. De gebieden staan in `js/realism/regions.js`. Er zijn bomen met een eigen LOD. Nieuwe PBR-materialen zijn `SLAB` (tegels in halfsteens verband) en `SETT` (kasseien). Greenisland gebruikt de laag op de Grand Shopping Boulevard. Je zet hem aan of uit met de instelling *Realistische laag*. | `tools/check-realism19.mjs` |
| Bouwmodus × realistische laag | Een weggehaald of overbouwd blok wordt niet meer als bestrating getekend, omdat de laag per chunk uit de voxels wordt afgeleid. Op Megatower Plaza zet een bewerkte cel `edited`/`dirty`; daarna worden de grond en de bomen opnieuw opgebouwd. Ook een fout is opgelost: als een blok twee keer verborgen werd, kon het verloren gaan (herstel loopt nu in omgekeerde volgorde). | `check-realism19` (weghalen, blok erop, luifel, muur, tegel neerzetten; Plaza-masker) |
| Grand Mall | De mall heeft 6 lagen. Elke unit krijgt een soort en een eigen inrichting: supermarkt (koelwand, groentekratten, schappen, kassa's), kleding (paspoppen, rekken, spiegelwand, paskamers), elektronica (tv-wand, techschappen, vitrine), restaurant met keuken (fornuis, spoelbak, koelkast), foodcourt, en een bioscoopfoyer (kaartjesautomaten, snackbar, banken) met twee zalen. | `tools/check-gi19-interiors.mjs`: 755 kassa's, 904 koelwanden, 2728 kledingrekken, 506 tv-wanden, 150 fornuizen, 3792 stoelen |
| Strandhotels | Elk hotel heeft een lobby met receptie en lounge en drie kamertypes: standaard, twin en suite (de suite heeft een bad). Elke kamer heeft een badkamer, een bureau, een tv en een kast. | `check-gi19-interiors` |
| Bewonersoverzicht Greenisland | De knop *Samenleving* werkt ook op Greenisland. Er is een nieuwe tabel *Per wijk* met de wijken van Munkbay (Centrum, Oost, Zuidoost, …), andere plaatsen en het buitengebied. | `check-realism19`: 12 000 bewoners in 16 wijken |
| Bus op bergwegen | In haarspeldbochten liggen twee wegtunnels boven elkaar, maar per kolom werd alleen de dichtstbijzijnde weg uitgeboord. Nu wordt ook de tweede tunnel uitgeboord (≥ 8 blokken hoogteverschil). | `diag-bus19`: 215 → 152 |
| Savegames | De Greenisland-generator gaat van 13 naar 14. Van elke bewerkte tegel op het hele eiland wordt eenmalig een back-up `@v13` gemaakt. Bewerkte tegels zelf worden nooit overschreven. | `tools/check-mig19.mjs` (voert de MIG-lus uit `app.js` letterlijk uit) |
| Versie | `version.json`, de query in `index.html`, `APP_VERSION`, een versieregel in `sw.js` (de cachenaam blijft bewust ongewijzigd) en het menulabel "TERRANOVA 19.0 — ONTWIKKELVERSIE". | — |

## Gedeeltelijk
- **Bussen op bergwegen**: er blijven 152 punten over, vooral op B60, X3x/X4x en R41. De oorzaak is dat de hoogte van een buslijn uit de *dichtstbijzijnde* weg komt (`busLineFrom`). Waar twee wegen dicht bij elkaar liggen, is dat soms de verkeerde weg. Twee pogingen om dit op te lossen (hoogtecontinuïteit, vergelijking met de spoorhoogte) maakten het slechter (604 en 859 punten) en zijn teruggedraaid. Een goede oplossing is dat de buslijn de weg-id van zijn route bijhoudt.
- **Screenshots voor/na**: er is 1 van de 20 locaties gemaakt (`docs/terranova-19/voor|na/01-boulevard.png`). Onder SwiftShader (±0,5 fps) heeft de boulevard ±90 s nodig om helemaal te laden met de laag aan, tegen ±60 s met de laag uit. Bij een kortere wachttijd ligt het verre LOD-vlak van een nog niet geladen tegel over de straat. Dat laadgedrag bestond al. Dit zijn **geen metingen op echte hardware**.

## Nog niet gebouwd (open taken)
- Boulevard 's nachts (lichtplassen van de realistische laag op Greenisland).
- Grand Central: upgrade van de hal, betere tramuitgangen, controle van de metrolijnen M2/M4/M5/M6/M7 en een reistest.
- Megatower: torenvisuals, instaptest voor de hyperloop, Galleria en Grand Boulevard.
- LOD voor NPC's en voertuigen, en extra regressietests voor transport.
- Bouwmodus: gebogen onderdelen, kopiëren en plakken.
- Carrières en audio-uitbreiding (de ViridCoin-economie blijft ongewijzigd, zonder echte betalingen).
- Prestatiemeting op echte hardware en de overige 19 screenshotlocaties.
- Overige werelden: de 8 meren en TX17 zijn niet aangeraakt en blijven zoals ze waren.

## Tests
`node tests/run-all.mjs`: zie het resultaat onderaan na de laatste run.
