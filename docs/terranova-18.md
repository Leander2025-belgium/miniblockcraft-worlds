# TERRANOVA 18.0 — The Real World Revolution (ronde 1: audit, hybride renderer, Megatower Plaza)

Deze ronde behandelt **stap 1 tot 3** van de opdracht: de audit, de hybride renderer en Megatower Plaza als eerste
realistische referentiegebied. Stappen 4–9 (Grand Boulevard, Galleria, Grand Central, de toren zelf, voertuigen,
NPC's, natuur elders, immersie, performance en tests) zijn **nog niet gedaan**; zie de lijst onderaan.

Branch: `terranova-18` (niet samengevoegd met `main`).

## 1. Audit van de renderer (vertrekpunt 17.0)

| Onderdeel | Hoe het werkt | Beperking voor realisme |
|---|---|---|
| Wereldgeometrie | Greedy mesher (`js/mesher.js`), chunks van 16×16, vloeiende bovenkanten voor terrein | Alles is op een raster van 1 m: geen afrondingen, geen dunne objecten |
| Materialen | Eén `ShaderMaterial` (`js/game.js`) met een textuuratlas van 16 px per blok, materiaalklasse en ruwheid per tegel (17.0) | Textuurdetail per vierkante meter is laag; één materiaal per blok |
| Licht | Zon + hemel + GGX-glans + omgevingsweerspiegeling, eigen schaduwkaart (laag 1), gedeelde tonemapping | Geen puntlichten buiten vaste "lichtdozen"; lantaarns verlichten de grond niet |
| Objecten | Bomen, banken, lampen en plantenbakken zijn voxels | Blokvormig |
| Opslag | Tegels uit generatoren, bewerkte tegels als volledige voxelkopie | Elke wijziging aan de generator moet savegames respecteren |

**Conclusie:** de engine niet vervangen (dat zou de bouwmodus, botsing, opslag en alle werelden raken), maar er een
**hybride laag** bovenop leggen: de voxels blijven de waarheid voor opslag, botsing en bouwen, en per gebied komt
er realistische geometrie met eigen materialen bij die de voxels in de weergave vervangt.

## 2. Hybride renderer (`js/realism/`)

- **`pbr.js`** — één fysisch gebaseerd materiaal voor alle realistische geometrie. Het **deelt de uniforms van de
  wereldshader** (zon, hemel, mist, schaduwkaart, natheid, sneeuw, tijd, grafisch niveau), rekent op dezelfde manier
  (zelfde omgevingsweerspiegeling, GGX, tonemapping) zodat er geen naad in licht of kleur ontstaat tussen voxel en
  object. Materiaal per hoekpunt (`aM` = id + ruwheid), details procedureel in de shader: natuursteen met voegen en
  korrel, asfalt, beton, metaal, schors, bladeren (met doorschijnend licht en wind), water, hout, aarde, gietijzer,
  waterstralen. Lantaarns geven 's nachts echte lichtplassen (12 dichtstbijzijnde, afstand², kegel naar beneden).
  Nat weer: donkerder en gladder, plassen in voegen. Sneeuw op bovenkanten. **Geen fototexturen**: alles is eigen,
  procedureel werk (ook de bladtextuur, getekend op een canvas) — geen licentiekwesties.
- **`geom.js`** — procedurele geometrie: afgeschuinde blokken (licht op de randen), draaiprofielen, buizen langs een
  pad, bladkaarten.
- **`trees.js`** — drie loofboomsoorten (plataan, linde, gleditsia): gebogen stam, vertakte takken, kruin van
  bladtrossen met gebogen normalen; een onzichtbare schaduwvorm per tros geeft een gevlekte schaduw.
- **Verbergen zonder de wereld te veranderen** — `game.js` zet bij het meshen van een chunk de voxels die de laag
  vervangt **even op 0 en daarna terug** (`realHide`). Wereldgegevens, savegames, botsing en bouwmodus blijven
  ongewijzigd; gecontroleerd met een checksum vóór/na (test hieronder).
- **Aan/uit**: instelling *Realistische laag* (standaard aan). Uit = exact het oude beeld.

## 3. Megatower Plaza (`js/realism/plaza-data.js`, `plaza.js`)

Alles wordt afgeleid van de voxelgenerator (`columnInfo` in `js/megacity.js`), zodat de laag op de voxels ligt waar
de speler op loopt:

- natuurstenen bestrating: gepolijste platen van 1,2 m op het voorplein, granietplaten 1,5 × 0,75 m in halfsteens
  verband met basaltbanden langs de bomenrijen, concentrische kasseiringen rond de fontein (± 116.000 m²);
- asfalt, markering en betonnen banden op de garage-oprit;
- doorlopende betonnen plantenbakken met heesters (de voxels waren een stippelpatroon);
- **255 bomen** (de 2 voxelbomen van de generator op exact dezelfde plek + een raster van 18 m), met boomroosters;
- **78 lantaarns** met lichtplassen, **31 banken** van graniet en hardhout;
- een fontein met granieten rand, bewegend water met kringen, twee schalen, een middenstraal en 16 boogstralen.

Botsing: lantaarnpalen, extra stammen, banken en de doorlopende plantenbakken zijn vast (via `MegaView.solid`).

## 4. Tests

- `tools/check-plaza18.mjs` (in `tests/run-all.mjs`): indeling volgt de generator, verbergen raakt alleen de bedoelde
  blokken en laat geen overlappende voxels achter, generator en tegels ongewijzigd, botsing, geometrie zonder NaN en
  met genormaliseerde normalen, driehoeken per boom binnen budget.
- `tests/browser/plaza18.cjs`: in het echte spel — shaders compileren (dag en nacht), voxels van een pleintegel
  identiek na meshen met masker, botsing, aan/uit via de instelling, schaduwwerpers.
- `tests/browser/bench.cjs` kreeg de scènes `p18-*` (profiel `PLAZA=1`: normaal, schaduwen aan, korte zichtafstand).

## 5. Schermafdrukken vóór / na

Zelfde camera, uur en profiel; *vóór* = commit `cc6c8af` (17.0, `main`), *na* = deze branch.
Gemaakt in headless Chromium met **SwiftShader (softwarerendering, geen GPU)**.

| Scène | Vóór (17.0) | Na (18.0) |
|---|---|---|
| p18-plein | ![](terranova-18/voor/p18-plein.png) | ![](terranova-18/na/p18-plein.png) |
| p18-laan | ![](terranova-18/voor/p18-laan.png) | ![](terranova-18/na/p18-laan.png) |
| p18-fontein | ![](terranova-18/voor/p18-fontein.png) | ![](terranova-18/na/p18-fontein.png) |
| p18-bank | ![](terranova-18/voor/p18-bank.png) | ![](terranova-18/na/p18-bank.png) |
| p18-lucht | ![](terranova-18/voor/p18-lucht.png) | ![](terranova-18/na/p18-lucht.png) |
| p18-nacht | ![](terranova-18/voor/p18-nacht.png) | ![](terranova-18/na/p18-nacht.png) |

Let op: in de *na*-reeks was de omgeving bij het nemen van de foto nog niet overal klaar met laden (zie §6); verre
voxelgebouwen kunnen daardoor grover of onvolledig zijn. Het plein zelf is volledig.

## 6. Prestaties — eerlijk

Alle cijfers komen uit **SwiftShader (CPU-rendering, geen GPU)**. Ze zeggen niets over een echte grafische kaart of
telefoon, alleen iets over de verhouding vóór/na op deze machine. **Een meting op echte hardware is niet gebeurd.**

**A/B in één sessie** (zelfde camera `p18-bank`, alles geladen, profiel normaal + schaduwen, laag uit → aan via de
instelling) — de eerlijkste vergelijking:

| | laag uit | laag aan |
|---|---|---|
| mediaan frametijd | 2.293 ms | 3.416 ms (± 1,5×) |
| driehoeken | 2,28 M | 2,78 M |
| tekenopdrachten | 1.587 | 1.614 |
| JS-geheugen | 320 MB | 324 MB |

Daarna zijn de bomen verder verlicht (detailmodel tot 100 m i.p.v. 160 m), de shader goedkoper gemaakt en wordt de
bestrating eerst getekend; die laatste wijzigingen zijn **niet** opnieuw in een A/B gemeten.

**Aparte runs vóór (commit `cc6c8af`) en na** (`tests/browser/bench.cjs`, `PLAZA=1`):

| Scène | mediaan ms vóór → na | driehoeken (k) | tekenopdr. | geheugen MB | omgeving klaar |
|---|---|---|---|---|---|
| p18-plein | 1193.2 → 2316.3 | 1496 → 936 | 1057 → 600 | 279 → 403 | nee → nee |
| p18-laan | 1439.4 → 5975.5 | 1551 → 1327 | 1163 → 848 | 291 → 462 | ja → nee |
| p18-fontein | 1559.6 → 176.8 | 1912 → 1038 | 1367 → 749 | 378 → 618 | ja → nee |
| p18-bank | 1568.8 → 4454.3 | 1592 → 2269 | 1215 → 1501 | 342 → 604 | ja → nee |
| p18-lucht | 2527.9 → 4329.7 | 3188 → 2762 | 2222 → 1859 | 412 → 640 | ja → nee |
| p18-nacht | 942.8 → 4060.3 | 1273 → 1350 | 992 → 1005 | 395 → 646 | ja → nee |

De aparte runs zijn ongunstiger dan de A/B: het spel meshed maximaal ± 12 ms per beeld, dus bij tragere beelden in
SwiftShader laadt ook de omgeving trager, en binnen de 5 minuten van de meting raakte de *na*-run niet klaar (meer
chunks en voertuigen in beeld, meer geheugen). Op een echte GPU zijn beelden veel korter en speelt dat veel minder,
maar dat is **niet gemeten**. Conclusie: de realistische laag kost merkbaar rekenwerk; verdere optimalisatie (minder
bomen dichtbij, eenvoudiger bladeren, instelbare dichtheid) hoort bij stap 8.

Opbouw van de laag bij het laden: ± 0,2–0,3 s (plein-indeling, geometrie, bomen).

## 7. Nog niet gedaan (stap 4–9)

- Grand Boulevard, Galleria, Grand Central en de toren zelf in de nieuwe stijl (de gevels zijn nog voxels).
- Voertuigen, NPC's, natuur buiten het plein, immersie (geluid/regen op de nieuwe oppervlakken).
- Verdere performance: geen afstands-LOD voor de bomen (alle 255 met volledig detail zodra het plein in zicht is),
  geen echte puntlichten op voxels (de lantaarns verlichten alleen de realistische laag, niet de voxelgevels).
- Bouwmodus op het plein: een geplaatst blok is zichtbaar en botst; een weggehaalde tegel van de bestrating blijft in
  de realistische laag getekend (de laag wordt niet opnieuw opgebouwd na een bewerking).
- Meting op een echte GPU of telefoon: niet gebeurd. Gebruik in het spel *📊 Prestatietest op dit toestel*.
