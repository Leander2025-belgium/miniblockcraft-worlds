# METROPOLIS: BEYOND LIMITS — Project Genesis

Een openwereldgame in Unreal Engine 5, op het fictieve eiland **GreenIsland**. De wereld begint bij het district **Munkbay Centraal** in de hoofdstad Munkbay.
Dit is een apart project naast de browsergame TERRANOVA in dezelfde repository. Het gebruikt dezelfde canon (`../greenisland-canon.md`), maar geen code of assets van TERRANOVA.

## Stand van zaken (eerlijk overzicht, 10 december 2026)

| Status | Onderdeel |
|---|---|
| ✅ **Werkt en is getest** | `GenesisCore` (C++20, motorvrij): kalender en zonnestand (NOAA, gecontroleerd met referentiewaarden voor Brussel); weer met 8 weertypes, seizoenen, temperatuur, wind, mist, zicht, natte wegen, plassen, sneeuwdek, ijzel, bliksem met donder, koppeling voor externe weerdata en effecten op grip, verkeer en voetgangers; verkeerslichten met conflictmodel en veiligheidstest; Munkbay Centraal (30/10/15/10 perrons op +1/0/0/−1) met 22 lijnen, 3.465 ritten per dag en conflictvrije perrontoewijzing; NPC-dagritme met simulatie-LOD; ViridCoin-economie; opslagformaat met CRC, versies en migratie; 5 grafische profielen met fallbacks; wijkindeling van Munkbay Centraal (2,4 × 2 km, 301 bouwblokken, 1.779 kavels, 73 km weg, 46 kantoortorens tot 356 m, 50 gebouwen met interieur). |
| 🟡 **Geschreven, nooit gecompileerd** | Unreal-laag `MetropolisGame`: zon, maan, mist, materiaalparameters, neerslag en donder; grafische profielen; opslaan en laden; personage (lopen, rennen, springen, hurken, zwemmen, klimmen op randen, trappen, eerste en derde persoon, interactie, inventaris, kleding, gezondheid en uithoudingsvermogen); Chaos-voertuig (in- en uitstappen, eerste en derde persoon, lichten, schade, motorgeluid, grip per weer); deuren, liften en oppakbare voorwerpen; hoofdmenu en HUD in Slate; wijkbouwer met streamingchunks. |
| ❌ **Ontbreekt nog** | Een Unreal-build, de kaart, alle 3D-assets, animaties en geluiden, voetgangers en verkeer in de wereld, rijdend OV, missies, smartphone, wereldkaart, de rest van GreenIsland, en prestatiemetingen. Zie `Docs/01-technisch-plan.md` (fasen 2–8). |

Er zijn geen beelden of FPS-cijfers, want er is nog niets gerenderd: in de ontwikkelomgeving is geen GPU en geen Unreal Engine beschikbaar (`Docs/00-omgevingscontrole.md`).

## Snel aan de slag
- **Kerntests** (Linux, macOS of Windows met CMake):
  ```bash
  Tools/run-core-tests.sh            # of: Tools/run-core-tests.sh --sanitize
  ```
  De CI (`.github/workflows/genesis-core.yml`) draait dezelfde tests op Linux (GCC), Windows (MSVC) en macOS (Apple Clang).
- **Unreal**: open `Metropolis.uproject` met UE 5.7 en volg `Docs/03-handmatige-stappen.md`.

## Besturing (te voet / in een voertuig)

| Actie | Toetsenbord en muis | Gamepad |
|---|---|---|
| Lopen / rennen | WASD / Shift | linkerstick / L3 |
| Springen, klimmen op een rand | Spatie | A |
| Hurken | C | B |
| Interactie (deur, lift, voorwerp) | E | X |
| Instappen / uitstappen | F | Y |
| Camera eerste/derde persoon | V | R3 |
| Gas / remmen en achteruit / sturen | W / S / A–D | RT / LT / linkerstick |
| Handrem / koplampen (auto, aan, uit) | Spatie / L | B |
| Menu / snel opslaan | Esc / F5 | Start |

## Documentatie
- `Docs/00-omgevingscontrole.md`: hardware, software, wat hier kan en wat niet.
- `Docs/01-technisch-plan.md`: architectuur, wereldconventie, fasen, prestatieaanpak.
- `Docs/02-licentieregister.md`: verplichte registratie van elk extern asset.
- `Docs/03-handmatige-stappen.md`: installatie, eerste build, kaart, speler, voertuigen, back-ups.
