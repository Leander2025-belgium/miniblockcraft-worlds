# 03 · Handmatige stappen (op een pc of Mac met GPU)

Deze stappen kunnen niet vanuit de cloudomgeving gebeuren.

## A. Installatie
1. Installeer de **Epic Games Launcher** en **Unreal Engine 5.7**. Een andere 5.x-versie kan ook: open dan het project en kies *Convert/Switch Engine Version*.
2. Installeer de toolchain:
   - **Windows**: Visual Studio 2022 met *Game development with C++* en de Windows 10/11 SDK.
   - **macOS**: Xcode (de versie die bij UE 5.7 hoort).
3. Installeer `git lfs` en voer eenmaal `git lfs install` uit.

## B. Eerste build
1. Clone de repository en open `metropolis/Metropolis.uproject`. Kies **Yes** wanneer gevraagd wordt om de modules te bouwen.
2. Mislukt de build, open dan het project in de IDE: rechtsklik op het `.uproject`-bestand en kies *Generate project files*. Bouw `MetropolisEditor` (Development Editor) en noteer elke fout.
3. Je kunt ook deze sessie aan je computer koppelen via **Remote Control** in de Claude-desktopapp (Instellingen → Claude Code → Remote Control, map `metropolis` delen). Dan bouw ik zelf, lees ik de fouten en los ik ze op.

## C. Kaart Munkbay_Centraal
1. Maak een nieuw level met *File → New Level → Open World* (World Partition staat dan aan). Sla het op als `Content/Genesis/Maps/Munkbay_Centraal`.
2. Plaats en configureer:
   - **Directional Light**: Movable, tag `Sun`, *Atmosphere Sun Light* aan.
   - Optioneel een tweede **Directional Light** met tag `Moon` (lage intensiteit, *Atmosphere Sun Light Index* 1).
   - **SkyAtmosphere**, **VolumetricCloud**, **ExponentialHeightFog** (Volumetric Fog aan) en een **SkyLight** (Real Time Capture aan).
   - Een **PostProcessVolume** (Unbound), belichting op *Manual* of *Auto Exposure Histogram*, met fysiek correcte waarden.
3. Maak een **Material Parameter Collection** `Content/Genesis/Materials/MPC_GenesisWorld` met de scalars `Wetness`, `Puddles`, `SnowCover`, `Rain`, `CloudCover`, `FogDensity`, `WindSpeed`, `WindGust`, `WindDirection`, `Temperature`, `NightFactor` en `LightningFlash`. Laat weg- en gevelmaterialen die waarden lezen.
4. Plaats een **AGenesisDistrictBuilder** en klik in de Details op **Build District**. De indeling van Munkbay Centraal verschijnt in chunks van 400 m. Wijs daarna per gebouwtype de modulaire meshes toe en bouw opnieuw.
5. Zet een **Player Start** op het stationsplein. Plaats een **Water Body Ocean** (Water-plugin) ten zuiden van het strand en in het jachthavenbekken.

## D. Speler en voertuigen
1. **Speler**: maak een Blueprint-kind van `GenesisCharacter`, met de Manny/Quinn-mesh en een animatie-Blueprint. Stel die in onder *Project Settings → Genesis → Player Character Class*.
2. **Voertuigen**: importeer drie auto's. Gebruik de Vehicle Template (*Add Feature → Vehicle*) of Fab-assets met een geschikte licentie, en noteer ze in `02-licentieregister.md`. Maak van elke auto een Blueprint-kind van `GenesisVehiclePawn` met wielklassen, motorcurve en massa. Zet `VehicleId` en `DisplayName` (bijv. Zenvo City, Zenvo GT, Zenvo Volt).
3. **Interieur**: bouw het stationsgebouw als eerste toegankelijk gebouw. Gebruik `AGenesisDoor` (automatisch) voor de ingangen en `AGenesisElevator` met `AGenesisElevatorButton` voor −1, 0 en +1.

## E. Back-ups
- Plan `Tools/backup.sh` dagelijks in: met cron of launchd op de Mac, met Taakplanner en Git Bash op Windows.
- De editor bewaart elke 10 minuten automatisch (`Config/DefaultEditorPerProjectUserSettings.ini`).
