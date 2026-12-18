<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <b>Norrsken</b> &nbsp;·&nbsp;
  <a href="../L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <a href="../../Flora/README.md">FLORA</a>
</p>

# Norrsken

*Norrsken: svenska för norrsken, ljusridåerna som rör sig över vinterhimlen.*

En ambient-reverb med sex lägen som bara finns för att göra saker vackra: **Shimmer**, **Bloom**,
**Cloud**, **Chorale**, **Swell** och **Echo**. Fem rattar räcker för det mesta: **Decay**,
**Size**, **Aurora** (lägets egen magi), **Air** (luft eller värme) och **Mix**. Svansen lever
alltid: långsam modulation, **Freeze** som fortsätter att skimra, och ducking som drar undan
reverben medan du spelar. Den bygger på samma grund som Krusning, Eko och Brasa, med fokusband,
autogain, förinställningar, A/B, ångra/gör om och smart slumpning.

**Aurora** gör både ljudet och fönstret vackrare. Upp till 50 % är fönstret ljust och går sakta
mot skymning, med svaga pastellridåer i bakgrunden. Över 50 % faller natten (under ungefär en
sekund, så ingen text blir halvvägs mellan ljust och mörkt) och norrskenet växer, högre,
starkare och mer färgstarkt ju längre ratten går: grönare ridåer, magenta i topparna och från
ungefär 70 % en egen ridå i magenta och violett. Ridåerna böljar långsamt och lever upp när svansen klingar; i
Freeze står de nästan stilla och skimrar, och stjärnorna tindrar. Rörelsen kan stängas av under
kugghjulet (**Animation**); natten och dagen följer ändå ratten. All text håller minst 4,5:1 i
kontrast vid varje läge på ratten.

Läget väljs med bilder i kolumnen till vänster, som i Brasa. Displayen visar svansens form som ett
norrsken: den låga delen i salvia, toppen i senap och oktaverna i Shimmer som ett band i
terrakotta. Pre-delay, Bloom, Swell, ekona och Freeze syns i kurvan.

Lägesbilderna finns i `Shared/Resources/modes/norrsken-*.svg`. Varje bild ligger på en egen ljus
platta, så att den syns lika bra på dagen som på natten. Emblemet (ett norrskensdraperi med två
stjärnor) finns som original i `Shared/Resources/brand/source/Norrsken` och ritas i koden av
`Shared/UI/Motifs.h` (`norrskenAurora`, `norrskenEmblem`), där det böljar med ljudet.

![Norrsken](../../docs/screenshots/norrsken-v4-aurora-100.png)

| Aurora 0 % | Aurora 30 % | Aurora 70 % |
|---|---|---|
| ![Aurora 0](../../docs/screenshots/norrsken-v4-aurora-0.png) | ![Aurora 30](../../docs/screenshots/norrsken-v4-aurora-30.png) | ![Aurora 70](../../docs/screenshots/norrsken-v4-aurora-70.png) |

| Bloom | Cloud | Chorale |
|---|---|---|
| ![Bloom](../../docs/screenshots/norrsken-v4-bloom.png) | ![Cloud](../../docs/screenshots/norrsken-v4-cloud.png) | ![Chorale](../../docs/screenshots/norrsken-v4-chorale.png) |

| Swell | Echo | Freeze | Avancerat läge |
|---|---|---|---|
| ![Swell](../../docs/screenshots/norrsken-v4-swell.png) | ![Echo](../../docs/screenshots/norrsken-v4-echo.png) | ![Freeze](../../docs/screenshots/norrsken-v4-freeze.png) | ![Avancerat](../../docs/screenshots/norrsken-v4-advanced.png) |

## Bygga

Alla kommandon körs från repots rot.

```powershell
.\build.bat
```

I koden heter effekten Reverb (mappar, klasser, CMake-mål `LRCReverb`, pluginkod `LcRv`);
bara det visade namnet är Norrsken.

Resultat:

- VST3: `build\LRCReverb_artefacts\Release\VST3\Norrsken.vst3`
- Fristående app: `build\LRCReverb_artefacts\Release\Standalone\Norrsken.exe`

Pluginkoder (får aldrig ändras när pluginet släppts): tillverkare `Rsms`, plugin `LcRv`,
bundle-id `com.LittleRedCabin.Reverb`, produktnamn "Norrsken", tillverkare "Little Red Cabin".

## Installera

Kopiera `Norrsken.vst3` (hela mappen) till `C:\Program Files\Common Files\VST3\`. Det kräver
administratörsrättigheter.

## Tester

| Program | Vad det testar |
|---|---|
| `build\ReverbDspTest.exe [--quick] [--levels]` | DSP utan JUCE: tystnad, bitexakt Mix 0 %, efterklangstid (T60) mot Decay, Air och Warmth, stereobredd, lägenas karaktär (Shimmers oktav, Blooms sena topp, Clouds mjuka start och utsmetade ton, Chorales vokaler, Swells borttagna anslag, Echos repetitioner), Freeze, ducking, klickfria lägesbyten (även snabba), stabilitet vid extrema värden, nivåer per läge, samplingsfrekvenser och blockstorlekar, svanslängd, tillstånd, ogiltig indata, fokusband, slumpning, förinställningar, CPU |
| `build\ReverbPluginTest.exe` | Parametrar, svans och oändlig svans i Freeze, bussar, Mix 0 %, förinställningar (Freeze sparas aldrig), A/B, slump + ångra, lägeslås, tillstånd, editorn: lägeskolumnen, FREEZE-reglaget, rattarnas texter, displayens kurvor, avancerat läge, himlen (dag och natt, att natten faller mjukt, textkontrast vid varje Aurora, rörelse med ljudet och i Freeze, Animation av, vad himlen kostar per bildruta) |
| `build\LrcHostTest_artefacts\Release\LrcHostTest.exe <Norrsken.vst3> Norrsken` | Laddar VST3-filen som en DAW: latens, tillstånd, parameterfuzz, 5 frekvenser × 6 blockstorlekar, bitexakt Mix 0 %, editor, 50 prepare/release, 8 instanser |
| `build\ReverbScreenshots.exe docs\screenshots` | Renderar gränssnittet till PNG i 2x |

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `mode` | Mode | Shimmer / Bloom / Cloud / Chorale / Swell / Echo | Shimmer |
| `decay` | Decay | 0,4–30 s (log) | 4,5 s |
| `size` | Size | 0–100 % | 60 % |
| `glow` | Aurora | 0–100 % (lägets egen magi; över 50 % natt i fönstret) | 50 % |
| `air` | Air | −100 % (varm) … +100 % (luftig) | +20 % |
| `mix` | Mix | 0–100 % | 35 % |
| `preDelay` | Pre-delay | 0–250 ms | 20 ms |
| `lowCut` | Low Cut (före reverben) | 20–1000 Hz (log), 20 = av | 80 Hz |
| `duck` | Duck | 0–100 % (upp till −18 dB medan du spelar) | Av |
| `freeze` | Freeze | Off / On | Off |
| `output` | Output | −12–+12 dB (steg 0.1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Lägena

Alla lägen delar en kärna: ett lågskärningsfilter, pre-delay, diffusion i allpassfilter och ett
nät av åtta fördröjningslinjer med återkoppling (FDN) med tvåbandsdämpning och långsam modulation
per linje. Varje läge har ett eget steg före kärnan och en egen betydelse för **Aurora**:

- **Shimmer** (Aurora = glitter): svansen klättrar i oktaver. En tonhöjdsförskjutare matar tillbaka
  oktaven in i kärnan, så varje varv ligger en oktav högre; över 60 % Aurora kommer en kvint ovanför
  oktaven med. Den förskjutna signalen filtreras (300 Hz–7 kHz) så den glittrar utan att bli vass.
- **Bloom** (Aurora = hur länge den öppnar sig): reverben växer fram efter varje ton, med toppen
  efter 0,15–2,5 s, som en blomma som slår ut.
- **Cloud** (Aurora = dis): ingen attack och inga ekon. Ljudet tonas in över 0,1–0,4 s, går genom
  sex diffusionssteg och ett allpassfilter inne i varje linje, med djup och långsam modulation som
  smetar ut tonen.
- **Chorale** (Aurora = kör): svansen formas av vokalformanter som glider mellan oo, oh och ah, som
  en kör långt bort.
- **Swell** (Aurora = hur långsamt tonen tonas in): anslagen tas bort och varje ton tonas in över
  0,1–2,5 s, som en volympedal eller en stråke. En kort framförhållning (3 ms) gör att anslaget
  aldrig hinner höras.
- **Echo** (Aurora = mängden ekon): tre bandekohuvuden (med wow och flutter) som löses upp i
  reverben. Size styr ekotiden (110–430 ms).

**Air** fördelar efterklangen: åt höger ringer toppen längre (luftigt), åt vänster dör den först
(varmt). **Freeze** håller svansen för evigt och slutar ta in ljud; den fortsätter att röra sig
och skimra. **Duck** sänker reverben medan du spelar och låter den blomma i pauserna. Ett
lägesbyte låter det gamla läget klinga ut i 1,5 s medan det nya tar över.

## Ljudkvalitet

- Ingen latens. Mix 0 % är exakt insignalen.
- Kontrollsteget körs i ett fast rutnät på 16 sampel, så resultatet är bitidentiskt oavsett
  värdens blockstorlek.
- En regulator i kärnan håller energin under kontroll vid extrema värden (lång Decay, mycket
  Aurora i Shimmer), så svansen aldrig skenar.
- Med standardinställningar ligger alla lägen inom −3,3 till +2,5 dB från insignalen.
- Svansen rapporteras till värden (oändlig i Freeze).
- CPU: 1,9–2,7 % av en kärna vid 48 kHz stereo.

## Förinställningar och slumpning

18 fabriksförinställningar i fem kategorier (Ambient, Vocals, Pads, Keys, Guitar), minst två per
läge, till exempel Northern Lights, Glass Cathedral, Slow Bloom, Endless Haze, Distant Choir,
Volume Swell och Echo Galaxy. De är skrivna utifrån DSP:ns beteende och har inte lyssningstestats
än. Freeze ingår aldrig i en förinställning. Användarförinställningar sparas i
`%APPDATA%\Little Red Cabin\Norrsken\Presets`.

Slumpningen har sju profiler (Subtle, Warm, Lush, Vintage, Wide, Dreamy, Experimental). Mycket
långa svansar (över 15 s) får alltid Low Cut över 120 Hz och Mix under 70 %, och Output sänks lite
med Mix. Freeze slumpas aldrig. Läget kan låsas med låset bredvid namnet.
