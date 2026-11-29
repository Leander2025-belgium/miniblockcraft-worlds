# TERRANOVA 16.2 — open punten uit 16.1

Branch `terranova-16.2`, versie 2026-11-29a. Per punt uit de lijst "wat nog niet klaar is" van 16.1: wat er gedaan
is, hoe het getest is en wat er nog openstaat. Schermafdrukken: [`docs/terranova-16.2/`](terranova-16.2/).

## Treindienst

| Punt in 16.1 | Nu |
|---|---|
| één IC-lijn over de 22 sporen | **twee lijnen**: Intercity (IC, sporen 1–6 oost / 12–17 west) en Sprinter (S1, sporen 7–11 / 18–22) |
| spoor pas bij het binnenrijden toegewezen | **vast spoor per vertrek** in de dienstregeling (rotatie over de sporen van de lijn); vertrekbord, OV-kaart en planner tonen het spoornummer |
| geen seinen per perronspoor | **uitrijsein op elk perronspoor**: 22 trein, 10 tram, 6 metro |

- `js/raillines.js`: de lijnen, hun sporen en `plannedTrack(lijn, richting, vertrek)`; gebruikt door de planner
  (`js/megaplan.js`) en de treindienstleiding (`js/traffic.js`).
- Een trein krijgt bij het verschijnen een lijn. Voor de wisselstraat krijgt hij zijn geplande spoor; is dat bezet,
  dan een ander vrij spoor van zijn lijn, en pas als dat ook niet kan een ander vrij spoor. Elk geval wordt geteld
  (`traffic.gcStats`).
- De seinen staan op rood en springen op groen zodra de treindienstleiding de uitrijwisselstraat voor dat voertuig
  heeft vrijgegeven. Pas dan rijdt het weg. Het sein toont dus de echte toestand van de vergrendeling.
- Gemeten in de echte game (`tests/browser/terranova162.cjs`, 7 min spel):
  - 27 treinen (15 IC, 12 S1) kwamen binnen, **allemaal op hun geplande spoor** en 0 op het spoor van de andere lijn;
  - **0 conflicten** op perronsporen en in wisselstraten;
  - **0 keer vertrokken bij rood**, 923 keer groen gezien;
  - 22 + 10 + 6 seinen aanwezig.
- Grenzen:
  - beide lijnen rijden over dezelfde spoorlijn (Westkust – Grand Central – Luchthaven). Er zijn geen nieuwe
    bestemmingen of nieuw spoor bijgekomen, en "Westkust" ligt buiten de kaart (westwaartse treinen rijden de kaart uit);
  - de gesimuleerde treinen volgen de rotatie van hun lijn, maar zijn niet aan een precieze vertrektijd op het bord
    gekoppeld. De trein van 12:17 op het bord is dus niet per se de trein die je op dat moment ziet;
  - alleen uitrijseinen, geen inrijseinen of blokseinen op de vrije baan rond Grand Central;
  - op de OV-kaart vallen IC en S1 over elkaar, omdat ze dezelfde route rijden.

## Stad

- **Winkelnamen**: alle 596 winkels en horecazaken hebben een **unieke** naam. Na de vaste namen van een soort volgen
  samengestelde namen (bv. "Saffier Café", "Kobalt Mode"). Ook opgelost: de namen hingen vroeger af van welke tegel
  eerst laadde, waardoor dezelfde winkel per sessie anders kon heten. Nu worden ze in een vaste volgorde toegekend.
- **Bewoners en winkels**: de winkels met een naam (boulevard, Galleria, stationshal) zijn winkelplekken voor de
  bewoners. 2.387 van de 12.000 bewoners hebben er nu een als vaste winkel, en het reisdoel noemt die winkel
  ("winkelen bij Amber Boutique", "eten bij …").
  - Grens: de reis eindigt aan de winkelgevel (boulevard) of aan de dichtstbijzijnde ingang (Galleria, stationshal).
    Binnen in de Galleria lopen ze niet tot aan die ene winkel.
- **Interieur van ver**: de Galleria werkt nu zoals de Megatower:
  - van ver alleen de schil (gevel met verlichte ruimte erachter, gemeten: 20 schilstukken, 0 volledige verdiepingen);
  - binnen 36 m worden de verdiepingen opgebouwd (147 stukken).
  - Grens: de stationshal krijgt dit niet, omdat er sporen en treinen onder de hal door lopen die een dichte schil zou
    verbergen.
- **Instancing van de gevel**: niet gedaan. De gevel bestaat uit gewone blokken, zodat je erin kunt bouwen en breken.
  Echte instancing zou de gevel van de blokkenwereld losmaken. Van ver tekenen de schil-mesh (grote glasvlakken) en de
  LOD-shader de toren al zonder losse blokken.
- **Stationsindeling**: niet veranderd. De opdracht van 16.1 vroeg de hyperloop op niveau 0 en de hoofdinkom op +1
  "of aangepast aan het terrein". De hal ligt op +1 boven de sporen, de inkom op straatniveau met trappen, roltrappen
  en liften naar de hal. Dat volgt de opdracht.

## Testen die in 16.1 ontbraken

- **Andere werelden**: de 31 browsertests die Megatower City niet openen (België, Greenisland, carrière, materieel,
  remises, savegame, treinsim, wereldbouwer, wissels …) zijn op deze branch gedraaid: **31/31 geslaagd**.
- **OV-kaart**: apart nagekeken. De nieuwe lijnen (IC, S1, M2, T5, hyperloop) staan erop. Een klik op Grand Central
  toont de vertrekken met spoornummer (voor treinen "spoor", voor metro "perron").
- **Mobiel**: Megatower City op een nagebootste telefoon (Playwright, Pixel 7: aanraakscherm, 412 × 839).
  - Gevonden en opgelost: rechtop vielen de knoppenrij bovenaan en de plaatsnaam en laadmelding over elkaar. Nu staan
    plaatsnaam, minikaart en meldingen onder de knoppen.
  - Grens: dit is een nagebootst toestel. De beeldsnelheid (1,2 fps met softwarerendering op de processor) zegt niets
    over een echte gsm, en een test op een echt toestel heb ik niet kunnen doen.

## Overige tests

- `node tests/run-all.mjs` met de nieuwe controle `tools/check-162.mjs`: unieke namen, sporen per lijn, het spoor op
  het bord en in de planner, bewoners met een winkel en de Galleria-schil.
- `tests/browser/terranova162.cjs` (en `MOBILE=1`): de metingen hierboven.
- Regressie Megatower (QUICK=1, SwiftShader): `run-all` en 15 browsertests geslaagd: megarevolutie, reizigers-auto, bewoners, reizen, centraal, planner16, planner-overal, ovkaart, routebegeleiding, torenbezoekers, megatower, wijken, graphics, compat16, crashherstel. `megatower` liep de eerste keer na 25 minuten in de time-out van het testscript, terwijl de testserver op hetzelfde moment stopte (limiet van 2 uur); opnieuw gedraaid met een ruimere limiet geslaagd in 33 minuten, zonder fouten. Of die test ook vroeger zo lang duurde, is niet gemeten.
