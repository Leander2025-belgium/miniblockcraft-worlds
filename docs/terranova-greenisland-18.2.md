# TERRANOVA 18.2 — Greenisland Ultimate City Rebuild (Munkbay megastad)

Branch `terranova-18-2-megacity`, basis `main` c6beaaf (na 18.1 en 18.2-OV). Alles is een **voorstel** (`canon: false`).
Generatorversie Greenisland 12 → 13; bewerkte stukken blijven ongewijzigd (zie Savegames).

## 1. De vreemde spitse objecten — exacte oorzaak

Wat je in de verte zag, waren **geen gebouwen**, maar het gladde verre landschap (`js/lod.js`, `buildSmooth`) dat over
brede gebouwen omhoog getrokken werd.

- Greenisland gebruikt voor verre tegels een glad oppervlak (`smoothLod`). Gebouwen werden daarin afgekapt op
  "grond + 4 m".
- De "grond" werd geschat in `computeLod` (`js/osm.js`) als het **20e percentiel van de bovenste blokken** per vak van 8 × 8 m,
  met daarna het minimum over 5 × 5 vakken (40 m).
- Onder een toren of gebouw breder dan ± 40 m is dat 20e percentiel het **dak zelf**. Het gladde oppervlak werd daar dus
  20–70 m omhoog getrokken, met schuine flanken naar de straten ernaast: een spitse "tent" of "kegel".
- Niets te maken met chunkgrenzen, schaal of schaduwen; gebouwgeneratie en meshing van de echte tegels waren correct.

**Oplossing**
- `generateTile` geeft nu per kolom het echte maaiveld mee (`gnd`).
- `computeLod` gebruikt dat als grond en markeert vakken met een gebouw. De dakhoogte is die van minstens 30 % van het vak,
  zodat losse antennes niet meetellen en boomkruinen geen gebouw worden.
- `buildSmooth` laat het oppervlak de grond volgen en tekent gebouwen als **rechte blokken met gevel-shading**.
  Wolkenkrabbers blijven dus staan (hoogste 265 m boven de grond in de steekproef).

**Regressietest** `tools/check-lod-spikes.mjs`
- Bouwt 54 verre tegels rond de benchmarkpositie met de echte code (`generateTile → computeLod → FarView.buildSmooth`).
- Zoekt schuine driehoeken die meer dan 12 m hoog reiken.

| | Schuine driehoeken > 12 m |
|---|---|
| Oud (`--oud`) | 215 |
| Nieuw | 0 |

## 2. Lege grasvelden — stadsdichtheid

Gemeten met `tools/check-gi182-city.mjs` (steekproef om de 6 m):

| Centrum (r 1,3 km) | Vóór | Na |
|---|---|---|
| Gebouw | 37 % | 56 % |
| Erf (grond binnen de kavel, naast het gebouw) | 29 % gras | 11 %, nu verhard binnenhof |
| Straat | 23 % | 23 % |
| Park | 4 % | 4 % (blijft) |

**Oorzaak**
- Bouwblokken van 120 m kregen twee rijen gebouwen van 12–20 m diep.
- Het midden van elk blok (± 30–50 m) bleef gras. Vanuit de lucht waren dat de grote grasvelden.

**Wijziging**
- In de dichte binnenstad loopt elk gebouw door tot een binnenhof van ± 8 m. Achter het hoofdvolume komt een **plint van
  2–3 lagen** met een plat dak of groen dak (per gebouw) en dakinstallaties.
- Past de verdiepte kavel niet (spoor, nationale weg, helling), dan wordt het gebouw zonder plint gebouwd.
- Resterende binnenhoven in de binnenstad zijn verhard (natuursteen met banden), met bomen en banken.
- Echte parken, Central Park en de kavels die door spoor of weg vrij blijven (± 5 %), zijn behouden.

## 3. Architectuur

**Nieuwe vormen**
- Afgeronde hoeken.
- Tweelingtorens op een sokkel.
- Bruidstaart: drie terugsprongen.
- Schuin afgesneden top.

Deze vormen zijn toegevoegd aan wolkenkrabbers, kantoren, hotels en woontorens.

**Nieuwe families**
- Warenhuis.
- Historisch stadspaleis (mansarde- of koperen dak).
- Luxe appartementen (afgerond, terrassen).

Er zijn nu 30 families. In het centrum staan 25 verschillende families in de steekproef (er wordt geëist ≥ 12).

**Hoogtemix**
- Rond het hart van het zakencentrum vooral torens.
- Daarbuiten meer kantoren, stadspaleizen en luxe appartementen, als overgang naar de lagere wijken.

## 4. Grand Central

De indeling uit 18.1/18.2-OV blijft ongewijzigd:

| Niveau | Inhoud | Operationeel |
|---|---|---|
| +1 | 30 treinsporen | alle 30 met diensten |
| 0 | 10 tramsporen | T16–T20, elk op een eigen perronpaar |
| 0 | 15 busperrons | 53 lijnen |
| −1 | 10 metrosporen | M2, M4, M5, M6, M7 |

Zie `docs/terranova-greenisland-revolution.md` en `docs/terranova-18-2-ov-grand-central.md`.
In deze ronde is er **niets nieuws aan het station gebouwd**.

## 5. Munkbay Grand Mall (was Mega Mall)

- 240 × 130 m en **6 verdiepingen** (was 4).
- **588 winkelunits**, elk met kassa en schappen. Er zijn 36.000+ schapblokken.
- Glazen atrium met roltrappen.
- **Bioscoop** op de voorlaatste verdieping: doek en oplopende stoelrijen.
- Foodcourt op de bovenste verdieping.
- **Dakterras** met glazen borstwering, plantenbakken, banken en bomen; bereikbaar via de trap.

## 6. Grand Shopping Boulevard

- De Stationsboulevard tussen x 129 240 en 131 160 verbindt de noordkant van Grand Central met de Grand Mall.
- De kavels aan de boulevard zijn warenhuizen, winkelpanden, stadspaleizen, hotels en luxe appartementen.
- Elk gebouw heeft een **terras van 6 m**, met in totaal 1 242 tafels, parasols en stoelen.
- Langs de stoep staan plantenbakken, en om de 96 m een **fontein**.
- De tramlijnen en fietspaden van de laan zijn ongewijzigd.

## 7. Luxury Beach City

Nieuwe hotels, alle met een **dakzwembad** met tegelrand en ligstoelen:

| Hotel | Verdiepingen |
|---|---|
| Munkbay Beach Resort | 7 |
| Boetiekhotel Zeezicht | 6 |
| Strandtoren Residences | 32 |

**Totaal: 8 hotels**, alle met kamers en bedden (bijvoorbeeld 2 945 bedden in de Strandtoren).
De promenade (palmen, lantaarns), de jachthaven met steigers en boten, en de stranden uit 18.1 blijven.

## 8. Living Munkbay

- Het bewonerssysteem met dagritme (`js/society.js`, uit 16.0) draait nu ook in Greenisland.
- Er zijn **12 000 bewoners**. Elk heeft een woning, werk, winkel en vrije tijd op echte kavels van Munkbay:
  - 27 925 woningen;
  - 1 733 kantoren;
  - 6 340 winkels;
  - 182 hotels;
  - campus, industrie, ziekenhuis, luchthaven, Grand Central en het strand.
- De reizigers die rond de speler verschijnen, zijn bewoners die op dat moment echt een rit hebben (met de OV-planner).
- Drukte volgt het uur: om 17 u is het 3× het daggemiddelde, om 3 u 0,15×.
- Op afstand wordt alleen gerekend, niet getekend. Het aantal getekende reizigers blijft begrensd zoals voorheen.

## 9. Renderresolutie (de 50 % op de MacBook)

**Oorzaak**
- De adaptieve kwaliteit mikt eerst op 60 FPS. Bij 40 FPS daalt ze elke 1,5 s een trede, tot de laagste (50 %).
- Een lagere resolutie helpt alleen als de grafische kaart de rem is. Met 2 083 tekenopdrachten is dat waarschijnlijk de
  processor.
- De regelaar mat dat niet en bleef op 50 % staan.

**Wijziging** (`js/adaptive.js`)
- Na een reeks stappen die alleen de resolutie verlagen (minstens 15 % lager), vergelijkt de regelaar de mediaan van de
  frametijd.
- Is de winst kleiner dan 7 %, dan zet hij de resolutie terug en wordt die de ondergrens. Daarna kiest hij alleen nog
  treden die iets anders verlagen.
- Getest met nagebootste toestellen in `tools/check-adaptive.mjs`:
  - processor-gebonden toestel: blijft op 100 % (was 50 %);
  - toestellen die door de grafische kaart beperkt zijn: gedragen zich zoals vroeger.
- **Niet gemeten op echte hardware.** Graag op de MacBook controleren: FPS-meter (F3), regel "resolutie …".

## 10. Prestaties

Gemeten met `tools/shots-gir.cjs`: headless Chromium met **SwiftShader**, profiel Laag (kijkafstand 96, verre gebouwen 800 m),
na 150 s laden. Vóór = `main` (c6beaaf), na = deze branch. **De FPS hieronder is software-rendering en zegt niets over
echte hardware**; op 4 van de 5 standpunten was de 3D-wachtrij nog niet leeg, dus de aantallen zijn een momentopname.

| Standpunt | Tekenopdrachten vóór → na | Driehoeken vóór → na |
|---|---|---|
| 01 benchmark (x 132100, z 26907, 110 m, west) | 425 → 550 | 668k → 809k |
| 02 boulevard (straatniveau) | 460 → 393 | 1134k → 801k |
| 03 Grand Mall | 404 → 389 | 1277k → 891k |
| 04 strandhotels | 957 → 939 | 644k → 631k |
| 05 centrum vanuit de lucht | 432 → 650 | 1232k → 1069k |

- JS-geheugen (na het laden van alle standpunten): 225 MB → 304 MB (meer gebouwen, bewoners, plannen in de cache).
- Op de benchmarkpositie zijn er meer tekenopdrachten (+29 %) en driehoeken (+21 %): de skyline is nu echt getekend,
  waar vroeger een vlak met tenten stond. Op straatniveau zijn er minder driehoeken (de plinten verbergen binnenkanten).
- Laadtijd, FPS en geheugen op de MacBook moeten **nog op echte hardware gemeten** worden (FPS-meter F3 en de
  GPU-benchmark in het menu). De wijziging aan de adaptieve resolutie (§9) zou daar het meeste verschil moeten maken.
- Niet gedaan in deze ronde: samenvoegen van verre daken, instancing van straatmeubilair, interieurs pas laden bij
  binnengaan.

Schermafdrukken vóór/na op exact dezelfde standpunten: `docs/terranova-greenisland-18-2/voor/` en `…/na/`.

## 11. Tests

`node tests/run-all.mjs` op de eindcode: **35 van 35 controles geslaagd** (exit 0). Daarin onder meer:

| Controle | Resultaat |
|---|---|
| `tools/check-lod-spikes.mjs` (nieuw) | 0 spitse driehoeken (oud 215), hoogste toren 265 m blijft |
| `tools/check-gi182-city.mjs` (nieuw) | centrum 56 % bebouwd, 25 families; mall 6 lagen, 588 kassa's, bioscoop, dakterras; boulevard 1 242 terrastafels en fonteinen; 3 dakzwembaden; bewoners: spits 3,0 tegen nacht 0,15 |
| `tools/check-adaptive.mjs` | processor-gebonden toestel blijft op 100 % resolutie; bestaande scenario's ongewijzigd |
| `tools/check-green.mjs` | geslaagd: spoor, gebouwen, wegen, naden; weg × spoor 72 kruisingen, 0 fouten |
| `tools/check-gc181.mjs` | 30 treinsporen, 53 bussen, 5 metro- en 5 tramlijnen vanaf Grand Central |
| `tools/check-gi181-city.mjs` | 8 hotels met bedden, mall ingericht, promenade, palmen, jachthaven |
| tunnels, remises, savegames, Megatower, andere werelden | geslaagd |

Gevraagde tests uit fase 12:

| Test | Waar gecontroleerd |
|---|---|
| 1 (spitsen) | check-lod-spikes |
| 2–3 (dichtheid, variatie) | check-gi182-city |
| 5–10 (OV) | check-gc181 en check-green |
| 12–16 (winkels, mall, hotels, promenade, palmen) | check-gi181/182-city |
| 17 (geen zwevende gebouwen of gaten) | check-green, naden |
| 18 (oude savegames) | savegametests in de testreeks |
| 19 (geen JS-fouten) | 0 paginafouten in de schermafdrukruns |
| 20 (metingen) | §10 |

Tests 4 en 11 (stationshal, liften en trappen) zijn **niet opnieuw in de browser gedaan**; het station is in deze ronde niet
gewijzigd.

## 12. Savegames

- Bewerkte stukken (`greenisland-edit-…`) staan los van de generatorversie en worden **nooit overschreven**.
- Van elk bewerkt stuk in Munkbay (x 122–139 km, z 19–36 km) van vóór versie 13 wordt eenmalig een herstelbare kopie
  `…@v12` gemaakt, zoals in 18.1 met `@v11`.
- Wereld-ID, spelerpositie, carrières en instellingen veranderen niet.

## 13. Bekende problemen en onafgewerkt (eerlijk)

**Graphics (fase 7)**
- Er zijn geen nieuwe shaders, reflecties of materialen voor glas, asfalt of water in Greenisland.
- De hybride renderer van 18.0 wordt in Greenisland niet gebruikt. Het verschil komt van geometrie: skyline, dichtheid en
  vormen.

**Verre LOD**
- Gebouwen in de verte zijn blokken van 8 m met de kleur van het dak.
- Een verre tegel heeft daardoor ± 60 % meer driehoeken dan het gladde oppervlak (68k tegen 41k voor 54 tegels).

**Stad en straat**
- Ongeveer 5 % van het centrum blijft onbebouwd (kavels te dicht bij spoor of nationale weg). Daar staat gras.
- Straatniveau: zebrapaden, aparte fietspaden buiten de lanen en nieuwe reclamepanelen zijn er niet bij gekomen. Wat er
  al was (verkeerslichten, bomen, banken, bushokjes, reclamezuilen, fietspaden in de lanen) blijft.

**Interieurs**
- De plinten krijgen dezelfde inrichting als het gebouw zelf (bv. woningen); ze zijn niet apart als winkels ingericht.
- Restaurants op de boulevard hebben een terras, maar binnen een winkelinrichting.

**Overig**
- Het scherm "Bewoners" (lijst wie waar is) blijft alleen in Megatower City. In Greenisland werken de bewoners via de
  reizigers.
- Strand en zee: geen nieuwe golven of zandmaterialen.
- De nieuwe strandhotels staan niet in beeld op standpunt 04 (ze liggen ten zuiden en ten noorden ervan).
- Grand Central: niets nieuws gebouwd (zie §4). De stationshal en de liften uit 18.1 zijn ongewijzigd.
- Alle beelden en FPS-cijfers komen uit **SwiftShader (software-rendering)** en zeggen niets over echte hardware.
