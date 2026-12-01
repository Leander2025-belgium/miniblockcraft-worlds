# TERRANOVA 17.0 — ontwikkelversie

Branch `terranova-17`, gebouwd op 16.2 (main `adcad3e`). Versie `2026-11-30a` (ronde 2).

**Status: TERRANOVA 17.0 — ONTWIKKELVERSIE.** De opdracht beschrijft 20 fasen.

- **Ronde 1:** stap A (hyperloop) en stap B (grafische engine), plus een eerste deel van stap C (Grand Central en
  winkels).
- **Ronde 2:** de punten uit de lijst "niet gebouwd": perrons, tram en metro, personeel en klanten, verlicht station,
  Megatower-kroon, geluid, carrières, multiplayer, zelfgebouwde wegen, bewonersrelaties, voertuigen en wildernis. Elk
  punt is gebouwd voor zover het realistisch kon, en getest.

Nog niet gebouwd: nieuwe stadsdelen (fase 6), de nieuwe interface (fase 15) en het grootste deel van het prestatiewerk
(fase 16). Hieronder staat per punt wat er is, wat gedeeltelijk is en wat
ontbreekt. Er is geen enkele claim over echte GPU- of telefoonprestaties: alles is gemeten in een browser zonder grafische
kaart (SwiftShader).

## 1. Wat gebouwd is

### Stap A — hyperloop: normaal instappen (fase 5)

**Oorzaak van het probleem.** De capsule was een gesloten doos zonder botsingen; de deuren waren losse platen vóór die doos.
Je zag dus nooit een opening en liep door de wanden heen. Bovendien:
- stond de capsule 0,5 m naast het midden van de buis, en zaten zijn deuren niet voor de openingen in de perronschermen
  (die liggen op dok + 3..4, de deuren stonden op dok ± 3,5);
- haalde het automatisch opstappen een volle trede van 1 m niet (het sprongetje van 7,2 m/s kwam ± 0,8 m hoog). Wie de
  trap naar de terminal op liep zonder zelf te springen, bleef op de eerste trede staan;
- stond er op de luchthaventerminal een bank boven de bovenste trede van de trap.

**Nieuw (js/hyperloop.js, js/game.js):**
- holle capsule: carrosserie in stukken tussen de deuropeningen, ramen, 18 stoelen met gangpad, plafondlicht, leuningen,
  informatieschermen aan beide kopwanden (bestemming, snelheid, voortgang), koplampen en sluitlichten;
- vier schuifdeuren die écht een opening vrijgeven; wanden, kopse kanten met neus en stoelen botsen
  (`game.collides` → `hyper.hits`); de deuropening is alleen vrij met open deuren;
- capsule in het midden van de buis, deuren precies voor de schermopeningen (A en B);
- E of de ✋-knop: **Instappen in de hyperloop** (op het perron, rustig door de dichtstbijzijnde deur naar binnen, ook
  als alternatief op de telefoon), **Plaats nemen**, **Opstaan**, **Uitstappen** (bij een deur);
- tijdens de rit: lopen in de capsule (botsingen met wanden en stoelen, deuren dicht), vier camera's met V
  (passagier, raam, binnenaanzicht, buiten), rit-HUD met snelheid, aankomsttijd en voortgangsbalk, omroep bij vertrek,
  bij het naderen en bij aankomst;
- veiligheid: wie in de buis of in een deuropening staat, houdt de capsule tegen; sluit een deur terwijl je in de opening
  staat, dan word je naar de dichtstbijzijnde kant geduwd (nooit vast in een wand);
- echt één blok opstappen (alle trappen van blokken in alle werelden), met vloeiende camera.

**Test (tests/browser/hyperloop17.cjs).** De speler begint op straat buiten de terminal. Hij loopt met de gewone besturing
(W ingedrukt, kijkrichting naar het volgende punt, echte botsingen) de trap op naar het perron. Met dichte deuren raakt hij
de capsule niet binnen. Daarna wacht hij op de capsule met open deuren, loopt door de deuropening naar binnen en neemt
plaats met E. Hij rijdt mee naar de luchthaven, staat op, stapt door de deur uit en loopt de trap af naar de luchthaven.
De terugreis maakt hij met de instapknop. De speler wordt nergens verplaatst. Alleen tijdens het stilstaand wachten op het
perron zet de test de klok vooruit.

Uitslag: geslaagd. Heen 252 km/u top, 0 stappen buiten de capsule, 4 camera's gebruikt. Bij de luchthaven stapt hij uit
en loopt de trap af (HUD "Luchthaven"). De terugreis tot op het perron van Grand Central is ook geslaagd.

### Stap B — grafische engine (fasen 1 en 2, gedeeltelijk)

- **Wereldshader (js/game.js):** nieuw grafisch niveau `fx` per beeldkwaliteit (Snel 0 · Normaal 1 · Scherp/Ultra 2 ·
  Cinematic 3). Vanaf Normaal: microfacet-glans (GGX met Schlick-Fresnel) per materiaalklasse uit js/materials.js
  (metaal kleurt zijn weerspiegeling, gepolijste steen glanst scherp, beton breed en zwak), en een omgeving die glas en
  metaal weerspiegelen: lucht, zon en een stadssilhouet aan de horizon met 's avonds brandende ramen (in plaats van een
  reflectieprobe). Vanaf Scherp: reliëf uit de textuur ook in de normaal (voegen en stenen in glans en natte plekken) en
  een zachtere schaduwrand (16 monsters op een gedraaide schijf).
- **Verre gebouwen (js/lod.js):** zonzijde lichter, schaduwzijde koeler, en het glas van verre torens weerspiegelt lucht,
  zon en stad met Fresnel. Eerst was dit volledig onbelicht.
- **Nabewerking (js/post.js), alleen Ultra en Cinematic:** ambient occlusion uit de diepte (12 monsters, met
  afstandscontrole), gloed rond felle lichtpunten (Cinematic), lichte kleurcorrectie en vignet. De lichtere profielen
  tekenen nog rechtstreeks naar het scherm: daar zijn er geen extra kosten.
- **Profiel Cinematic** (instellingen → grafisch profiel): beeldkwaliteit Cinematic, schaduwkaart 4096, zicht 384 m.
  Batterijbesparing, Laag, Gemiddeld, Hoog, Ultra en Adaptief bestonden al en blijven.
- **Grenzen:** geen nieuwe texturen of normal maps (het reliëf komt uit de bestaande textuur), geen echte
  reflectieprobes of screen-space reflections, geen nieuwe weer- of nachteffecten (fase 2: alleen het glas
  's avonds en het licht van verre gebouwen veranderen). De voertuigen gebruiken nog hun onbelichte materialen.
  Multisampling in de nabewerking gaf in SwiftShader een zwart beeld en staat uit.
- **Test (tests/browser/graphics17.cjs):** vaste camera's (plaza naar de toren, stationshal, galerij, avond) per
  kwaliteitsniveau, met schermafdruk en frametijd. Gecontroleerd: het juiste niveau per kwaliteit, nabewerking alleen bij
  Ultra en Cinematic, geen shaderfouten.

### Stap C — Grand Central (fase 4, deel 1) en winkelgedrag (fase 7, deel)

- **Stationshal (js/grandcentral.js):** glazen tongewelf met een stalen diagrid (ruiten van 8 m) en zware gebogen spanten
  om de 32 m. Galerijen langs beide lange wanden op +6 m: west een premium winkelgalerij (17 winkels: juwelier, mode,
  parfum, schoenen, warenhuis, elektronica, …), oost 17 zaken waarvan 7 restaurants, met een terras van tafels en stoelen
  aan de rand, uitzicht over de hal. Er zijn trappen, roltrappen en panoramische glazen liften naar de galerijen, en een
  glazen balustrade met leuning. Verder een monumentale stationsklok boven het grote vertrekbord, twee fonteinen, vier
  binnenbomen in plantenbakken en een windroos van rood en grijs graniet rond de infobalie. De 38 winkels van de hal
  blijven.
- **Reizigers** lopen ook over de galerijen (trap op, langs de winkels en restaurants, trap af).
- **Treinlijnen (js/raillines.js):** vier lijnen met eigen perronsporen:
  - hogesnelheidstrein HST op 1–2 en 12–13, met het hogesnelheidsmodel;
  - Intercity op 3–6 en 14–17;
  - Sprinter op 7–9 en 18–20;
  - regionale trein R op 10–11 en 21–22.

  Het vertrekbord, de planner en de spoortoewijzing (16.2) volgen. Alle bestemmingen bestaan: Luchthaven en Westkust
  (buiten de kaart).
- **Winkelgedrag (js/society.js):** per winkel met een naam ziet de HUD hoeveel bewoners er nu winkelen en hoeveel er
  vandaag kwamen, met een virtuele omzet (geen echt geld). Gemeten om 17:30 op een gewone dag:
  - 258 bewoners in een winkel;
  - 1.438 bezoeken die dag;
  - 89 bezoeken aan de galerijwinkels.
- **Savegames (fase 18):** de generator van Megatower City staat op versie 8. Versie 7 (16.2) is bevroren in
  js/legacy/*-v7.js. Bewerkte stukken blijven zoals ze waren; er wordt niets automatisch overschreven. Via pauzemenu →
  Wereld kan je een stuk op versie 6 of 7 vernieuwen: eerst komt er een back-up per versie (`@v6` of `@v7`), je eigen
  blokken blijven en de rest wordt de nieuwe stad. Daarna kan je de back-up terugzetten. Getest in
  tools/check-migratie.mjs (v6 → 8 en v7 → 8).

### Ronde 2 (2026-11-30) — de punten uit de lijst "niet gebouwd"

- **Perrons, tram −1 en metro −2 (fase 4):**
  - treinperrons: natuursteen in het midden, wagenpositieborden in sectoren A–F (met uitleg per treinsoort),
    informatiezuilen en een lichtlijn langs de rand;
  - tram −1: verlichte wandpanelen, grote schermen, lijnborden, een kleur per perron en lichtlijnen in het plafond;
  - metro −2: marmeren wanden, lijnkaarten, schermen, natuursteen en de kleur van M2 langs de rand.
- **Personeel en klanten in de restaurants (fase 4.3, js/diners.js):**
  - klanten zitten op de echte stoelen van 13 horecazaken en het terras (93 plaatsen), met het gezicht naar de tafel;
  - personeel staat achter toonbank en kassa (twee per zaak), en vier obers lopen over het terras;
  - de drukte volgt het uur (ontbijt, middag, avond) en het aantal bewoners dat nu in de zaak is.
- **Grand Central 's avonds (fase 2):** de shader kent nu lichtdozen met warm kunstlicht. Ze gelden voor de hal, de
  perronkap, de ingang, de onderdoorgang en beide hyperloopterminals. Vroeger was de hal 's nachts bijna zwart.
- **Megatower (fase 3):** dichtere vinnen en lichtbanden in de kroon. Het observatieplatform krijgt een glazen
  uitkijkrand, banken en verrekijkers. De hoogte (1.000 m) en alle verdiepingen blijven, gecontroleerd met
  tools/check-megatower.mjs.
- **Geluid (fase 14, js/soundscape.js):**
  - gemurmel in station, galerijen, winkels en restaurants, dat de drukke uren volgt;
  - een zoem in de hyperloop die met de snelheid stijgt;
  - een omroepgong vóór elke omroep en een deurwaarschuwing;
  - vliegtuigen in de verte aan de luchthaven.

  Alles gaat via de bestaande mixer en gebruikt geen geluidsbestanden. Gemeten met tests/browser/geluid17.cjs.
- **Carrières (fase 12):**
  - piloot: opstijgen, 3 km vliegen en zacht landen;
  - vrachtwagenchauffeur: ophalen en leveren;
  - scheepskapitein: aanleggen.

  Elke carrière heeft een eigen rijbewijs of brevet en een dagelijkse uitdaging (tools/check-carriere17.mjs).
- **Multiplayer (fase 13):**
  - rollen bouwer en kijker, via een apart bouwwachtwoord;
  - het voertuig van een andere speler wordt getoond;
  - de client verbindt na een onderbreking opnieuw met een oplopende wachttijd, en de bouwacties komen opnieuw mee.

  Getest in server/test-protocol.mjs en samenspelen.cjs.
- **Zelfgebouwde wegen in het verkeer (fase 11, js/builtroads.js), eerst in de lege bouwwereld:**
  - asfalt met een witte middenstreep wordt een weg met rijstroken in beide richtingen;
  - kruispunten (rechtdoor en afslaan) en hellingen werken;
  - een streep zonder asfalt geeft een melding met de plek;
  - het wegengereedschap maakt nu echte kruispunten.

  Getest in de browser: auto's rijden erover, remmen en knipperen, ook na bewaren en herladen
  (tests/browser/wegenverkeer17.cjs).
- **Bewoners (fase 9):**
  - gezinnen met dezelfde familienaam gaan in het weekend samen op stap;
  - collega's lunchen samen in de dichtste horecazaak, op een eigen uur per werkplek;
  - 121 stationsmedewerkers werken in Grand Central.

  Er is geen eigen AI per bewoner: alles volgt vaste regels.
- **Voertuigen (fase 8):**
  - een derde LOD-niveau: vanaf 230 m wordt elke wagon of carrosserie één vorm;
  - remlichten en richtingaanwijzers bij auto's en bussen.
- **Wildernis (fase 10):**
  - dorpen met huizen rond een plein met een waterput;
  - grindwegen tussen de dorpen, met houten bruggen over water;
  - uitkijktorens met een ladder op heuveltoppen.

  Bij het standaardzaad zijn dat 21 dorpen, 20 wegen en 44 torens.

### Ronde 3 (2026-12-01) — punten uit de tweede lijst "niet gebouwd"

- **Zelf spoor (fase 11).** Een spoor dat met de wereldbouwer in de bouwwereld wordt gelegd (ballast met twee rails),
  wordt herkend als spoor in het verkeersnet (`builtRailPaths` in js/builtroads.js). Rechte stukken van minstens 10 m
  tellen mee; korte gaten en hoogtestappen van één blok mogen. Een blok in het vrijprofiel (5 m hoog, 2 m opzij)
  geeft een melding en geen spoor. Vanaf 500 m spoor zet het verkeer treinen in. Getest: 2 × 300 m spoor → 1 trein.
- **Animaties voor figuren (fase 9).** Wandelaars veren in de heup en kijken om zich heen. Ongeveer 22 % trekt een
  rolkoffer met de arm naar achter. Bewoners ademen en kijken rond. Restaurantklanten eten (arm naar de mond),
  personeel gebaart en obers dragen een dienblad. Het blijven blokfiguren: armen draaien in het schoudergewricht,
  er zijn geen skeletten of motion capture.
- **Stadsdelen (fase 6).** Langs de rivier in Megatower City ligt nu een promenade met granieten strook, banken,
  lantaarns en terrassen. De kaart noemt de wijken Rivierpromenade, Stationsdistrict, Havenkwartier, Oude stad,
  Winkelkwartier en Villawijk. Het gaat om nieuwe inrichting en namen binnen het bestaande raster, niet om nieuwe
  wijken met eigen gebouwtypes.
- **Interface (fase 15).** Het hoofdmenu heeft bovenaan een rij wereldkaarten: Megatower, Greenisland, Alpen, Metro,
  Wildernis, België en Bouwwereld, plus een kaart "Verder spelen" met de laatst gespeelde wereld. De rij scrollt
  horizontaal op de telefoon. Laadschermen en panelen zijn niet vernieuwd.

### Ronde 4 (2026-12-01) — Alpen, echte steden en het referentietreinmodel

- **Referentietreinmodel Terranova Express (fase 8)** in js/train-tx17.js:
  - De bak is een echte gebogen doorsnede over de lengte: licht ingesnoerde zijwanden, afgerond dak, schortplaat.
  - De neus is hetzelfde profiel dat over 6 m vloeiend smaller en lager wordt, met een omlopende voorruit.
  - Verder: ledkoplampen en sluitlichten op het neusoppervlak, beklede draaistellen met remschijven en luchtvering,
    een enkelarmige pantograaf met isolatoren, balgen tussen de rijtuigen, deuren met een ledrand, en een
    bestuurderscabine achter de ruit (lessenaar, schermen, stoel).
  - Drie detailniveaus: volledig tot 160 m (7.886 driehoeken voor de kop), daarna een middenniveau (432), en vanaf
    450 m de bestaande eenvoudige doos (48).
  - Rijdt als dienst TX (6 rijtuigen) op de hogesnelheidslijn van de Alpen, met de bestaande spoorfysica: 320 t,
    gespreide aandrijving, betere luchtweerstand dan de ICE. Gemeten: 0 → 100 km/u in 28 s, remweg vanaf 100 km/u 255 m.
  - Foto's: docs/terranova-17/tx17-kop.png, tx17-zijkant.png en tx17-niveaus.png.
  - De andere treinen en de treinen in de stadswerelden gebruiken het nieuwe model nog niet.
- **Alpen (fase 10)**, generatorversie 15:
  - 8 bergmeren tussen 1.200 en 2.600 m. De plekken worden vanzelf gekozen, ver van spoor, dorpen, kabelbanen,
    paden en gebouwen. Elk meer ligt in een uitgeschuurde kom met een schuine wand en een stenen dam aan de lage oever.
  - Rotsblokken (vaker boven de boomgrens) en puinhellingen onder steile wanden.
  - De oude Reuzenberg is exact gelijk gebleven. Bewerkte stukken blijven zoals je ze gebouwd hebt.
- **Echte steden (fase 10)**, omzettingsversie 11:
  - Langs voetpaden en in voetgangersstraten staan om de 30 m afwisselend een bank, een vuilnisbak en een lantaarn.
  - Dat gebeurt alleen als de kaart zelf geen banken heeft, en nooit op de weg, in het water of zwevend.
  - Gebouwhoogtes, terrein, bruggen en rivieren zijn in deze ronde niet aangepast.
- **Meting op een echte GPU of telefoon (fase 16)**: niet mogelijk in deze testomgeving, want die heeft geen grafische
  kaart. De knop "📊 Prestatietest op dit toestel" in het hoofdmenu meet op je eigen toestel. Het resultaat kun je
  kopiëren en doorsturen.

## 2. Gedeeltelijk gebouwd

| Fase | Wat er is | Wat ontbreekt |
|---|---|---|
| 1 Graphics | GGX, omgevingsweerspiegeling, AO, gloed, Cinematic | nieuwe texturen, normal maps, SSR, reflectieprobes, voertuigmaterialen |
| 2 Licht en weer | glas, verre gebouwen, verlicht station 's avonds | nieuwe regen-, sneeuw- en mistweergave |
| 3 Megatower | kroon, observatieplatform | nieuwe gevelzones, terrassen, interieurs |
| 4 Grand Central | hal, galerijen, restaurants met personeel en klanten, perrons, tram −1, metro −2, vier lijnen | realistische vertragingen; gesimuleerde treinen niet aan een exacte vertrektijd gekoppeld |
| 7 Winkels | winkelgedrag van bewoners, galerijwinkels | Galleria en Grand Boulevard visueel vernieuwen |
| 8 Voertuigen | derde LOD-niveau, remlichten, knipperlichten, referentietrein Terranova Express (Alpen) | het nieuwe model voor de andere treinen en in de stadswerelden; nieuwe interieurs |
| 9 Bewoners | gezinnen, collega's, studenten, stationsmedewerkers | uitbreiding naar Greenisland en Alpen; geen skeletanimatie |
| 10 Werelden | wildernis: dorpen, wegen, bruggen, torens; Alpen: bergmeren, rotsblokken, puin; echte steden: straatmeubilair langs voetpaden | OSM-gebouwhoogtes, bruggen en rivieren; bergdorpen en bossen in de Alpen niet vernieuwd |
| 11 Zelfgebouwde infra | wegen en spoor in de bouwwereld | seinen, wissels tussen zelfgebouwde sporen, bushaltes, verkeerslichten, andere werelden |
| 12 Carrières | piloot, vracht, schip | voertuigontgrendelingen |
| 13 Multiplayer | rollen, voertuigen, opnieuw verbinden | TLS zelf (draait achter een proxy met wss://), gedeelde ritten in hetzelfde voertuig |
| 14 Geluid | station, horeca, hyperloop, omroep, deuren, vliegtuigen | ruimtelijke audio per bron |
| 18 Savegames | v8 met bevroren v7, migratie met back-up | — |

## 3. Niet gebouwd

- Fase 6: echte nieuwe stadsdelen met eigen gebouwtypes. Er zijn alleen een rivierpromenade en wijknamen.
- Fase 15: vernieuwde laadschermen en panelen. Alleen de wereldkiezer in het hoofdmenu is nieuw.
- Fase 16: prestatiewerk buiten de LOD van voertuigen.
- Fase 16: een meting op een echte GPU of telefoon. Die moet op een echt toestel gebeuren, met de prestatietest in het spel.
- Fase 17: gameplaytests voor trein, winkelcentrum en carrière, op de manier van de hyperlooptest.
- Fase 20: de acceptatiecriteria voor een afgeronde release zijn niet gehaald. Deze versie heet daarom
  **TERRANOVA 17.0 — ONTWIKKELVERSIE**.

## 4. Aangepaste bestanden

- `js/hyperloop.js` — holle capsule, botsingen, instappen, zitten, lopen tijdens de rit, camera's, HUD, omroep
- `js/game.js` — botsingen met de capsule, camera en acties van de hyperloop, één blok opstappen, wereldshader (fx, GGX,
  omgeving, zachte schaduw, reliëf in de normaal), nabewerking, winkelbezoek in de HUD
- `js/post.js` (nieuw) — nabewerking
- `js/lod.js` — belichting en glas van verre gebouwen
- `js/adaptive.js`, `index.html` — profiel en beeldkwaliteit Cinematic, rit-HUD, versie
- `js/grandcentral.js` — stationshal, galerijen, winkels en restaurants op de galerij, klok, fonteinen, bomen, looplijnen,
  terminaltrap zonder bank
- `js/raillines.js`, `js/traffic.js` — vier treinlijnen, model per lijn; seinpalen niet meer zwart
- `js/society.js`, `js/megacity.js` — winkelgedrag, galerijwinkels als bestemming, generatorversie 8
- `js/migrate161.js`, `js/app.js`, `js/legacy/*-v7.js` — savegamemigratie v7 → v8
- tests: `tests/browser/hyperloop17.cjs`, `tests/browser/graphics17.cjs`, `tools/check-17.mjs`,
  `tools/check-migratie.mjs`, `tests/run-all.mjs`
- Ronde 2:
  - `js/diners.js` (nieuw) — personeel en klanten in de horeca;
  - `js/builtroads.js` (nieuw) — zelfgebouwde wegen in het verkeer;
  - `js/worldtools.js` — kruispunten met het wegengereedschap;
  - `js/build.js` — wegen opnieuw zoeken na een bouwactie;
  - `js/megatower.js` — kroon en observatieplatform;
  - `js/soundscape.js` — nieuwe geluiden;
  - `js/career.js` en `js/economy.js` — piloot, vracht en schip;
  - `js/multiplayer.js`, `server/mp-server.mjs` en `server/protocol.mjs` — rollen, voertuigen, opnieuw verbinden;
  - `js/society.js` en `js/societyview.js` — relaties en lunch;
  - `js/traffic.js` — derde LOD-niveau, remlichten en knipperlichten;
  - `js/wildernis.js` — dorpen, wegen, bruggen en torens;
  - `js/megaview.js` — lichtdozen, sectorborden en de koppeling met de horeca;
  - `js/grandcentral.js` — perrons, tram en metro;
  - `js/game.js` — lichtdozen en zelfgebouwde wegen.
- Nieuwe tests in ronde 2:
  - `tools/check-carriere17.mjs` en `tools/check-builtroads.mjs`;
  - `tests/browser/geluid17.cjs` en `tests/browser/wegenverkeer17.cjs`;
  - uitbreidingen van `tools/check-17.mjs` en `server/test-protocol.mjs`.

## 5. Architectuurbeslissingen

- **Hyperloop zonder voxels voor de capsule.** De capsule beweegt en past niet op het blokraster. Daarom heeft hij een
  eigen botsingsmodel: dunne rechthoeken in de lokale assen van de capsule. Die worden gekoppeld in `game.collides`,
  zodat lopen, opstappen en vallen precies zo werken als tegen blokken.
- **Grafisch niveau in de bestaande shader, niet per blok.** De blokwereld en de mesher blijven ongewijzigd. Elk blok
  houdt één tekenopdracht per chunk. De materiaalklasse uit js/materials.js bepaalt de glans.
- **Nabewerking alleen voor de zware profielen.** De lichtere profielen houden exact dezelfde kosten als 16.2.
- **Galerijen in de generator.** De galerijen zitten in de generator, net als de rest van het station: deterministisch,
  in de worker, met de bestaande winkelopbouw (`shopBlock`). De nieuwe hal is versie 8; oude bewerkingen blijven
  beschermd.
- **Treinlijnen op de bestaande spoorlijn.** Er zijn geen nieuwe bestemmingen verzonnen. Alle lijnen rijden naar
  Luchthaven of Westkust, met een eigen stoppatroon, model en kleur.

## 6. Testresultaten

Alles in een browser zonder grafische kaart (headless Chromium + SwiftShader), browsertests met `QUICK=1`.

| Test | Uitslag |
|---|---|
| `tests/run-all.mjs` (alle controles zonder browser, ook de nieuwe `tools/check-17.mjs`) | geslaagd (622 s) |
| `hyperloop17` (nieuw: straat → perron → instappen → rit → uitstappen → luchthaven → terugreis) | geslaagd (82 s) |
| `graphics17` (nieuw: vaste camera's per kwaliteit, nabewerking alleen Ultra/Cinematic) | geslaagd (apart gedraaid) |
| `terranova162` (seinen 22/10/6, treinen op hun spoor, Galleria-schil, OV-kaart, telefoon) | geslaagd (698 s) |
| `centraal`, `megarevolutie`, `reizigers-auto`, `bewoners`, `planner16`, `torenbezoekers` | geslaagd |
| `compat16`, `crashherstel`, `opslaan-herladen`, `savegame` | geslaagd |
| `graphics`, `wijken`, `megatower` (liften, verdiepingen 0–249 en B1–B25, opslaan en herladen) | geslaagd (megatower 2.081 s) |
| `ovkaart` | in de batch een time-out van 30 s bij het openen van de kaart; apart opnieuw gedraaid geslaagd (10 echte voertuigen, 301 volgens dienstregeling) |

Andere werelden (omdat `game.js` met het opstappen en de shader voor alle werelden geldt): 29 browsertests, allemaal
geslaagd — belgie, carriere16, de 12 Greenisland-tests, kaart-laptop, materieel, metroremise, nooduitgang, ov-ronde2,
reizigers, remise, stoomrook, terugvliegen, trein-doorlopen, trein-instappen-telefoon, treinmodellen, treinsim,
wereldbouwer en wissels (opslaan-herladen en savegame staan hierboven). Een duurtest is niet gedaan.

### Ronde 4

- tools/check-tx17.mjs (maten, vlakken naar buiten, drie detailniveaus, neus, lichten): geslaagd
- tests/browser/tx17.cjs (dienst TX rijdt, fysica, deuren, stroomafnemer, detailniveaus op 30/300/900 m, zelf rijden): geslaagd
- tools/check-alpen17.mjs (8 bergmeren: water, geen lekken, geen steile wanden, geen spoor of gebouw; rotsblokken en puin): geslaagd
- tools/check-reuzenberg.mjs (oude berg exact gelijk), check-alpen-buildings, check-alpen-rail: geslaagd
- tools/check-osm17.mjs (straatmeubilair, niets op de weg of zwevend) en check-osm-terrain: geslaagd

### Ronde 3

- tools/check-builtroads.mjs (wegen + spoor + vrijprofiel): geslaagd
- tools/check-megacity.mjs: geslaagd, 0 zwevende blokken
- tests/browser/wegenverkeer17.cjs (wegen, lichten, spoor met trein, herladen): geslaagd
- tests/browser/interface17.cjs (wereldkaarten op computer en Pixel 7, Megatower en bouwwereld starten via de kaart,
  "Verder spelen"): geslaagd
- tests/browser/reizigers-auto: geslaagd

### Regressie ronde 2 (2026-11-30, versie 2026-11-30a)

| Test | Uitslag |
|---|---|
| `tests/run-all.mjs` | eerste keer gefaald: 3 zwevende perronlampen naast een nieuwe informatiezuil. Opgelost (de zuil reikt nu tot de lamp) en opnieuw gedraaid: geslaagd |
| nieuw: `hyperloop17`, `geluid17`, `wegenverkeer17` | geslaagd |
| `terranova162`, `centraal`, `reizigers-auto`, `bewoners`, `planner16`, `ovkaart`, `torenbezoekers` | geslaagd |
| `compat16`, `crashherstel`, `opslaan-herladen`, `savegame` | geslaagd |
| `samenspelen`, `carriere16`, `wereldbouwer`, `wildernis`, `treinmodellen`, `graphics`, `geluid16` | geslaagd |

Niet opnieuw gedraaid in ronde 2: de lange test `megatower`, `megarevolutie`, `wijken` en de 12 Greenisland-tests.
Voor `megatower` is `tools/check-megatower.mjs` gedraaid, zonder browser; die slaagt. De voertuig-LOD, de lichtdozen en
de opstapcode raken ook Greenisland. Die tests slaagden in ronde 1, maar zijn na ronde 2 nog niet opnieuw gedraaid.

## 7. Metingen

**Machine:** headless Chromium met SwiftShader (rekent zonder grafische kaart), venster 960 × 540, profiel Normaal
(`tests/browser/bench.cjs`, 8 s per meetpunt, vaste camera, uur en weer). Dit zijn géén cijfers voor een echte GPU of
telefoon. Een iPhone-meting is in deze ronde niet gedaan.

**Volledige reeks: main (16.2) vóór de wijzigingen, en de branch erna.** Dezelfde 13 meetpunten, schermafdrukken bij
elk meetpunt (lokaal bewaard, niet in de repository).

| Meetpunt | FPS 16.2 → 17.0 | p95-frametijd (ms) | tekenopdrachten | driehoeken (×1000) | JS-geheugen (MB) | omgeving klaar (s) |
|---|---|---|---|---|---|---|
| r16-plaza | 1 → 0.9 | 1843 → 1232 | 786 → 641 | 1254 → 977 | 306 → 477 | 124 → 127 |
| r16-galleria | 0.5 → 0.5 | 2784 → 4387 | 1176 → 807 | 1457 → 1023 | 425 → 590 | 125 → 125 |
| r16-boulevard | 0.5 → 0.2 | 3054 → 9059 | 1146 → 975 | 1865 → 1338 | 459 → 599 | 126 → 124 |
| r16-stationshal | 0.6 → 0.3 | 4738 → 3428 | 692 → 787 | 1420 → 1540 | 468 → 700 | 133 → 127 |
| r16-perron1 | 0.3 → 0.2 | 7681 → 4319 | 1385 → 1256 | 1874 → 1796 | 451 → 737 | 127 → 123 |
| r16-tram | 0.9 → 0.2 | 1989 → 5316 | 250 → 274 | 896 → 898 | 491 → 769 | 123 → 122 |
| r16-metro | 0.8 → 0.5 | 1774 → 4830 | 256 → 349 | 752 → 755 | 555 → 747 | 125 → 124 |
| r16-hyperloop | 0.4 → 0.2 | 3688 → 9201 | 1947 → 1508 | 2498 → 2073 | 524 → 882 | 125 → 124 |
| r16-top | 2.7 → 0.7 | 656 → 1832 | 279 → 261 | 564 → 494 | 549 → 695 | 123 → 122 |
| r16-panorama | 1.9 → 0.7 | 1037 → 1928 | 280 → 388 | 560 → 561 | 659 → 781 | 123 → 122 |
| r16-toren-nacht | 2.4 → 0.4 | 800 → 3885 | 268 → 369 | 471 → 484 | 719 → 810 | 123 → 122 |
| munkbay | 0.4 → 0.4 | 4066 → 4261 | 631 → 593 | 2912 → 2629 | 183 → 179 | 125 → 126 |
| alpen-hbf | 0.5 → 0.5 | 2196 → 3110 | 688 → 934 | 1125 → 1426 | 96 → 106 | 136 → 127 |

**Hoe betrouwbaar zijn deze cijfers?** Niet erg. Ik heb drie meetpunten opnieuw gemeten, direct na elkaar en met
dezelfde machine:

| Meetpunt | main, eerste reeks | main, opnieuw | 17.0, volledige reeks | 17.0, opnieuw | 17.0 met Normaal zonder nieuwe belichting |
|---|---|---|---|---|---|
| r16-tram | 0,9 | 1,3 | 0,2 | 1,3 | 1,1 |
| r16-top | 2,7 | 0,9 | 0,7 | 2,7 | 0,8 |
| r16-toren-nacht | 2,4 | 0,7 | 0,4 | 1,8 | 0,7 |

Dezelfde code verschilt tussen twee runs tot een factor 3 (laadtoestand, volgorde en geheugen van de vorige
meetpunten). **Conclusie:** met deze metingen is er geen achteruitgang aangetoond, maar ook geen winst. Over de echte
prestaties (GPU, telefoon) zeggen ze niets. De extra kosten zijn per profiel wel te benoemen:
- Normaal: een duurdere pixelshader (GGX en omgeving) voor glanzende en reflecterende materialen;
- Scherp en hoger: ook reliëf in de normaal en 16 schaduwmonsters in plaats van 9;
- Ultra en Cinematic: een volledige nabewerking (AO met 12 monsters, bij Cinematic ook vier vervagingsrondes op 1/4
  resolutie).

Batterijbesparing en Laag gebruiken niets van dit alles. Meten op een echte GPU en een telefoon is de eerstvolgende stap
(fase 16).

**Geheugen:** in de volledige reeks lag het JS-geheugen van 17.0 hoger (bijvoorbeeld 524 → 882 MB bij de
hyperloopterminal). Opnieuw gemeten lag het lager dan main (r16-tram 359 tegenover 531 MB). Ook hier geeft de
volgorde de doorslag; een geheugenlek is niet aangetoond, maar ook niet uitgesloten met een duurtest.

**Laadtijd:** de kolom 'omgeving klaar' is bijna overal ± 120 s: op beide versies is de volledige omgeving binnen de
wachtgrens van de meting (120 s) niet helemaal opgebouwd. Een verschil in laadtijd is daaruit niet af te lezen.

## 8. Bekende problemen

- De rit-HUD toont de vertrektijd van de capsule; de vertrektijd op het vertrekscherm is die van de planner. Beide
  volgen dezelfde dienstregeling.
- Personeel en klanten in de horeca zijn eenvoudige figuren (romp, benen, hoofd) zonder echte animatie; de obers lopen
  heen en weer langs vaste lijnen.
- Zelfgebouwde wegen werken alleen in de lege bouwwereld, alleen rechte stukken langs x of z (geen schuine wegen) en
  zonder verkeerslichten of bushaltes.
- In de hal lopen de looplijnen van voetgangers niet om de fonteinen heen (die liggen bewust naast de lijnen).
- Gesimuleerde treinen zijn nog niet aan een precieze vertrektijd van het bord gekoppeld (zoals in 16.2).

## 9. Compatibiliteit

- Wereld-ID's, opslagsleutels, exportformaat, ViridCoin, carrières en instellingen zijn ongewijzigd.
- Megatower City generator v8. Bewerkte stukken op v6/v7 blijven zichtbaar zoals bewaard en kunnen op vraag vernieuwd
  worden, met een back-up.
- 22/10/6 sporen, de hyperloop, de Galleria, de Grand Boulevard, de 250 + 25 verdiepingen en de toren van 1.000 m zijn
  ongewijzigd en worden gecontroleerd (tools/check-grandcentral.mjs, tools/check-megacity.mjs).

## 10. Volgende stappen

1. Fase 6: nieuwe stadsdelen in Megatower City.
2. Fase 15: de nieuwe interface.
3. Fase 16: meten op een echte GPU en telefoon, daarna gericht optimaliseren.
4. Fase 8: één volledig nieuw referentietreinmodel.
5. Fase 11: spoor en zelfgebouwde wegen in de andere werelden.
6. Fase 10: Alpen en OSM-steden.
