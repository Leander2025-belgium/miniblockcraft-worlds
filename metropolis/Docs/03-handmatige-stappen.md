# 03 · Handmatige stappen (op een pc of Mac met GPU)

De scripts automatiseren wat zonder menselijke keuzes kan. Wat overblijft, staat hieronder, in volgorde.
De Unreal-code en het editorscript zijn **nog nooit door Unreal Engine gecompileerd of uitgevoerd**. Stap B is daarom het echte begin.

## A. Installatie (eenmalig)
1. Installeer de **Epic Games Launcher** en daarin **Unreal Engine 5.7**. Een andere 5.x kan ook: rechtsklik op `Metropolis.uproject` en kies *Switch Unreal Engine version*. De setup waarschuwt bij een andere versie.
2. Installeer de toolchain:
   - **Windows**: Visual Studio 2022 met *Game development with C++* en een Windows 10/11 SDK.
   - **macOS**: Xcode (de versie die bij UE 5.7 hoort). Open Xcode één keer en voer `sudo xcode-select -s /Applications/Xcode.app` uit.
3. Installeer **git-lfs** en **Python 3.9+**:
   - Windows: `winget install GitHub.GitLFS Python.Python.3.12`
   - Mac: `brew install git-lfs python`
4. Optioneel: **cmake**, dan draait de setup ook de kerntests.

## B. Setup en eerste build
1. Draai `SETUP-WINDOWS.ps1` of `./SETUP-MAC.sh` (zie README).
2. **Mislukt de build van `MetropolisEditor`?** Dat is te verwachten bij de eerste keer.
   - De setup toont de eerste foutregels; het volledige log staat in `Saved/build-editor.log`.
   - Los de fouten op in de IDE (rechtsklik `.uproject` → *Generate project files*) en draai daarna `BUILD-WINDOWS.ps1 -EditorOnly` of `./BUILD-MAC.sh --editor-only`.
   - Je kunt deze Claude-sessie ook aan je computer koppelen: Claude-desktopapp → Instellingen → Claude Code → Remote Control, en deel de map `metropolis`. Dan bouw ik zelf, lees ik de fouten en los ik ze op.
3. **Faalt de editorautomatisering?**
   - Bekijk `Saved/genesis_setup_report.txt` (OK/FAILED per stap) en `Saved/editor-automation.log`.
   - Het script kun je ook in de editor draaien: *Tools → Execute Python Script → `Tools/Editor/genesis_setup.py`*.
   - Met `GENESIS_REBUILD=1` maakt het bestaande assets opnieuw aan.

## C. Kaart afwerken (na een geslaagde automatisering)
Het script maakt `Content/Genesis/Maps/Munkbay_Centraal` aan vanuit het Open World-sjabloon. Daarin zitten al World Partition, SkyAtmosphere, VolumetricCloud, ExponentialHeightFog, SkyLight en een zon met tag `Sun`. Het script plaatst ook de wijkbouwer en laat `BuildProceduralCity` draaien. Nog te doen:
1. Controleer de zon: *Movable* en *Atmosphere Sun Light*. Voeg eventueel een tweede Directional Light met tag `Moon` toe.
2. Voeg een **PostProcessVolume** toe (Unbound) met *Auto Exposure Histogram*.
3. Plaats een **Water Body Ocean** (Water-plugin) ten zuiden van het strand en in de jachthaven.
4. Bouw de HLOD's: *Build → Build HLODs*. Bouw daarna de *World Partition Minimap*. Zonder HLOD's laadt de stad in de verte niet.
5. Zet de **Player Start** op het stationsplein. Het script plaatst hem op (0, 0); de stationsingang ligt elders.

## D. Assets en materialen
1. **CC0-texturen**: `Tools/assets/fetch_assets.py` downloadt ze naar `AssetSource/` en schrijft de lock en `02b-gedownloade-assets.md`. Het editorscript importeert ze naar `Content/Genesis/Textures/`. Ze zijn **nog niet** in de mastermaterialen gekoppeld. Maak per gevelstijl een Material Instance of breid `M_GenesisFacade` uit met texture-parameters. Houd daarbij de parameters `Tint`, `Roughness` en `Reflectivity`: de C++ zet die per gebouw.
2. **Verkeer en voetgangers**: zet in `AGenesisTrafficActor` per voertuigsoort een echte mesh. Gebruik de Vehicle Template of Fab-assets met een passende licentie, en registreer elk asset in `02-licentieregister.md`. Voor voetgangers is een animatiesysteem nodig: Mass Crowd of skeletal meshes met een eigen animatie-instancing. Tot dan zijn het blokken en cilinders.
3. **Materiaal voor verkeer**: `M_GenesisTraffic` leest `PerInstanceCustomData` 0 (rem), 1 (richtingaanwijzer) en 2 (kleur). Wijs het toe aan `VehicleMaterial`.
4. **Speler**: maak een Blueprint-kind van `GenesisCharacter` met de Manny/Quinn-mesh en een animatie-Blueprint. Stel die in onder *Project Settings → Genesis → Player Character Class*.
5. **Auto's**: maak per auto een Blueprint-kind van `GenesisVehiclePawn` met mesh, wielklassen en `VehicleSystems.SpecId` (bv. `zenvo_city`).
   - De component zet massa, versnellingen en motorkromme bij `BeginPlay` op de Chaos-beweging. Wielstraal, vering en ophanging stel je per Blueprint af.
   - Het lichtmateriaal `M_GenesisVehicle` leest de vertexkleuren van de mesh: R voor koplampen, G voor achterlichten, B voor richtingaanwijzers. Schilder die in je 3D-pakket.
   - **Spiegels**: de SceneCaptures schrijven naar render targets. Het spiegelmateriaal moet de U-coördinaat spiegelen (1 − U).
6. **Geluid**: er is nog geen enkel geluidsbestand. Gebruik eigen opnames of CC0/CC-BY-geluid, registreer het, en koppel het motorgeluid aan de waarden van `ComputeAudio`.

## E. Bekende beperkingen die je in het spel zult zien
- Verkeerslichten werken in de simulatie (auto's stoppen), maar er staan nog geen lampen in de wereld.
- Alleen Munkbay Centraal bestaat in 3D. Een OV-rit naar elders verloopt als retourrit: de klok springt vooruit en je staat weer in Centraal.
- Bussen rijden in de simulatie de perrons in, maar de toerit van het busstation is niet gemodelleerd: bussen verschijnen aan het perron.
- Politie-eenheden zijn instanced vormen die de simulatie volgen, geen Chaos-voertuigen.
- Een op prestaties afgestemde configuratie bestaat nog niet. Meet met `stat unit`, `stat gpu` en Unreal Insights, en vul daarna `Docs/01-technisch-plan.md` aan.

## F. Back-ups
- Plan `Tools/backup.sh` dagelijks in: met cron of launchd op de Mac, met Taakplanner en Git Bash op Windows.
- De editor bewaart elke 10 minuten automatisch (`Config/DefaultEditorPerProjectUserSettings.ini`).

## G. Merknaam
"Zenvo" is in de canon het automerk van GreenIsland. Er bestaat echter een echte Deense autofabrikant, **Zenvo Automotive**. Laat vóór publicatie een merkenrechtelijke controle doen, of kies een andere naam: die staat op één plek in `VehicleSystems.cpp` (`StandardFleet`).
