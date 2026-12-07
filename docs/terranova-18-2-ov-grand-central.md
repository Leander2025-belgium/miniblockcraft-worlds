# TERRANOVA 18.2 — tram, metro en 50+ buslijnen naar Munkbay Grand Central

Branch `terranova-18-2-ov`, basis `main` cf46cd2 (na 18.1). Alles is een **voorstel** (`canon: false`).

## Wat er nu rijdt

### Bussen: 53 lijnen vanaf het busstation (straatniveau, westkant)
- Bestaand: X10, R31, R32.
- Nieuw: **50 lijnen**, elk uur, naar de 50 grootste plaatsen die over de weg bereikbaar zijn:
  - snelbussen X30–X48 (bestemming verder dan 70 km), bv. Westport, Rainforest City, Greenport, Rodenberg, Northfield;
  - streekbussen R50–R80, bv. Riverside, Beekcliff, Stonebroek, Stonegate, Molenbridge, Lindeloo, Oakdorp.
- Elke lijn vertrekt aan een vast perron (1–15, gedeeld). Samen met de 8 stadsbussen en de bestaande streeklijnen zijn er nu 67 buslijnen.

### Metro: 5 lijnen door de metrohal (11 m onder de straat)
| Perron (o) | Lijn | Richting |
|---|---|---|
| −100 | M6 Express | Munkbay-West ↔ Munkbay-Oost |
| −50 | M5 Binnenstad | Parkhuizen ↔ Beurs |
| 0 | M4 Havenlijn | begint nu in Grand Central → Forum → Munkbay-Haven |
| 50 | M2 West-Oost | West Munkbay ↔ Eastside |
| 100 | M7 Zuidwest | begint nu in Grand Central → Parkrand → Munkbay-Zuidwest |

- De hal ligt nu 11 m onder de straat; de trap per perron telt 10 treden.
- Er zijn tunnelmonden in de kopwanden en de sporen liggen op 4 m van het eilandperron.
- M1 blijft een eigen station, net ten noorden van de hal. Het ligt nu 12 m dieper, zodat M1 onder de nieuwe lijnen door kan.
- De remise van M7 is verhuisd naar Munkbay-Zuidwest.

### Tram: 5 nieuwe lijnen vanaf het tramstation (straatniveau, oostkant)
| Perronpaar | Lijn | Route |
|---|---|---|
| 1 | T16 | Grand Central → Stationsboulevard → Eikenlaan (spoor van T13) |
| 2 | T17 | Grand Central → Stationsboulevard → Lindelaan (spoor van T12) |
| 3 | T18 | Grand Central → Centraallaan → Parlementsboulevard (spoor van T14) |
| 4 | T19 | Grand Central → Centraallaan → Zonneboulevard (spoor van T6) |
| 5 | T20 | Grand Central → Centraallaan → Havenboulevard (spoor van T10) |

- De trams keren op een eigen perronpaar in de hal.
- In het noordelijke deel van de hal zit een wisselwaaier naar de straat langs het station; de perrons zijn daar ingekort.
- Elke lijn rijdt elke 10 minuten, van 05:30 tot 00:30.
- T1–T15 zijn niet gewijzigd.

## Tests
| Test | Resultaat |
|---|---|
| `tools/check-gc181.mjs` (nieuwe eisen: ≥50 bussen, ≥5 metro, ≥5 tram) | in orde: 53 bussen, metro M2/M4/M5/M6/M7 in de hal (sporen vrij), tram T16–T20 vanaf het tramstation, alle met diensten |
| `tools/check-tunnels.mjs greenisland` | 0 geblokkeerd |
| `tools/check-depots.mjs` | alles goed (ook de nieuwe M7-remise) |
| `tools/check-green.mjs` | exit 0: tram 3 meldingen (alle drie op T1, bestonden al), straat × spoor 1 (bekend), spoor 0 |
| `tests/run-all.mjs` | alle controles geslaagd |
| browsertest `tests/browser/gc181.cjs` (SwiftShader) | alles in orde, 0 JS-fouten |

## Eerlijk
- **Busmeldingen in `check-green`: 215 (was 37).** Het percentage blijft gelijk (≈0,1 % van de meetpunten), maar er rijden nu veel meer lijnen over dezelfde wegen.
  - Bijna alle nieuwe meldingen zitten op dezelfde bergwegen in het westen waar R41 en B60 al meldingen hadden: X32–X35, X40, X41, X44, X47 en X48 rijden daar overheen.
  - Het gaat om een blok op of boven de rijstrook. Die wegen zijn niet aangepast.
- Alle 50 nieuwe buslijnen rijden elk uur. Er zijn alleen 15 busperrons, dus elk perron wordt door meerdere lijnen gedeeld.
- Het tramstation heeft 10 sporen, maar alle trams gaan via één dubbelspoor naar buiten (de straat langs het station).
- De metrolijnen hebben in de hal geen eigen remise; M4 begint en eindigt in Grand Central.
- Er zijn geen nieuwe schermafdrukken voor/na. Beelden uit SwiftShader zeggen niets over echte hardware.
