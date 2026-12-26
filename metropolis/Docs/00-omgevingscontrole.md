# 00 · Omgevingscontrole (10 december 2026)

Uitgevoerd vóór de start van Project Genesis, in de omgeving waarin deze sessie draait.

| Onderdeel | Gevonden | Gevolg |
|---|---|---|
| Machine | Linux-cloudcontainer (x86_64), 4 vCPU (Xeon 2,3 GHz), 15 GB RAM, 60 GB vrije schijf | Geschikt voor C++-code, tests en documentatie |
| GPU | Geen (alleen softwarerenderers lavapipe/SwiftShader) | Nanite, Lumen, VSM en Chaos kunnen hier **niet** draaien of gemeten worden |
| Unreal Engine | Niet geïnstalleerd | UE-code kan hier niet gecompileerd of getest worden |
| Unreal Engine installeren | Niet mogelijk: vraagt een Epic-account met GitHub-koppeling, ruim 100 GB voor een bronbuild en een GPU om de editor te gebruiken | Compileren en testen van de UE-laag moet op jouw Windows-pc of Mac |
| Jouw eigen computer | Niet gekoppeld aan deze sessie (geen Remote Control-map beschikbaar) | Zie `03-handmatige-stappen.md` |
| Compilers | clang 18.1.3, gcc 13.3, cmake 3.28 | De motorvrije kern wordt hier echt gebouwd en getest |
| Git LFS | 3.4.1 | `.gitattributes` voor grote assets ingesteld |
| Bestaande repository | TERRANOVA (browsergame) met de canon van Greenisland en Munkbay | Het nieuwe project staat apart in `metropolis/`; de browsergame blijft onaangeroerd |

## Wat dit betekent voor de werkwijze

1. **Alles wat zonder engine kan, is motorvrij geschreven en hier getest** (map `Source/GenesisCore`):
   - tijd en zonnestand, weer, verkeerslichten, dienstregelingen, NPC-dagritme, economie, opslagformaat, grafische profielen en de wijkindeling;
   - het is dezelfde code die Unreal als module compileert, gebouwd onder dezelfde beperkingen als Unreal (geen exceptions, geen RTTI, schaduwvariabelen zijn een fout);
   - getest met clang 18 en met gcc 13 met AddressSanitizer en UBSan.
2. **De Unreal-laag** (`Source/MetropolisGame`) is geschreven tegen de API van UE 5.5–5.7, maar is **nog nooit gecompileerd**. De eerste build op een machine met Unreal Engine zal vrijwel zeker compilatiefouten geven die opgelost moeten worden. Dat is de eerste taak van fase 2.
3. Over beeldkwaliteit en prestaties (FPS) worden **geen** uitspraken gedaan, want er is hier niets gerenderd.

## Aanvulling (26 december 2026): wat er sindsdien zonder Unreal getest kan worden

| Onderdeel | Hoe getest | Wat dat **niet** bewijst |
|---|---|---|
| `GenesisCore` (17 modules) | 55 testgevallen, ±353.000 controles; clang 18, gcc 13 + ASan/UBSan, CI met MSVC en Apple Clang | gedrag in de engine (frame-tijd, fysica van Chaos) |
| Unreal-code (`MetropolisGame`) | `Tools/validate_unreal_source.py`: gegenereerde headers, `GENERATED_BODY`, includes, module- en pluginafhankelijkheden, gedeclareerde methoden, UHT-typen, haakjesbalans, STATUS-labels. De vijf ingebouwde testfouten worden gevonden. | dat de code compileert of werkt; het is geen compiler |
| Editorscript (`Tools/Editor/genesis_setup.py`) | uitgevoerd met een nagebootste `unreal`-module (6 tests): elke stap draait en wordt gerapporteerd, fouten worden gemeld, parameternamen komen overeen met de C++ | dat de Unreal Python-API deze aanroepen aanvaardt |
| Assetdownloader | tegen een lokale nabootsing van de Poly Haven- en ambientCG-API (5 tests): download, md5, lock, register, verify, onveilige zip-paden, onbereikbare host | dat de echte API's nog zo antwoorden: die hosts zijn vanuit de container geblokkeerd |
| Setup/build/start-scripts | tegen een nagebootste engine (32 checks) met bash 5 en PowerShell 7.4 (zelf gedownload van GitHub). De CI draait ze ook met de bash 3.2 van macOS en met Windows PowerShell 5.1. | Xcode, Visual Studio, Unreal Engine zelf |

Gevonden en opgelost dankzij die tests: een fout in de geheugencontrole (een "16 GB"-machine gaf 15 GB, wat de setup ten onrechte deed falen), lege arrays onder `set -u` die in de bash 3.2 van macOS falen, en een crash in het registerschrijven bij een handmatig vastgepind asset. Bij het nalezen viel nog een fout op die geen test vond: de standaard-`SpecId` van de voertuigcomponent bestond niet, met een null-dereferentie tot gevolg. De kern accepteert nu ook de korte id; dat is getest.
