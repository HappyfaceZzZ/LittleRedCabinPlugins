<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <b>Eko</b> &nbsp;·&nbsp;
  <a href="../Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <a href="../../Flora/README.md">FLORA</a>
</p>

# Eko

*Eko: svenska för ljudet som kommer tillbaka.*

Ett delay med tre algoritmer som skiljer sig i själva ljudbehandlingen: **Tape**, **Digital** och
**Diffuse**. Den bygger på samma gemensamma grund som Krusning och har fokusband, autogain,
förinställningar, A/B, ångra/gör om och smart slumpning. Version 1.1 lägger till **Lo-Fi** och
**Shift** i loopen, ett **M/S**-läge och en **filtervy** där du drar i loopens filter.

Algoritmen väljs med bilder i kolumnen till vänster, som i Krusning: en stor bild av den valda
algoritmen och en liten bild per algoritm att klicka på. Freeze sitter under den stora bilden.
Bilderna ligger som SVG i `Shared/Resources/modes` och är inbäddade i pluginet.

![Eko](../../docs/screenshots/eko-v5-tape.png)

| Digital, ping-pong | Diffuse | Avancerat läge |
|---|---|---|
| ![Digital](../../docs/screenshots/eko-v5-digital.png) | ![Diffuse](../../docs/screenshots/eko-v5-diffuse.png) | ![Avancerat](../../docs/screenshots/eko-v5-advanced.png) |

| Fokusband | Freeze | Kompakt FLORA-modul |
|---|---|---|
| ![Band](../../docs/screenshots/eko-v5-band.png) | ![Freeze](../../docs/screenshots/eko-v5-frozen.png) | ![Kompakt](../../docs/screenshots/eko-v5-compact.png) |

| Filtervyn (1.1) | Shimmer: Shift +12 och M/S (1.1) |
|---|---|
| ![Filter](../../docs/screenshots/eko-v5-filter.png) | ![Shimmer](../../docs/screenshots/eko-v5-shimmer.png) |

## Bygga

Alla kommandon körs från repots rot. Krav: Visual Studio 18 (eller 2022) med C++, CMake ≥ 3.22,
Ninja (följer med VS).

```powershell
.\build.bat
```

I koden heter effekten Delay (mappar, klasser, CMake-mål `LRCDelay`, pluginkod `LcDl`); bara det
visade namnet är Eko.

`build.bat` bygger både Krusning och Eko med alla tester. Utan argument laddar CMake ned JUCE
8.0.18; med en sökväg som argument används en befintlig JUCE-kopia (se Krusnings sida).

Resultat:

- VST3: `build\LRCDelay_artefacts\Release\VST3\Eko.vst3`
- Fristående app: `build\LRCDelay_artefacts\Release\Standalone\Eko.exe`

Pluginkoder (får aldrig ändras): tillverkare `Rsms`, plugin `LcDl`, bundle-id
`com.LittleRedCabin.Delay`, produktnamn "Eko", tillverkare "Little Red Cabin".

## Installera

Kopiera `Eko.vst3` (hela mappen) till `C:\Program Files\Common Files\VST3\`. Det kräver
administratörsrättigheter. Alternativt kan du bygga med `-DLRC_COPY_AFTER_BUILD=ON` från en
terminal som körs som administratör.

## Tester

| Program | Vad det testar |
|---|---|
| `build\DelayDspTest.exe [--quick]` | DSP utan JUCE: tystnad, bitexakt Mix 0 %, ekotider på samplet (impuls, 44.1–192 kHz, 10 ms–2 s), Offset, tempo-synk mot BPM, Width (mono/stereo/ping-pong), feedback-avklingning och stabilitet vid 100 %, rapporterad svans, Freeze, klickfria tidssvep, hopp, synkbyten, automation, algoritmbyten och bypass, Tapes tonhöjdsglid, diffusion, ducking, samplingsfrekvenser och blockstorlekar, tillstånd, ogiltig indata, långkörning, slumpning, förinställningsdata, fokusband, autogain, Lo-Fi-kvantisering, Shift-intervall per varv, klickfri Shift och M/S, M/S-routning, Freeze med loopeffekter, filtervyns kurva mot uppmätta ekon, CPU |
| `build\DelayPluginTest.exe` | Parametrar, bussar, förinställningar, A/B, slump + ångra, lås, Sync/Freeze som framförandeknappar, tillstånd, expanderad och kompakt vy som delar tillstånd, ekovisningen, filtervyns handtag och ångra, M/S-väljaren, Shift-slumpning, 1.0-projekt i 1.1 |
| `build\LrcHostTest_artefacts\Release\LrcHostTest.exe <Eko.vst3> Eko` | Laddar VST3-filen som en DAW: tillstånd, parameterfuzz, 5 frekvenser × 6 blockstorlekar, bitexakt Mix 0 %, editor, 50 prepare/release, 8 instanser |
| `build\DelayScreenshots.exe docs\screenshots` | Renderar gränssnittet till PNG i 2x |

pluginval körs separat.

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas. De är också nycklar i
sparade projekt och förinställningar.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `algorithm` | Algorithm | Tape / Digital / Diffuse | Tape |
| `time` | Time | 10–2000 ms (log) | 375 ms |
| `feedback` | Feedback | 0–100 % | 35 % |
| `tone` | Tone | −100–+100 % (mörkare … tunnare) | 0 % |
| `mod` | Mod | 0–100 % | 15 % |
| `width` | Width | 0 % mono, 50 % stereo, 100 % ping-pong | 50 % |
| `mix` | Mix | 0–100 % (equal-power) | 30 % |
| `sync` | Sync | Off / On | Off |
| `division` | Division | 1/32 … 1 takt, punkterade (D) och trioler (T) | 1/8 D |
| `offset` | Offset | −50–+50 ms (positivt: höger senare) | 0 ms |
| `lowCut` | Low Cut (i loopen) | 20–2000 Hz (log) | 60 Hz |
| `highCut` | High Cut (i loopen) | 1–20 kHz (log) | 14 kHz |
| `drive` | Drive | 0–100 % | 15 % |
| `duck` | Duck | 0–100 % | 0 % |
| `duckRelease` | Release | 20–1000 ms (log) | 250 ms |
| `diffusion` | Diffusion (Diffuse) | 0–100 % | 60 % |
| `freeze` | Freeze | Off / On | Off |
| `output` | Output | −12–+12 dB (steg 0.1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |
| `lofi` (1.1) | Lo-Fi | 0–100 % | 0 % (av) |
| `shift` (1.1) | Shift | −12–+12 halvtoner (steg 1) | 0 (av) |
| `msMode` (1.1) | M/S | Stereo / Mid / Side | Stereo |

De tre 1.1-parametrarna ligger sist, så tidigare id:n och deras ordning är oförändrade. Ett
projekt eller en förinställning från 1.0 laddas med dem på standardvärdena och låter som förut
(testat).

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo` och `autoGain`, och `delta`
(1.2, sist i listan): DELTA i sidfoten spelar bara det effekten ändrar, alltså utsignalen minus insignalen. Med Sync på
blir Time-ratten en notvärdesratt på samma plats.

## Algoritmer

Algoritmerna skiljer sig i själva DSP:n, inte bara i förinställda värden:

- **Tape**: läshuvudet glider till en ny tid som en bandmaskin som byter hastighet (tidskonstant
  120 ms, högst ±60 % hastighet), så tonhöjden böjs i stället för att klicka. Wow och flutter
  (sinus plus långsam slumpdrift), mjuk bandmättnad med lite jämna övertoner på
  inspelningssidan och en bandbegränsad loop (40 Hz högpass, 6,5 kHz lågpass), så varje varv blir
  lite mörkare. Huvudet läser lika mycket tidigare som lågpassfiltret fördröjer en transient, så
  ekot hamnar ändå på den inställda tiden.
- **Digital**: rent och exakt. Läshuvudena står på hela sampel, och en ny tid nås med en 50 ms
  equal-power-övertoning mellan två huvuden, utan tonhöjdsglid. Med Tone 0, öppna filter och
  Drive 0 är upprepningarna bitexakta kopior gånger feedback. Mod ger en mild chorus på ekona.
- **Diffuse**: digitala huvuden, men varje varv går genom fyra modulerade allpass-diffusorer per
  kanal (olika för vänster och höger), så varje eko smetas ut mer än det förra, mot en rumsklang.
  Första ekot är fortfarande skarpt.

Algoritmbyte görs med en 60 ms equal-power-övertoning. Motorerna som inte hörs fylls hela tiden
med indata, och loopen tonas in och ut med övertoningen, så fördröjningslinjerna får aldrig en
skarv.

## Loopeffekter och M/S (1.1)

- **Lo-Fi** gör varje varv grövre: loopen samplas ned (från 24 kHz vid de första procenten till
  3 kHz vid 100 %, med ett antivikningsfilter före) och kvantiseras (16 bitar ned till 6). Vid 0 %
  finns den inte alls i signalen. Den tonas ur under Freeze, så ett fryst eko inte fortsätter att
  slitas.
- **Shift** flyttar tonhöjden ett intervall per varv: +12 ger shimmer (440, 880, 1760 Hz …),
  −7 fallande kvinter. Det första ekot är originalet. Shiftern är granulär (två läshuvuden 30 ms
  isär med sin²/cos²-fönster som summerar till exakt 1, så den kan aldrig förstärka loopen). Den
  går alltid, så den aldrig läser en tom buffert när du slår på den, och den tonas in och ut
  (30 ms). Under Freeze behåller loopen sin tonhöjd.
- **M/S** väljer vad som går in i delayen: hela stereosignalen, bara mitten (ekon i mitten av
  allt) eller bara sidorna (bas, bastrumma och sång i mitten förblir torra). Bytet glider över
  30 ms. Stereo lämnar signalen exakt som den är.

## Filtervyn (1.1)

Displayen har två flikar, **ECHOES** och **FILTER**. FILTER visar vad ett varv genom loopen gör med
ljudet: Tone, Low Cut, High Cut och algoritmens inbyggda filter (Tapes bandbredd, Diffuses
rullning). De svagare kurvorna är andra, tredje och fjärde ekot, eftersom varje eko går genom
filtren igen. Kurvan räknas med samma filter som DSP:n, förvrängda till aktuell
samplingsfrekvens, och ett test jämför den med uppmätta ekon (inom 0,3 dB vid 60 Hz–9 kHz för alla
tre algoritmer).

Dra handtagen: **Low Cut** och **High Cut** i sidled, **Tone**-punkten mellan dem uppåt (ljusare)
eller nedåt (mörkare). Shift ger fin justering och dubbelklick återställer. Ett drag är ett
ångra-steg, och rattarna följer med.

## Feedback, Freeze och svans

- **Feedback kan aldrig skena:** loopförstärkningen är högst 0,98 vid 100 %, varje filter i
  loopen har förstärkning ≤ 1 och en mjuk begränsare över 0 dBFS håller loopen inom +6 dBFS vad
  som än kommer in. Vid 100 % klingar ekona alltid av när du slutar spela.
- **Freeze** är ett eget läge: ingen ny indata, förstärkning exakt 1 och filter och mättnad
  tonas ur loopen (80 ms), så ekona står kvar. Diffusorernas modulation stannar så att inget
  förloras. Freeze är en framförandeknapp: den sparas inte i förinställningar, följer inte med
  A/B och slumpas aldrig. Under Freeze rapporteras oändlig svans till värden.
- **Svans:** tiden tills ekona fallit 80 dB, utifrån tid, Offset och feedback (högst 20 min).
- **Ducking:** sänker ekona upp till 24 dB medan du spelar (från −40 dBFS, fullt från −10 dBFS)
  och släpper dem med Release-tiden, så ekona blommar i pauserna.

## Fokusband och autogain

**Fokusband:** fungerar som i Krusning: bara det valda bandet går till ekot, resten passerar
orört. Med bandet av är Mix 0 % bitexakt.

**Autogain för ekon:** ett eko fortsätter låta när du slutat spela. En vanlig autogain skulle då
se "ut > in" och sänka nivån (pumpande) eller lyfta en avklingande svans. Ekos autogain mäter
därför bara medan indata faktiskt spelas: en grind är öppen när den snabba indatanivån (50 ms)
ligger över tystnadsgränsen och högst 10 dB under sin egen nivå de senaste 3 sekunderna. När
grinden stängs fryses korrektionen. Den mäter också före ducking, så ducking jagas inte, och den
höjer aldrig mer än +6 dB (sänker upp till −12 dB). Resultatet: nivån stämmer medan du spelar,
och svansen klingar av som den ska.

## Förinställningar och slumpning

21 fabriksförinställningar i kategorierna Vocals, Guitar, Lo-fi, Creative, Synth, Keys, Drums,
Bass, Mixing, Ambient och Pads, varav fyra för 1.1 (Shimmer Climb, Falling Fifths, Crushed Tape,
Side Echo). De är skrivna utifrån DSP:ns beteende och har inte lyssningstestats än.
Användarförinställningar sparas som `.lrcpreset` i
`%APPDATA%\Little Red Cabin\Eko\Presets`.

Slumpningen har samma sju profiler som Krusning (Subtle, Warm, Lush, Vintage, Wide, Dreamy,
Experimental), med regler som håller resultatet användbart (hög feedback ger lägre Mix, lång tid
lägre feedback, mycket Drive lägre feedback) och en nivåregel. Sync, Division och Freeze slumpas
aldrig. Shift slumpas bara i Dreamy (oktav upp) och Experimental, och då bara till oktaver,
kvinter och kvarter. Lo-Fi finns i Vintage och Experimental, M/S Side i Wide och Experimental.

## Utseende

Eko följer webbplatsens stil, som Krusning: en symbol med tre granar där varje gran är mindre
och blekare än den förra, som ett eko i skogen. Den är ett linosnitt med senapsgula plattor och
tuschlinjer som slutar i prickar. Symbolen syns i den kompakta modulen och i bilderna i
algoritmkolumnen, som andas med ljudet. Rubriken är satt i DM Sans och kontrollerna ligger på en
senapsgul platta med träden svagt tryckta i hörnet. Originalritningen finns i
`Shared/Resources/brand/source/Eko/`, och koden i `Shared/UI/Motifs.h` (`ekoTrees`, `ekoEmblem`).

## Visualisering

Ekovisningen ritar ekona som de faktiskt kommer: vänster kanal ovanför mittlinjen, höger under,
tid från vänster (IN är det torra ljudet). Varje stapel står på sin riktiga tid (Time, Sync,
Offset, Tapes glid) med sin riktiga nivå (feedback, Width och ping-pong, loopens förluster) på en
dB-skala. Diffuse ritar varje eko bredare än det förra, Mod får ekona att svaja lite, och varje
eko lyser upp när ljudet som skapade det kommer tillbaka. Under Freeze lyser alla.

## Prestanda

Uppmätt med `DelayDspTest` (48 kHz stereo, 512-sampelblock, Release):

| Algoritm | CPU (en kärna) |
|---|---|
| Tape | ca 0,8 % |
| Digital | ca 0,7 % |
| Diffuse | ca 1,3 % |
| Värsta fall (band, ducking, konstanta algoritmbyten) | ca 2,0 % |

Från 1.1 ingår Lo-Fi och Shift, som alltid går (ungefär +0,1 procentenheter).

Latens 0 sampel.
