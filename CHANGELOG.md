# Changelog

## TERRANOVA 19.0 — ONTWIKKELVERSIE · 2026-12-07a — branch `terranova-19` (ronde 1)
- Herbruikbare realistische laag per chunk (`js/realism/surface.js`), eerst op de Grand Shopping Boulevard (Munkbay):
  tegels, kasseien, asfalt, fietspad, markering, bomen met LOD; bouwmodus-veilig (weggehaalde blokken verdwijnen ook
  uit de laag). Megatower Plaza herkent bewerkte cellen.
- Grand Mall: supermarkt, kleding, elektronica, restaurants met keuken, foodcourt, bioscoopfoyer en twee zalen.
  Strandhotels: lobby en kamertypes standaard/twin/suite met badkamer.
- Bewonersoverzicht ook op Greenisland, met tabel per wijk.
- Bergwegen: gestapelde tunnels worden allebei uitgeboord (buswaarschuwingen 215 → 152).
- Greenisland-generator 13 → 14 met back-up `@v13` van bewerkte tegels (niets overschreven).
- Tests: `check-realism19`, `check-gi19-interiors`, `check-mig19`. Open taken: zie `docs/terranova-19.md`.

### Ronde 2
- Realistische laag ook op het stationsplein van Munkbay Grand Central en in Megatower City (Grand Boulevard,
  Galleria-voorplein); lantaarns uit de voxels geven lichtplassen bij nacht.
- Grand Central: tredes langs de oost- en westgevel (langste looproute van een tramperron naar buiten 161 → 57 m);
  metro M2/M4–M7 gecontroleerd (0 blokkades); reisplanner over de echte lijnen (`js/greenplan.js`), ook in het spel.
- Bussen: gestapelde bergtunnels, buswaarschuwingen 215 → 116.
- LOD: reizigers vanaf 70 m als silhouet (470 → 150 instanties voor dezelfde menigte).
- Bouwmodus: ronde/ovale muur (Shift+K) en boog (Shift+L); carrière: bouwopdracht *Ronde uitkijktoren* (ViridCoin).
- Geluid: gemurmel op drukke plekken van Greenisland. Prestatietest: scènes Grand Boulevard (overdag/nacht).
- Tests: `check-gc19`, `check-lod19`, `check-build19`, `check-carriere19`, `check-audio19`; browsertests kunnen zonder
  aparte server (`DISK=1`).

## TERRANOVA 18.0 (ontwikkelversie) · 2026-12-03 — branch `terranova-18` (ronde 1: stap 1–3)
- Hybride renderer (`js/realism/`): realistische geometrie met een PBR-achtig materiaal dat het licht, de schaduw,
  de mist en het weer van de voxelwereld deelt; vervangen voxels worden alleen tijdens het meshen verborgen
  (wereldgegevens, savegames, botsing en bouwmodus ongewijzigd). Instelling *Realistische laag* (aan/uit).
- Megatower Plaza als eerste realistische referentiegebied: natuursteen, oprit, plantenbakken, 255 bomen,
  78 lantaarns met lichtplassen, 31 banken, fontein.
- Tests: `tools/check-plaza18.mjs` (in run-all), `tests/browser/plaza18.cjs`, bench-scènes `p18-*`.
- Kost merkbaar rekenwerk (SwiftShader A/B ± 1,5× frametijd); geen meting op echte hardware. Zie `docs/terranova-18.md`.

## TERRANOVA 17.0 (ontwikkelversie) · 2026-12-01b — branch `terranova-17` (ronde 4)

### Nieuw
- 🚄 Terranova Express: nieuw referentietreinmodel met gebogen bak en neus, omlopende voorruit, cabine en drie detailniveaus (dienst TX in de Alpen).
- 🏔 Alpen: 8 bergmeren, rotsblokken en puinhellingen.
- 🪑 Echte steden: banken, vuilnisbakken en lantaarns langs voetpaden.

### Niet gedaan
- Een meting op een echte GPU of telefoon (kan alleen op een echt toestel, met de prestatietest in het spel).

## TERRANOVA 17.0 (ontwikkelversie) · 2026-12-01 — branch `terranova-17` (ronde 3)

### Nieuw
- 🚆 Zelfgebouwd spoor in de bouwwereld wordt door treinen gebruikt, met een controle op het vrijprofiel.
- 🧳 Wandelaars met rolkoffers; figuren die omkijken en ademen; restaurantklanten die eten, obers met een dienblad.
- 🏞 Rivierpromenade met banken, lantaarns en terrassen; wijknamen op de kaart van Megatower City.
- 🗺 Wereldkaarten in het hoofdmenu, plus "Verder spelen".

### Niet gedaan
- Alpen en OSM-steden, het nieuwe treinmodel, en een meting op een echte GPU of telefoon.

## TERRANOVA 17.0 (ontwikkelversie) · 2026-11-30a — branch `terranova-17` (ronde 2)

### Nieuw
- 🚉 Perrons met wagenpositieborden en informatiezuilen; tram −1 en metro −2 met verlichte wanden, schermen en lijnkleuren.
- 🍽 Personeel en klanten in de restaurants, cafés en op het terras van Grand Central (drukte volgt het uur).
- 🌙 Grand Central 's avonds warm verlicht (hal, perronkap, ingang, onderdoorgang, hyperloopterminals).
- 🏙 Megatower: kroon met dichtere vinnen en lichtbanden, glazen uitkijkrand op het observatieplatform.
- 🔊 Gemurmel in station en horeca, zoem in de hyperloop, omroepgong, deurwaarschuwing, vliegtuigen bij de luchthaven.
- 👷 Carrières piloot, vrachtwagenchauffeur en scheepskapitein met eigen brevet en uitdaging.
- 👥 Multiplayer: bouwer of kijker (bouwwachtwoord), voertuigen van andere spelers, vanzelf opnieuw verbinden.
- 🛣 Zelfgebouwde wegen in de bouwwereld worden door het verkeer gebruikt (rijstroken, kruispunten, hellingen, melding).
- 👪 Bewoners met gezinnen, collega's die samen lunchen, stationsmedewerkers.
- 🚗 Remlichten en richtingaanwijzers; voertuigen ver weg als eenvoudige vorm (derde LOD-niveau).
- 🌲 Wildernis met dorpen, grindwegen, bruggen en uitkijktorens.

## TERRANOVA 17.0 (ontwikkelversie) · 2026-11-29b — branch `terranova-17`

Eerste ronde van de 17.0-opdracht: hyperloop, grafische engine, stationshal. Grote delen van de opdracht zijn nog niet
gebouwd; zie [`docs/terranova-17.md`](docs/terranova-17.md) voor wat er is, wat gedeeltelijk is en wat ontbreekt.

### Nieuw
- 🚄 Hyperloop: holle capsule met echte schuifdeuren, stoelen, ramen en schermen; normaal instappen, plaats nemen, meerijden
  (lopen in de capsule, vier camera's met V, rit-HUD, omroep) en uitstappen; knop ✋ als alternatief op de telefoon.
- 🎨 Grafische engine: microfacet-glans en omgevingsweerspiegeling per materiaal, glas van verre torens weerspiegelt,
  zachtere schaduwen; nabewerking (ambient occlusion, gloed, kleurcorrectie) voor Ultra en het nieuwe profiel Cinematic.
- 🚉 Stationshal Grand Central: diagriddak, galerijen met premium winkels en restaurants met terras, trappen, roltrappen
  en panoramische liften, stationsklok, fonteinen, binnenbomen.
- 🚆 Vier treinlijnen met eigen perronsporen: hogesnelheidstrein, Intercity, Sprinter, regionale trein.
- 🛍 In een winkel: hoeveel bewoners er nu winkelen en vandaag kwamen.
- 💾 Generator Megatower City versie 8; bewerkte stukken op versie 6 of 7 kunnen met back-up vernieuwd worden.

### Opgelost
- Je kon niet normaal in de hyperloop stappen (gesloten doos, deuren naast de schermopeningen, capsule scheef in de buis).
- Automatisch opstappen haalde een volle trede niet (trappen van blokken zonder zelf te springen).
- Bank boven de bovenste trede van de luchthaventerminal; seinpalen van 16.2 tekenden zwart.

## TERRANOVA 16.2 (ontwikkelversie) · 2026-11-29a — branch `terranova-16.2`

Open punten uit 16.1. Details en grenzen: [`docs/terranova-16.2.md`](docs/terranova-16.2.md).

### Nieuw
- 🚆 Twee treinlijnen door Grand Central: Intercity (sporen 1–6 / 12–17) en Sprinter (7–11 / 18–22), met een vast
  spoor per vertrek op het bord, de OV-kaart en in de planner.
- 🚦 Uitrijsein op elk perronspoor (22 trein, 10 tram, 6 metro): groen pas als de wisselstraat vrij is.
- 🛍 Alle 596 winkels hebben een unieke, vaste naam; bewoners gaan winkelen en eten in de winkels met een naam.
- 🏬 De Galleria van ver als schil; de verdiepingen worden pas opgebouwd als je in de buurt komt.

### Opgelost
- Winkelnamen hingen af van de laadvolgorde van de tegels.
- Telefoon rechtop: plaatsnaam en laadmelding vielen over de knoppenrij.

## TERRANOVA 16.1 (ontwikkelversie) · 2026-11-27a — branch `terranova-16.1`

Megatower City: Ultimate Metropolis Revolution. Details, metingen en grenzen: [`docs/terranova-megatower-revolution.md`](docs/terranova-megatower-revolution.md).

### Nieuw
- 🏙 **The Megatower** (nog altijd exact 1.000 m): gelede vliesgevel met pijlers en twee glassoorten, ribben met
  ledlijnen, lichtbanden bij elke sectie-overgang, negen sky gardens, portaal en glazen luifel bij de hoofdingang,
  verlichte kroon; 's nachts een lichtgolf en kamerverlichting die het uur volgt; eigen gevel van ver.
- 🚉 **Megatower Grand Central**: 22 perronsporen (11 eilandperrons), stationshal (+1) met 38 winkels en horecazaken,
  tramstation (-1, 10 sporen), metrostation (-2, 6 sporen), hyperloopterminal; treindienstleiding met vrije
  spoortoewijzing en vergrendelde wisselstraten.
- 🚊 **Tram T5** (onder Grand Central door), 🚇 **metro M2** (noord–zuid, 8 stations), 🚄 **hyperloop** Grand
  Central – Luchthaven (fictief toekomstconcept, 3,7 km, ± 92 s); alles in de reisplanner en op de vertrekborden.
- 🛍 **Megatower Galleria**: vijf winkelverdiepingen rond een atrium, 360 ingerichte winkels en horecazaken,
  foodcourt, panoramagalerij, logistieke kelder. **Grand Boulevard**: 1,66 km winkelstraat met 227 winkels.
- 🌳 Hoogtemix en pocketparken in het centrum, een culturele wijk en een uitgaanswijk.
- 💾 Bewerkte stukken blijven zoals ze waren; vernieuwen kan op vraag, met back-up (pauzemenu → Wereld).

### Opgelost
- Reizigers: een bewoner wiens reis geen looppad vond, werd meteen opnieuw gekozen en verdrong zo de hele reizen;
  nu 10 minuten (speltijd) wachttijd (gevonden met de regressietest `reizigers-auto`).

## TERRANOVA 16.0 (ontwikkelversie) · 2026-11-25b — branch `terranova-16`

Tweede ronde: de fasen die eerst ontbraken, elk als eerste geteste versie. Details en grenzen: [`docs/terranova-16.md`](docs/terranova-16.md).

### Nieuw
- 🌲 **Wildernis**: nieuwe wereld van 8 × 8 km met zaadgetal, 12 biomen, rivieren, bergen, grotten en ertsen.
- 🏗 **Lege bouwwereld** en **wereldbouwer** in de bouwmodus: weg (N), spoor (G), voetpad (J), vlak maken (Shift+F),
  heuvel (Shift+U), beplanten (Shift+I).
- 👪 **Bewoners** met beroep, woning, werk en dagritme in Megatower City; de reizigers op straat zijn bewoners.
- 🚦 **Treinbeveiliging** voor zelf bestuurde metro's, treinen en trams: blokseinen, remcurve, ATB, STS,
  waakinrichting (B).
- 🔊 **Geluid**: mixer per categorie, voetstappen per ondergrond, donder met bliksem, vogels en krekels, gong aan de
  halte, demping bij sneeuw en onder water, piepende banden, motor met versnellingen.
- ♿ **Interface**: pauzemenu in tabbladen, tabblad Toegankelijkheid (tekstgrootte, grote knoppen, hoog contrast,
  minder beweging, kleurfilters, geluiden als tekst).
- 🧭 Reisplanner over het geladen OV-net voor werelden zonder eigen planner.
- 🛍 **Winkel** (ViridCoin): bouwhelm, OV-pet, hoge hoed. 🚕 Nieuwe carrière **taxichauffeur**; bouwopdrachten weg
  en spoorlijn; ATB-ingrepen en STS tellen mee in de score.

### Opgelost
- Waakinrichting ging nooit af doordat schermknoppen `undefined` gaven.
- Bewoners: verkeerd reisdoel door een te kleine cache.
- Wereldbouwer: stoepen, lantaarns en kartelige randen bij een helling.

## TERRANOVA 16.0 (ontwikkelversie) · 2026-11-25a

Volledig rapport met tests, metingen en wat niet gebouwd is: [`docs/terranova-16.md`](docs/terranova-16.md).

### Nieuw
- Grafische profielen **Batterijbesparing** (30 FPS-grens) en **Adaptief**; automatische kwaliteit stuurt nu op
  gemeten frametijden naar 60 of een stabiele 30 FPS.
- Prestatietest (📊) meet het ritme van de browser zonder tekenen en de verdeling over vsync-stappen (onderzoek naar
  "30 FPS" op telefoons).
- 🧠 Geheugendiagnose in het pauzemenu.
- Weer: sneeuw blijft liggen en smelt, mist, harde wind; grip van de weg voor auto's en bussen, voorzichtiger verkeer.
- Live OV-kaart: **echt gemeten vertraging** per rit (of "nog niet beschikbaar").
- Reisplanner: voorkeuren (snelste, minste overstappen, minst wandelen, toegankelijk) en andere verbindingen.
- Carrière: ViridCoin in alle werelden, rijbewijzen met examen, loon per dienst, betaalde bouwopdrachten,
  dagelijkse uitdagingen, statistieken.
- 👥 **Samen spelen (proef)**: optionele eigen server (`server/`, Docker Compose) met validatie, rate limiting en
  opslag; de game blijft volledig offline werken.

### Verbeterd
- Ongedaan maken in de bouwmodus gebruikt veel minder geheugen (compacte opslag, totale grens).

### Opgelost
- Het scherm "Samen spelen" gebruikte dezelfde knop-id als de reisplanner (sluitknop werkte niet).

### Compatibiliteit
- Opslagsleutels (`blokstad`, `BLOKSTAD1`, `blokstad-*`, `terranova-*`), wereld-ID's en bestandsformaat ongewijzigd;
  carrière, portemonnee, instellingen en favorieten van 15 blijven (getest).

## TERRANOVA 15.0 (ontwikkelversie) · 2026-11-24a
Zie [`docs/terranova-15.md`](docs/terranova-15.md).
