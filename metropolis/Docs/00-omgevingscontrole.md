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
