# METROPOLIS: BEYOND LIMITS — Project Genesis

Een openwereldgame in Unreal Engine 5 op het fictieve eiland **GreenIsland**. De wereld begint bij het district **Munkbay Centraal** in de hoofdstad Munkbay.
Dit is een apart project naast de browsergame TERRANOVA in dezelfde repository. Het gebruikt dezelfde canon (`../greenisland-canon.md`), maar geen code of assets van TERRANOVA.

## Snel starten

| | Windows | macOS (Apple Silicon of Intel) |
|---|---|---|
| 1. Eenmalige setup | `powershell -ExecutionPolicy Bypass -File .\SETUP-WINDOWS.ps1` | `./SETUP-MAC.sh` |
| 2. Los spel bouwen (optioneel) | `powershell -ExecutionPolicy Bypass -File .\BUILD-WINDOWS.ps1` | `./BUILD-MAC.sh` |
| 3. Spelen | dubbelklik `START-GAME-WINDOWS.bat` | dubbelklik `START-GAME-MAC.command` |

De setup controleert hardware, toolchain (Visual Studio 2022 of Xcode), git + LFS, Python en Unreal Engine 5.7. Hij zoekt de engine via `UE_ROOT`, de installatielijst van de Epic-launcher, het register (Windows) en de standaardmappen. Daarna:
1. draait hij de kerntests en de broncodecontrole;
2. downloadt hij de CC0-assets en registreert hun licenties;
3. bouwt hij de editor;
4. laat hij de editor via Unreal Python de materialen, de kaart en de procedurele stad aanmaken (`Tools/Editor/genesis_setup.py`).

Elke stap meldt **OK / LET OP / FOUT** met wat je moet doen, en een samenvatting sluit af. Wat je daarna nog met de hand moet doen, staat in `Docs/03-handmatige-stappen.md`.

> **Belangrijk:** de Unreal-laag (≈5.200 regels C++) en het editorscript zijn nog **nooit** door Unreal Engine gecompileerd of uitgevoerd: in de ontwikkelomgeving is geen engine en geen GPU (`Docs/00-omgevingscontrole.md`). Reken bij de eerste build op compilatiefouten. De setup toont de eerste foutregels en bewaart het volledige log in `Saved/build-editor.log`.

## Stand van zaken (eerlijk overzicht, 26 december 2026)

### ✅ Werkt en is getest (zonder Unreal)
**`GenesisCore`** is de motorvrije C++20-kern: 17 modules, ±11.600 regels. Hij wordt getest met 55 testgevallen en ±353.000 controles. De tests draaien met clang 18 en met gcc 13 met AddressSanitizer en UBSan, en in de CI ook met MSVC en Apple Clang.

| Systeem | Wat de tests aantonen |
|---|---|
| Tijd, zon, weer | NOAA-zonnestand (referentiewaarden), 8 weertypes, seizoenen, natte wegen, sneeuw, ijzel, bliksem, effecten op grip en verkeer |
| Wijk Munkbay Centraal | 2,4 × 2 km, 301 bouwblokken, 1.779 kavels, 73 km weg |
| Procedurele architectuur | unieke gebouwen per kavel (gevels, ramen, daken, stijlen); gesloten schillen voor gebouwen zonder interieur |
| Interieurs | 42 van 49 toegankelijke gebouwen krijgen een volledig interieur: kamers, deuren, trappen, lift, meubels. Elke kamer is bereikbaar en meubels blokkeren geen doorgang. De andere 7 krijgen een gesloten schil, dus geen onzichtbare muren. |
| Verkeer | 450 auto's en 700 voetgangers in 10 minuten simulatie: 0 roodlichtovertredingen, 0 conflicten op kruispunten, minimale volgafstand 1,99 m. Er ontstaan files (wachtrij tot 11) en voertuigen rijden om (74×). Geen agent verdwijnt of loopt door obstakels. |
| OV en Munkbay Centraal | 22 lijnen en 3.465 ritten per dag, conflictvrij over de perrons verdeeld. 3D-indeling: hal van 110 × 326 m, 30 sporen (+1), 10 tramsporen en 15 bushaltes (0), 10 metroperrons (−1), 40 roltrappen, 20 trappen, 20 liften, 25 vertrekborden. Elk perron is binnen 4 min te voet en drempelvrij bereikbaar. Voertuigen remmen het perron in, openen de deuren en vertrekken. Instappen en een retourrit plannen werkt. |
| Voertuigen | versnellingsbak en koppelkromme, schade per zone, verlichting met automatische koplampen, knipperlichten, grip per weer en ondergrond, brandstof, spiegels, dashboard |
| Gameplay | geld (ViridCoin), winkels, woningen kopen, auto's kopen, banen (o.a. taxi), missies, boetes, politie met sterren en achtervolging, smartphone-gegevens, GPS-route, wereldkaart |
| Totaal in één runtime | `CityRuntime` bundelt stad, verkeer, station en gameplay. Een volledige taxirit (aannemen, rijden, betaald worden) en een snelheidsboete zijn end-to-end getest. |
| Opslag, profielen | opslagformaat met CRC, versies en migratie; 5 grafische profielen (Laag–Filmisch) met fallbacks per GPU en platform |

**Tooling**, getest zonder Unreal:
- `Tools/validate_unreal_source.py`: statische controle van de Unreal-code. Ingebouwde fouten worden gevonden; de huidige code geeft 0 meldingen.
- `Tools/assets/fetch_assets.py`: CC0-downloader, getest tegen een nagebootste API (5 tests).
- `Tools/Editor/genesis_setup.py`: getest met een nagebootste `unreal`-module (6 tests).
- De zes setup-, build- en startscripts: getest tegen een nagebootste engine (32 checks, met bash 5 en PowerShell 7 op Linux).

### 🟡 Geschreven, nooit door Unreal gecompileerd of uitgevoerd
- **Unreal-laag `MetropolisGame`**:
  - wereld-subsystem (zon, maan, mist, materiaalparameters, neerslag, donder);
  - speler (lopen, rennen, klimmen, zwemmen, eerste/derde persoon);
  - Chaos-voertuig met de systemen hierboven;
  - `UGenesisCitySubsystem`, dat de stadsruntime aan de wereld koppelt;
  - verkeer en voetgangers als instanced meshes met botsingsproxy's;
  - procedurele gebouwen met interieur, deuren en liften;
  - Munkbay Centraal in 3D met rijdende roltrappen, liften, borden en instapbare treinen, metro's, trams en bussen;
  - smartphone (kaart, zoeken, bank, berichten, werk, auto's, wonen, OV) en HUD (sterren, doel, GPS-aanwijzing, dashboard).
- **Editorautomatisering** (`Tools/Editor/genesis_setup.py`): Material Parameter Collection, 5 mastermaterialen waarvan de parameternamen overeenkomen met de C++, import van CC0-texturen, Open World-kaart, procedurele stad.
- **Echte downloads**: Poly Haven en ambientCG zijn vanuit de ontwikkelomgeving niet bereikbaar.
- **Scripts op echte Windows/Mac**: de CI draait ze op Windows- en macOS-runners (zie onder), maar zonder Unreal Engine daar.

### ❌ Ontbreekt nog
- Een geslaagde Unreal-build, gerenderde beelden en FPS-metingen.
- **Echte 3D-assets**:
  - Verkeer gebruikt voorlopig blokken en cilinders als vorm; voetgangers hebben geen animatie.
  - Gevels hebben een effen kleur per gebouw; de geïmporteerde CC0-texturen zijn nog niet in de gevelmaterialen gekoppeld.
  - Er is geen speler- of automesh.
- **Geluid**: er is nog geen enkel gelicentieerd geluidsbestand. De motorgeluidparameters worden wel berekend.
- **Visuals van verkeerslichten**: de logica bestaat, de lampen in de wereld nog niet.
- **Andere stations**: alleen Munkbay Centraal bestaat in 3D. Een retourrit zet de speler terug in Centraal en zet de klok vooruit.
- **Rest van GreenIsland**: snelwegen, haven, luchthaven, andere steden. Ook boten, vliegtuigen en helikopters ontbreken.

## Besturing

| Actie | Toetsenbord en muis | Gamepad |
|---|---|---|
| Lopen / rennen | WASD / Shift | linkerstick / L3 |
| Springen, klimmen op een rand | Spatie | A |
| Hurken | C | B |
| Interactie (deur, lift, voorwerp, instappen in OV) | E | X |
| Instappen / uitstappen auto | F | Y |
| Camera eerste/derde persoon | V | R3 |
| Gas / remmen en achteruit / sturen | W / S / A–D | RT / LT / linkerstick |
| Handrem | Spatie | B |
| Koplampen (auto, aan, uit) / grootlicht | L / H | — |
| Richtingaanwijzer links / rechts / alarmlichten | Q / E / X | D-pad links / rechts / onder |
| Smartphone | Tab | D-pad boven |
| Menu / snel opslaan | Esc / F5 | Start |

## Tests

```bash
Tools/run-core-tests.sh                 # GenesisCore (of --sanitize voor ASan/UBSan)
```

```bash
python3 Tools/validate_unreal_source.py # statische controle van de Unreal-code
```

```bash
python3 Tools/assets/test_fetch_assets.py
```

```bash
python3 Tools/Editor/test_genesis_setup.py
```

```bash
Tools/scripts/test_scripts.sh           # de zes scripts tegen een nagebootste engine
```

CI:
- `.github/workflows/genesis-core.yml`: de kerntests op Linux (GCC), Windows (MSVC) en macOS (Apple Clang).
- `.github/workflows/genesis-tools.yml`: de tooling op Linux. Daarnaast draait hij de Mac-scripts met de systeem-bash 3.2 van macOS, en `SETUP-WINDOWS.ps1` met Windows PowerShell 5.1 op een echte Windows-runner.

## Documentatie
- `Docs/00-omgevingscontrole.md`: hardware, software, wat hier kan en wat niet.
- `Docs/01-technisch-plan.md`: architectuur, wereldconventie, fasen, prestatieaanpak.
- `Docs/02-licentieregister.md`: verplichte registratie van elk extern asset (en `02b`, gegenereerd door de downloader).
- `Docs/03-handmatige-stappen.md`: wat de scripts niet kunnen en wat je zelf in de editor moet doen.
