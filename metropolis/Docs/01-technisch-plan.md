# 01 · Technisch ontwikkelingsplan — METROPOLIS: BEYOND LIMITS

## Architectuur

```
metropolis/
├─ Metropolis.uproject           UE 5.7-project (Windows + macOS), plugins: EnhancedInput, ChaosVehicles, Niagara, Water
├─ Config/                       renderer (Lumen, Nanite, VSM, DX12 SM6 + SM5-fallback, Metal), input, autosave, projectinstellingen
├─ Source/
│  ├─ GenesisCore/               motorvrije simulatiekern (C++20, alleen std) — ook als UE-module
│  │  ├─ Public/Genesis/*.h      WorldClock, Weather, TrafficSignal, Transit, Population, Economy, SaveArchive, GraphicsProfiles, District
│  │  └─ Private/*.cpp
│  └─ MetropolisGame/            Unreal-laag: subsystems, speler, voertuigen, interactie, UI, wijkbouwer
├─ Tests/Core/                   standalone CMake-build + 19 testgevallen
├─ Content/Genesis/              assets (Git LFS), per soort: Maps, Materials, Vehicles, Characters, Audio, Interiors, Environment
├─ Docs/                         plan, omgevingscontrole, licentieregister, handmatige stappen
└─ Tools/                        run-core-tests.sh, backup.sh
```

**Waarom een motorvrije kern?** Simulatie (weer, dienstregeling, verkeerslichten, economie, opslag) wordt los van rendering getest, deterministisch per seed, en draait ook op een server of in tools. De Unreal-laag is dun: die leest de toestand uit en zet die om naar licht, materialen, actoren en invoer.

### Wereldconventie
- 1 Unreal-eenheid = 1 cm, met grote wereldcoördinaten (LWC, double).
- **+X = noord, +Y = oost, +Z = omhoog.** Yaw 0 = noord en 90 = oost, dus gelijk aan het kompas (de zonnestand wordt zonder omrekening toegepast).
- Wijkplannen werken in meters met X = oost en Y = noord. De omrekening zit in `GenesisTypes.h`.
- GreenIsland: 52,4° N en 3,9° O (Noordzee), tijdzone UTC+1. Canon: 145 × 50 km. De wereld wordt opgezet voor ten minste 100 × 100 km (World Partition, streaming per cel, geen volledige kaart in het geheugen).

## Fasen

| Fase | Inhoud | Stand |
|---|---|---|
| **0 Fundament** | Omgevingscontrole, projectstructuur, LFS, back-ups, CI | **klaar** |
| **1 Kernsystemen** | Tijd en zon, weer, verkeerslichten, OV en dienstregeling, NPC-dagritme met simulatie-LOD, economie, opslagformaat, grafische profielen, wijkindeling | **klaar en getest** (19 testgevallen, 136 controles) |
| **1b Unreal-laag** | Wereld-subsystem (zon, maan, mist, MPC, neerslag, bliksem/donder), grafische profielen, opslag, speler, voertuig, deuren, lift, oppakken, menu, HUD, wijkbouwer | **geschreven, niet gecompileerd** |
| **2 Eerste build** | UE 5.7 op Windows/Mac: compileren, fouten oplossen, kaart `Munkbay_Centraal` met World Partition, zon, SkyAtmosphere, VolumetricCloud, ExponentialHeightFog, PostProcess; wijk laten bouwen; speler-, auto- en vrachtwagen-Blueprints | volgende stap |
| **3 Eerste speelbare versie** | 3 auto's (Fab/Epic-content), 1 toegankelijk gebouw met interieur (stationshal), voetgangers (Mass/ZoneGraph met `Population`), basisverkeer (ZoneGraph-lanes en `TrafficSignal`), weermaterialen (nat, plassen, sneeuw) | gepland |
| **4 Munkbay Centraal** | Station: +1 met 30 sporen, 0 met 10 tramsporen en 15 busperrons, −1 met 10 metroperrons; roltrappen, liften, vertrekborden (`Timetable::NextDepartures`), spoorvoertuigen op splines (`GetTripPosition`), in- en uitstappen | gepland |
| **5 Leven in de stad** | NPC's in en uit gebouwen, OV-gebruik, reacties op weer en gebeurtenissen, parkeerplaatsen, files | gepland |
| **6 Gameplay** | Beroepen, missies, aankopen van auto's en woningen, garages, bedrijven, winkels, restaurants, hotels, smartphone, navigatie, wereldkaart, politie en hulpdiensten, achtervolgingen | gepland |
| **7 Uitbreiding van GreenIsland** | Snelwegen, spoor, havens, luchthaven, dorpen, bergen, bossen (PCG + landschapsstreaming) | gepland |
| **8 Voertuigen** | Motoren, fietsen, bussen, trams, metro's, treinen, boten, jachten, helikopters, vliegtuigen | gepland |

Elke fase wordt afgesloten met: compileren, de kerntests (CI op Linux, Windows en macOS), een speltest in de editor, een `stat unit`/Insights-meting op vaste camerastandpunten, en een rapport met wat werkt en wat niet.

## Prestaties (wat al in de opzet zit)
- **Streaming**: World Partition met ruimtelijk geladen chunk-actoren van 400 m (`AGenesisDistrictChunk`), HLOD per cel.
- **Instancing**: één HISM per meshtype per chunk (gebouwen, wegen, stoepen).
- **NPC-simulatie-LOD**: `Population` met vier niveaus (vol, gereduceerd, menigte, abstract), hysterese en vaste budgetten (standaard maximaal 60 volledig en 300 gereduceerd gesimuleerde NPC's).
- **Dynamische resolutie**: richtwaarde 16,67 ms (60 FPS) per profiel. Filmisch rendert op vaste resolutie.
- **Fallbacks per platform**: Nanite, VSM, Lumen en hardware-raytracing worden per GPU gedetecteerd. Ontbrekende functies vallen terug op LOD-meshes, CSM, SSGI/SSR en software-Lumen.
- **Nog te doen**: objectpooling voor voertuigen en NPC's, occlusion-tuning, profileringsscènes, geheugenbudgetten per platform.
