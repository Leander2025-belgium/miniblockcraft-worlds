# 01 · Technisch ontwikkelingsplan — METROPOLIS: BEYOND LIMITS

## Architectuur

```
metropolis/
├─ SETUP-/BUILD-/START-GAME-*    setup, build en start voor Windows (.ps1/.bat) en macOS (.sh/.command)
├─ Metropolis.uproject           UE 5.7-project (Windows + macOS), plugins: EnhancedInput, ChaosVehicles, Niagara, Water, ProceduralMeshComponent, PythonScriptPlugin, EditorScriptingUtilities
├─ Config/                       renderer (Lumen, Nanite, VSM, DX12 SM6 + SM5-fallback, Metal), input, autosave, projectinstellingen
├─ Source/
│  ├─ GenesisCore/               motorvrije simulatiekern (C++20, alleen std) — ook als UE-module
│  │  ├─ Public/Genesis/*.h      WorldClock, Weather, TrafficSignal, Transit, Population, Economy, SaveArchive, GraphicsProfiles, District,
│  │  │                          Architecture, Interior, Traffic, VehicleSystems, Gameplay, StationLayout, CityRuntime
│  │  └─ Private/*.cpp
│  └─ MetropolisGame/            Unreal-laag: subsystems (wereld, stad, grafisch, invoer), speler, voertuigen, gebouwen, station, verkeer, telefoon, HUD
├─ Tests/Core/                   standalone CMake-build + 55 testgevallen
├─ Content/Genesis/              assets (Git LFS), per soort: Maps, Materials, Vehicles, Characters, Audio, Interiors, Environment
├─ Docs/                         plan, omgevingscontrole, licentieregister, handmatige stappen
└─ Tools/                        kerntests, broncodecontrole, assets/ (CC0-downloader), Editor/ (Unreal Python), scripts/ (helpers + scripttests), backup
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
| **2 Levende stad (kern)** | Procedurele architectuur, interieurs, verkeer met files en omrijden, voertuigsystemen, gameplay (geld, banen, missies, politie, telefoon, GPS, kaart), Munkbay Centraal in 3D met roltrappen, liften, borden en instapbare voertuigen, `CityRuntime` | **klaar en getest** (55 testgevallen) |
| **2b Unreal-laag voor de levende stad** | Stads-subsystem, verkeersactor, gebouwactor, stationactor, voertuigsystemen, telefoon, HUD, wijkbouwer-knop; setupscripts, editorautomatisering, assetdownloader | **geschreven, niet gecompileerd**; scripts en tooling getest zonder engine |
| **3 Eerste build** | UE 5.7 op Windows/Mac: compileren, fouten oplossen, editorscript draaien, HLOD's bouwen, eerste speltest en meting | **volgende stap**, vraagt een machine met Unreal Engine |
| **4 Assets** | Voertuig- en personagemeshes, animatie (Mass Crowd), gevelmaterialen met de CC0-texturen, verkeerslichten, geluid (gelicentieerd) | gepland |
| **5 Uitbreiding van GreenIsland** | Snelwegen, spoor, havens, luchthaven, dorpen, bergen, bossen (PCG + landschapsstreaming); meer stations in 3D | gepland |
| **6 Voertuigen** | Motoren, fietsen, boten, jachten, helikopters, vliegtuigen; OV-voertuigen als bestuurbare Chaos-voertuigen | gepland |

Elke fase wordt afgesloten met: compileren, de kerntests (CI op Linux, Windows en macOS), een speltest in de editor, een `stat unit`/Insights-meting op vaste camerastandpunten, en een rapport met wat werkt en wat niet.

## Prestaties (wat al in de opzet zit)
- **Streaming**: World Partition met ruimtelijk geladen chunk-actoren van 400 m (`AGenesisDistrictChunk`), HLOD per cel.
- **Instancing**: één HISM per meshtype per chunk (wegen, stoepen); verkeer en voetgangers als één instanced laag per soort, bijgewerkt met batch-transforms; voertuigen buiten 600 m worden ingeklapt.
- **Gebouwen**: elk gebouw een eigen actor (World Partition streamt ze per cel) met een detail- en een verre mesh; het detail wisselt op 250 m.
- **NPC-simulatie-LOD**: `Population` met vier niveaus (vol, gereduceerd, menigte, abstract), hysterese en vaste budgetten (standaard maximaal 60 volledig en 300 gereduceerd gesimuleerde NPC's).
- **Dynamische resolutie**: richtwaarde 16,67 ms (60 FPS) per profiel. Filmisch rendert op vaste resolutie.
- **Fallbacks per platform**: Nanite, VSM, Lumen en hardware-raytracing worden per GPU gedetecteerd. Ontbrekende functies vallen terug op LOD-meshes, CSM, SSGI/SSR en software-Lumen.
- **Nog te doen**: objectpooling voor voertuigen en NPC's, occlusion-tuning, profileringsscènes, geheugenbudgetten per platform.
