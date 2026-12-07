# TERRANOVA 19.0 — rapport (rondes 1 en 2)

Branch `terranova-19`, versie `2026-12-07a`. Alleen singleplayer. Alle werelden, netten, savegames en
instellingen blijven behouden. Bewerkte tegels worden nooit overschreven; ze krijgen alleen een back-up.

Alle metingen in dit rapport komen uit de ontwikkelomgeving: Node zonder browser, of Chromium met
**SwiftShader** (software-rendering, ±0,5 fps). Dat zijn **geen metingen op echte hardware**.

## Overzicht per onderdeel
| Onderdeel | Wat er gebouwd is | Controle |
|---|---|---|
| Herbruikbare realistische laag | `js/realism/surface.js` werkt per chunk en leidt de laag af uit de actuele voxels: tegels, kasseien, asfalt, fietspad, markering, bomen met LOD en **lantaarns** (lichtplassen bij nacht, dezelfde shader als Megatower Plaza). De gebieden per wereld staan in `js/realism/regions.js`. De instelling *Realistische laag* zet alles aan of uit. | `tools/check-realism19.mjs` |
| Greenisland | Grand Shopping Boulevard en het **stationsplein van Grand Central** (10 188 cellen; 0 in de stationshal) | idem |
| Megatower City | **Grand Boulevard** (noord en zuid, 1 651 + 2 531 cellen per tegel) en het **voorplein van de Galleria** (±4 900 cellen; 0 binnen in de galerij). Megatower Plaza houdt zijn eigen laag. | idem; hyperloop-browsertest met de laag aan |
| Bouwmodus × realistische laag | Een weggehaald of overbouwd blok verdwijnt ook uit de laag. Megatower Plaza markeert bewerkte cellen. Een fout bij dubbel verborgen blokken is opgelost. | `check-realism19` |
| Grand Mall | 6 lagen met 588 units. Er zijn supermarkten, kleding, elektronica, restaurants met keuken, een foodcourt, een bioscoopfoyer en twee zalen. | `tools/check-gi19-interiors.mjs` |
| Strandhotels | Lobby met receptie en lounge; kamers standaard, twin en suite, met badkamer. | idem |
| Bewonersoverzicht | Ook op Greenisland, met een tabel *Per wijk*: 12 000 bewoners in 16 wijken. | `check-realism19` |
| Bussen op bergwegen | In haarspeldbochten liggen twee tunnels boven elkaar. Nu worden ze allebei uitgeboord, en de bus kiest de tunnel van zijn eigen tracé (dezelfde regel als de generator). **215 → 116 waarschuwingen** op 200 164 punten. | `tools/diag-bus19.mjs` |
| Grand Central: tramuitgangen | Langs de oost- en westgevel ligt nu een trede. De stationsvloer lag tot 3 blokken boven de straat, waardoor je er alleen uit kon springen. Langste looproute van een tramperron naar buiten: **161 → 57 m** (gemiddeld 98 → 35 m). | `tools/check-gc19.mjs` (BFS over de echte blokken) |
| Grand Central: metro M2/M4/M5/M6/M7 | Vrijprofiel langs beide sporen: **0 blokkades**. Alle vijf lijnen stoppen in Munkbay-Centraal (in de metrohal). | `check-gc19` |
| Reisplanner + reistest | Nieuw: `js/greenplan.js`, een planner over de echte lijnen (trein, metro, tram, bus, lopen, overstappen). De knop *Reisplanner* werkt nu ook op Greenisland. Twee testreizen:<br>• West → Zuidwest: M6 → 200 m overstap in Centraal → M7, 26 min.<br>• West Munkbay → Haven: M2 → 50 m → M4, 26 min. | `check-gc19` |
| Hyperloop (Megatower) | De bestaande browsertest is opnieuw gedraaid met de 19.0-code: zelf instappen door de deur, zitten, 252 km/u, uitstappen, terugreis. Geen fouten. | `tests/browser/hyperloop17.cjs` (DISK=1) |
| LOD bewoners/voertuigen | Reizigers worden vanaf 70 m als één silhouet getekend (eerder 3–10 blokken per persoon), en verder dan 220 m niet. Voor dezelfde menigte daalt het aantal instanties van **470 naar 150**. De voertuig-LOD (interieur weg vanaf ±72 m, één vorm vanaf ±230 m) blijft en wordt gecontroleerd. | `tools/check-lod19.mjs` |
| Bouwmodus: gebogen onderdelen | **Ronde/ovale muur** in de selectie (Shift+K, knop ⭕) en **boog**: een kwartcirkel van ① naar ② met meelopende hoogte (Shift+L, knop ◜). Ongedaan maken werkt. Kopiëren, draaien, spiegelen en plakken bestonden al en worden mee getest. | `tools/check-build19.mjs`, `tests/browser/bouwmodus.cjs` |
| Carrières | Nieuwe bouwopdracht *Ronde uitkijktoren*: een ronde ruimte van ≥ 12 m², een deur, ≥ 8 blokken hoog en een ladder. Een vierkante toren telt niet. Beloning: 190 ViridCoin. Dat is spelgeld; er zijn geen echte betalingen. | `tools/check-carriere19.mjs` |
| Audio | Gemurmel van mensen nu ook in de Grand Mall, bij Munkbay Central, aan stations en haltes en in de strandhotels. In het buitengebied blijft het stil. | `tools/check-audio19.mjs` |
| Savegames | De Greenisland-generator gaat van 13 naar 14. Van elk bewerkt stuk op het hele eiland wordt eenmalig een back-up `@v13` gemaakt; niets wordt overschreven. | `tools/check-mig19.mjs` |
| Prestatietest op je toestel | Twee nieuwe scènes in de bestaande prestatietest: *Grand Boulevard (realistische laag)* overdag en 's nachts. | — |
| Versie | `version.json`, `APP_VERSION`, `?v=` en een versieregel in `sw.js` (de cachenaam blijft gelijk). Het menu toont "TERRANOVA 19.0". | — |

## Screenshots (20 standpunten)
De map is `docs/terranova-19/shots/`: in `voor/` staat de realistische laag **uit**, in `na/` staat ze **aan**.
Beide opnames zijn gemaakt met dezelfde 19.0-code, op hetzelfde standpunt en in dezelfde sessie.
Ze zijn dus geen vergelijking met de vorige versie: de nieuwe interieurs en tramtredes staan op beide.
Voor de boulevard is er ook een echte vergelijking met `main`: `docs/terranova-19/voor|na/01-boulevard.png`.

Alle 20 standpunten zijn vastgelegd, telkens met de laag uit (`voor/`) en aan (`na/`):

| Greenisland | Megatower City |
|---|---|
| 01 boulevard · 02 boulevard 's nachts · 03 GC-stationsplein · 04 GC-perron · 05 GC-tramstation · 06 GC-metrohal · 07 GC vanuit de lucht · 08 Grand Mall (lucht) · 09 baaihotels · 10 promenade/marina · 11 boulevard oost · 12 Munkbay vanuit de lucht · 13 bergweg R41 · 14 boulevard west | 15 Grand Boulevard · 16 boulevard zuid · 17 Galleria-voorplein · 18 Megatower Plaza · 19 Grand Central · 20 Megatower vanuit de lucht |

Wat je eerlijk moet weten over deze beelden:
- Ze zijn gemaakt met SwiftShader (0,3–3 fps). Bij 07, 08, 11, 12, 14 en 20, en bij de nacht-opname, was de laadwachtrij na 150 s nog niet leeg. Verre stukken kunnen dus ontbreken; dat is een beperking van de testomgeving, niet per se van het spel.
- De eerste volledige run liep vast doordat de browser na 6 standpunten te veel geheugen had (±660 MB). De rest is daarom per standpunt opnieuw gemaakt, elk in een eigen browser.
- Vanuit de lucht (07, 08, 12, 20) is het verschil tussen laag uit en aan klein. De laag zit op straatniveau. De nieuwe Grand Mall-interieurs zie je vanuit de lucht niet.
- Bij 02 (nacht) is het beeld met de laag aan donkerder. De lichtplassen van de lantaarns zijn op deze afstand en met deze software-rendering weinig zichtbaar. De lantaarns zelf worden wel gevonden (`check-realism19`).

## Wat nog openstaat
- **Prestatie op echte hardware**: dat kan ik niet meten, want hier is geen GPU. Meet het op je eigen toestel via *Prestatietest* in het menu:
  1. Doe de test met *Realistische laag* aan.
  2. Doe hem nog eens met de laag uit.
  3. Kopieer het resultaat.
- **Bussen**: er blijven 116 punten over. Die liggen meestal ≤ 3 blokken naast het wegdek, bij stations en kunstwerken (glas, beton, rails). Grote hoogteverschillen in de bergen zijn er niet meer.
- **Grand Central-hal**: de uitgangen en het stationsplein zijn verbeterd. De hal zelf (vloer, dak, winkels) is niet opnieuw ontworpen.
- **Megatower-toren**: de torengevel is niet gewijzigd; die kwam in 16.1 en 18.0.
- **LOD van gezinnen ver weg**: een gezin wordt boven 70 m één silhouet in plaats van drie.

## Tests
- `node tests/run-all.mjs`: **43 van 43 geslaagd** ("Alle controles geslaagd"). Daarbij horen de nieuwe 19.0-controles: realism19, gi19-interiors, gc19, mig19, lod19, build19, carriere19 en audio19.
- Browsertests met de 19.0-code (Chromium/SwiftShader, bestanden rechtstreeks van schijf):
  - `tests/browser/hyperloop17.cjs`: geslaagd.
  - `tests/browser/bouwmodus.cjs`: "alles goed: true", inclusief ronde muur, boog, kopiëren en plakken.
- `tools/check-gc19.mjs` is na de laatste wijziging opnieuw gedraaid: OK.
- Niet gemeten: de framerate op echte hardware (zie hierboven).
