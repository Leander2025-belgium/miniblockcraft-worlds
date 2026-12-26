# 02 · Licentieregister

Elk extern asset dat in `Content/` komt, krijgt hier een regel **vóór** de commit. Niet-geregistreerde assets worden verwijderd.
Geen materiaal uit bestaande games (modellen, texturen, geluiden, muziek, logo's, voertuigmerken).

| Asset / map | Bron | Licentie | Gebruiksvoorwaarden | Toegevoegd door, datum |
|---|---|---|---|---|
| Alle C++-code in `Source/` | Eigen werk | Eigendom van het project | — | Project Genesis, 2026-12-10 |
| `/Engine/BasicShapes/Cube` (indelingslaag van de wijkbouwer) | Unreal Engine | Unreal Engine EULA | Alleen binnen Unreal-projecten | Project Genesis, 2026-12-10 |

## Automatisch gedownloade CC0-assets
`Tools/assets/fetch_assets.py` legt elk gedownload asset vast in `Docs/assets-lock.json` (id, URL, checksum, auteurs, licentie) en schrijft daaruit `Docs/02b-gedownloade-assets.md`. Commit beide samen met de geïmporteerde assets. Het manifest (`Tools/assets/asset_manifest.json`) laat alleen CC0-1.0 toe. Op het moment van schrijven is er nog niets gedownload: de bronhosts zijn vanuit de ontwikkelomgeving niet bereikbaar.

## Toegestane bronnen (na controle per asset)
- **Fab / Quixel Megascans**: gratis binnen Unreal Engine-projecten volgens de Fab Standard License. Leg per pakket de licentie vast.
- **Epic-voorbeeldcontent**: City Sample, Vehicle Template en de Manny/Quinn-personages, onder de UE EULA.
- **CC0**: o.a. Poly Haven (HDRI's, texturen, modellen) en ambientCG.
- **Audio**: eigen opnames of CC0/CC-BY. Noteer bij CC-BY de naamsvermelding.

## Fictieve merken
Zenvo (auto's), GreenAir, GNMI, ViridCoin en Greenline zijn fictieve merken uit de canon van Greenisland. Ontwerp logo's en voertuigvormen zelf; kopieer geen bestaande merken.
