<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <b>Krusning</b> &nbsp;·&nbsp;
  <a href="../Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <a href="../../Flora/README.md">FLORA</a>
</p>

# Krusning

*Krusning: svenska för de små ringarna som sprider sig över en stilla sjö.*

En varm stereo-chorus med tre algoritmer som skiljer sig i själva ljudbehandlingen: **Classic**,
**Ensemble** och **Dimension**. Den är den första effekten på Little Red Cabins gemensamma grund och
har fokusband och autogain inbyggt.

Algoritmen väljs med bilder i kolumnen till vänster i stället för textknappar, så att man väljer
med örat: en stor bild av den valda algoritmen, med namn och en rad om ljudet, och en liten bild
per algoritm att klicka på. Den stora bilden andas med ljudet. Kolumnen är gemensam för alla
Little Red Cabin-effekter (`Shared/UI/ModeColumn`). I värdprogrammet heter algoritmerna som förut.
Bilderna ligger som SVG i `Shared/Resources/modes` och är inbäddade i pluginet.

![Krusning](../../docs/screenshots/krusning-v4-classic.png)

| Fokusband och autogain | Avancerat läge | Kompakt FLORA-modul |
|---|---|---|
| ![Band](../../docs/screenshots/krusning-v4-band.png) | ![Avancerat](../../docs/screenshots/krusning-v4-advanced.png) | ![Kompakt](../../docs/screenshots/krusning-v4-compact.png) |

## Bygga

I koden heter effekten fortfarande Chorus (mappar, klasser, CMake-mål `LRCChorus`, pluginkod `LcCh`); bara det visade namnet är Krusning.

Alla kommandon körs från repots rot.

Krav: Visual Studio 18 (eller 2022) med C++, CMake ≥ 3.22, Ninja (följer med VS).

```powershell
.\build.bat
```

Utan argument laddar CMake ned JUCE 8.0.18. Om du redan har en JUCE-kopia, t.ex. den i L.U.P.P:s
byggmapp, kan du peka på den i stället:

```powershell
.\build.bat "Plugins\L.U.P.P\build\_deps\juce-src"
```

L.U.P.P byggs separat från sin egen mapp (se `Plugins/L.U.P.P/README.md`).

Resultat:

- VST3: `build\LRCChorus_artefacts\Release\VST3\Krusning.vst3`
- Fristående app: `build\LRCChorus_artefacts\Release\Standalone\Krusning.exe`

## Installera

Kopiera `Krusning.vst3` (hela mappen) till `C:\Program Files\Common Files\VST3\`. Det kräver
administratörsrättigheter. Alternativt kan du bygga med `-DLRC_COPY_AFTER_BUILD=ON` från en
terminal som körs som administratör.

## Tester

| Program | Vad det testar |
|---|---|
| `build\ChorusDspTest.exe [--quick]` | DSP utan JUCE: tystnad, bitexakt Mix 0 %, nivåer, tonhöjd, mono/stereo, feedback, klick vid automation/bypass/algoritmbyte, samplingsfrekvenser 44.1–192 kHz, blockstorlekar, tillstånd, ogiltig indata, långkörning, slumpning, förinställningsdata, CPU |
| `build\ChorusPluginTest.exe` | Parametrar, bussar, förinställningar, A/B, slump + ångra, lås, tillstånd, expanderad och kompakt vy som delar tillstånd |
| `build\LrcHostTest_artefacts\Release\LrcHostTest.exe <Krusning.vst3>` | Laddar VST3-filen som en DAW: tillstånd, parameterfuzz, 5 frekvenser × 6 blockstorlekar, bitexakt Mix 0 %, editor, 50 prepare/release, 8 instanser |
| `build\ChorusScreenshots.exe docs\screenshots` | Renderar gränssnittet till PNG i 2x |

pluginval körs separat.

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas. De är också nycklar i
sparade projekt och förinställningar.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `algorithm` | Algorithm | Classic / Ensemble / Dimension | Classic |
| `rate` | Rate | 0.05–8 Hz (log) | 0.78 Hz |
| `depth` | Depth | 0–100 % | 42 % |
| `delay` | Delay | 1–40 ms | 14 ms |
| `feedback` | Feedback | −75–+75 % | 12 % |
| `spread` | Spread | 0–100 % | 85 % |
| `mix` | Mix | 0–100 % | 35 % |
| `lowCut` | Low Cut (wet) | 20–1000 Hz | 60 Hz |
| `highCut` | High Cut (wet) | 1–20 kHz | 16 kHz |
| `drift` | Drift | 0–100 % | 25 % |
| `phase` | Phase (stereo) | 0–180° | 90° |
| `color` | Color | 0–100 % | 20 % |
| `sync` | Sync | Off / On | Off |
| `division` | Division | 1/32 … 8 bars | 1 bar |
| `output` | Output | −12–+12 dB (steg 0.1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |
| `delta` | Delta | Off / On | Off |

## Algoritmer

Algoritmerna skiljer sig i själva DSP:n, inte bara i förinställda värden:

- **Classic**: tre röster med sinus-LFO och upp till 5 ms sving. Mjuk 9.5 kHz-dämpning i wet-vägen
  och full feedback. Den klassiska BBD-liknande chorusen.
- **Ensemble**: en klassisk ensemble-chorus. En enda BBD-röst som sveper 1,8–4,3 ms (vid Delay
  14 ms och Depth 50 %) med triangel-LFO, en mjukt rundad diskant med lite luft kvar ovanför 8 kHz
  och ett lågcut på rösten vid 160 Hz. Varje sida är det direkta ljudet plus rösten, där rösten
  ligger starkare, så Mix 100 % ger hela ensemble-ljudet. Spread 0 är samma ljud på båda sidor.
  Full Spread låter som två enheter bredvid varandra, där höger sidas LFO ligger en kvarts varv
  efter vänster. "Ensemble Pedal" (Rate 1,85 Hz, Depth 50 %, Mix 100 %, Spread 100 %) är en bra
  startpunkt.
- **Dimension**: en bred, stillsam stereochorus. Två BBD-röster i exakt motfas med triangel-LFO och
  ett brant filter. Varje sida får sin röst plus den andra rösten inverterad och svagare, och
  sidosignalen högpassas (24 dB/okt vid 150 Hz) så att basen förblir mono. Ger bredd med nästan
  ingen tonhöjdsmodulation i monosumman. När Dimension är valt visas fyra knappar, 1 2 3 4, under
  Dimension-bilden. Flera kan vara intryckta samtidigt, och en knapp hoppar inte ur när du trycker
  på en annan. Med någon knapp intryckt styr knapparna Rate, Depth, Delay, Feedback och Spread (de
  rattarna blir grå), och Mix 50 % ger en naturlig balans mellan torrt och vått. Kombinationerna
  ger 8 olika ljud: 1+2 låter som 1, 3+4 som 4, och 1 eller 2 tillsammans med 3 eller 4 svänger
  långsamt. Utan någon knapp intryckt styr rattarna. Förinställningarna "Dimension 1" till
  "Dimension 4" trycker in var sin knapp.

Byte av algoritm görs med en 40 ms equal-power-övertoning, och bypass med en 20 ms ramp. Alla tre
motorerna får hela tiden indata, så ett byte ger aldrig ett tomt fördröjningsminne.

## Fokusband och autogain

**Fokusband:** effekten verkar bara inom ett valt frekvensområde, och resten passerar orört.
Delningen görs med fasrätta Linkwitz-Riley-filter (24 dB/okt), och delarna summerar till en
allpass, så ljudet är oförändrat i nivå när effekten inte gör något. Kanterna dras i bandremsan
under visualiseringen:
- dra en kant för att flytta den
- dra i bandet för att flytta hela bandet
- dubbelklicka för att återställa
- scrollhjulet flyttar bandet

SOLO låter dig höra bara det behandlade bandet. Med bandet av är Mix 0 % bitexakt. Med bandet på
är Mix 0 % en allpass (samma nivå, fasvridning runt kanterna).

**Autogain:** jämför in- och utnivå (K-viktad loudness, ca 1,5 s fönster) och kompenserar
mjukt, högst ±12 dB, så att effekten aldrig bara låter "bättre" för att den är starkare. Den är
på som standard och fryser i tystnad och under bandsolo. När effekten inte ändrar signalen alls
går den tillbaka till exakt 1,0. Output-ratten verkar efter autogain, så om du vill ha mer volym
ökar du den där.

**Delta:** DELTA i sidfoten spelar bara det effekten ändrar, alltså utsignalen minus insignalen,
vid Output-nivån. Autogain räknas inte med, så nivåmatchningen läcker inte in torrsignal. Vid
Mix 0 % blir det tyst.

Bandsolo, Delta och autogain sparas inte i förinställningar. Bandsolo och Delta slumpas aldrig.

## Förinställningar

Fabriksförinställningarna (21 st.) är inbyggda. Användarförinställningar sparas som
`.lrcpreset` (versionerad XML) i
`%APPDATA%\Little Red Cabin\Krusning\Presets`. Okända parametrar i en fil ignoreras och saknade
parametrar får standardvärden, så filerna klarar framtida versioner åt båda hållen.
