<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <b>Brasa</b> &nbsp;·&nbsp;
  <a href="../Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <a href="../../Flora/README.md">FLORA</a>
</p>

# Brasa

*Brasa: svenska för en brasa som glöder i kaminen.*

En mättare med sex typer som skiljer sig i själva ljudbehandlingen: **Tape**, **Tube**, **Iron**,
**Clip**, **Phone** och **Saw**. Fyra rattar räcker för det mesta: **Drive**, **Tone**,
**Dynamics** och **Mix**. Den bygger på samma grund som Krusning och Eko, med fokusband,
autogain, förinställningar, A/B, ångra/gör om och smart slumpning.

Typen väljs med bilder i kolumnen till vänster: en stor bild av den valda typen och en liten bild
per typ (två rader om tre). Displayen visar **kurvan** som DSP:n kör just nu, med en punkt för
insignalens nivå, och **övertonerna** den ger (jämna i senap, udda i terrakotta) med THD.

Lägesbilderna finns i `Shared/Resources/modes/brasa-*.svg` och emblemet (elden) i
`Shared/Resources/brand/source/Brasa/`. I koden ritas elden av `Shared/UI/Motifs.h` (`brasaFire`, `brasaEmblem`).

![Brasa](../../docs/screenshots/brasa-v2-tube.png)

| Tape | Iron | Clip |
|---|---|---|
| ![Tape](../../docs/screenshots/brasa-v2-tape.png) | ![Iron](../../docs/screenshots/brasa-v2-iron.png) | ![Clip](../../docs/screenshots/brasa-v2-clip.png) |

| Phone | Saw | Avancerat läge |
|---|---|---|
| ![Phone](../../docs/screenshots/brasa-v2-phone.png) | ![Saw](../../docs/screenshots/brasa-v2-saw.png) | ![Avancerat](../../docs/screenshots/brasa-v2-advanced.png) |

## Bygga

Alla kommandon körs från repots rot.

```powershell
.\build.bat
```

I koden heter effekten Saturator (mappar, klasser, CMake-mål `LRCSaturator`, pluginkod `LcSt`);
bara det visade namnet är Brasa.

Resultat:

- VST3: `build\LRCSaturator_artefacts\Release\VST3\Brasa.vst3`
- Fristående app: `build\LRCSaturator_artefacts\Release\Standalone\Brasa.exe`

Pluginkoder (får aldrig ändras när pluginet släppts): tillverkare `Rsms`, plugin `LcSt`,
bundle-id `com.LittleRedCabin.Saturator`, produktnamn "Brasa", tillverkare "Little Red Cabin".

## Installera

Kopiera `Brasa.vst3` (hela mappen) till `C:\Program Files\Common Files\VST3\`. Det kräver
administratörsrättigheter.

## Tester

| Program | Vad det testar |
|---|---|
| `build\SaturatorDspTest.exe [--quick] [--levels]` | DSP utan JUCE: översamplaren (fasrät, latens 28, symmetrisk impuls), tystnad, bitexakt Mix 0 % (fördröjd med latensen), torr och våt signal i fas, typernas karaktär (jämna/udda övertoner, Irons bas, Phones band), vikning under 18 kHz, Tubes sag och inga dunsar, Dynamics punch/squash, Tone och filtren, klickfria rattar och typbyten, nivåer per typ med och utan autogain, samplingsfrekvenser och blockstorlekar, tillstånd, ogiltig indata, fokusband, slumpning, förinställningar, CPU |
| `build\SaturatorPluginTest.exe` | Parametrar, latens, bussar, Mix 0 %, förinställningar, A/B, slump + ångra, typlås, tillstånd, editorn: typkolumnen (två rader), rattarnas texter, displayens övertoner |
| `build\LrcHostTest_artefacts\Release\LrcHostTest.exe <Brasa.vst3> Brasa` | Laddar VST3-filen som en DAW: latens, tillstånd, parameterfuzz, 5 frekvenser × 6 blockstorlekar, bitexakt Mix 0 %, editor, 50 prepare/release, 8 instanser |
| `build\SaturatorScreenshots.exe docs\screenshots` | Renderar gränssnittet till PNG i 2x |

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `type` | Type | Tape / Tube / Iron / Clip / Phone / Saw | Tube |
| `drive` | Drive | 0–100 % | 35 % |
| `tone` | Tone | −100–+100 % (mörkare … ljusare) | 0 % (Flat) |
| `dynamics` | Dynamics | −100 % squash … +100 % punch | 0 % (Even) |
| `mix` | Mix | 0–100 % (linjär, eftersom torr och våt är i fas) | 100 % |
| `lowCut` | Low Cut (före mättningen) | 20–1000 Hz (log), 20 = av | Av |
| `highCut` | High Cut (efter mättningen) | 1–20 kHz (log), 20 k = av | Av |
| `bias` | Bias | 0–100 % (mer jämna övertoner) | 0 % |
| `output` | Output | −12–+12 dB (steg 0.1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Typerna

Typerna skiljer sig i kurva, filter före och efter, hur Drive skalar och hur de rör sig:

- **Tape**: mjuk tanh-kurva med pre/de-emphasis (diskanten lyfts före och sänks efter), så
  diskanten mättas först och toppen rundas. Lite huvudbump vid 75 Hz.
- **Tube**: förskjuten kurva som ger jämna övertoner (andra tonen leder vid måttlig Drive; pressad
  hårdare tar de udda över, som i ett riktigt rörsteg). Efter starka partier sjunker förstärkningen
  lite och återhämtar sig (sag), utan dunsar.
- **Iron**: transformator: basen lyfts före kurvan och sänks efter, så basen mättas först.
- **Clip**: rak klippning med en mjuk knä-kurva (x/(1+x⁶)^(1/6)), bara udda övertoner. Håller
  tillbaka topparna.
- **Phone**: en 1960-talstelefon: bandpass 350 Hz–3,4 kHz med en mittenknöl, grov kurva.
- **Saw**: svensk motorsågsfuzz: mittenfrekvenserna dras ur, bas och diskant lyfts, två
  klippsteg med ett lågpassfilter emellan.

**Bias** gör kurvan osymmetrisk för fler jämna övertoner. Biasen slappnar av med nivån, så starka
partier inte ger en likspänningsduns. **Dynamics** följer insignalen med en framförhållning:
positiva värden lyfter anslagen (punch), negativa trycker ihop (squash). **Tone** är en lutning
kring 1 kHz (±4,5 dB).

## Ljudkvalitet

- **4x översampling** med linjärfasade halvbandsfilter, så kurvan inte viker ned diskant i
  hörbart område: vikningen under 18 kHz är −86 dBc för Tape och −83 dBc för Clip med en hårt
  driven 3,5 kHz-ton. Saw är avsiktligt rå (−46 dBc).
- **Latens 28 sampel** (0,6 ms vid 48 kHz), rapporterad till värden. Den torra signalen fördröjs
  lika mycket, så torr och våt är i fas och Mix blandar linjärt utan kamfilter. Mix 0 % är exakt
  insignalen, fördröjd med latensen.
- Drive och kompensation glider i dB, så nivån inte slår över när du vrider. Typbyte tonas över
  30 ms.
- Varje typ har inbyggd nivåkompensation (alla inom 3,2 dB vid samma Drive); med autogain på
  skiljer de högst 0,15 dB.
- CPU: 1,3–2,6 % av en kärna vid 48 kHz stereo.

## Förinställningar och slumpning

18 fabriksförinställningar i nio kategorier (Mix, Vocals, Drums, Bass, Guitar, Synth, Keys,
Lo-fi, Creative), till exempel Warm Glow, Tape Bus, Vocal Velvet, Bass Weight, Chainsaw och
Kitchen Phone. De är skrivna utifrån DSP:ns beteende och har inte lyssningstestats än.
Användarförinställningar sparas i `%APPDATA%\Little Red Cabin\Brasa\Presets`.

Slumpningen har sju profiler (Subtle, Warm, Rich, Vintage, Bold, Soft, Experimental). Mycket
Drive ger mer Dynamics-utrymme, och Output sänks lite med Drive. Typen kan låsas med låset bredvid
namnet.
