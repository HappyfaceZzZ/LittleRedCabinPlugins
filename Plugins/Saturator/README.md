<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <b>Brasa</b> &nbsp;·&nbsp;
  <a href="../../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <a href="../../Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Brasa

*Brasa: svenska för en brasa som glöder i kaminen.*

En mättare som brinner: den minns hur hårt du nyss spelat, blir varmare när du tar i och falnar när
du slutar. Åtta typer som beter sig olika, inte bara låter olika: **Tape**, **Radio**, **Crush**,
**Fold**, **Phone**, **Saw**, **Tube** och **Fuzz**. Fyra rattar räcker för det mesta: **Drive**, **Tone**,
**Dynamics** och **Mix**, och knappen **Blaze** får elden att flamma upp. Den bygger på samma grund som Krusning och Eko, med fokusband,
autogain, förinställningar, A/B, ångra/gör om och smart slumpning.

Typen väljs med bilder i kolumnen till vänster: en stor bild av den valda typen och en liten bild
per typ (två rader om fyra). Displayen visar **kurvan** som DSP:n kör just nu, med en punkt för
insignalens nivå, och **övertonerna** den ger (jämna i senap, udda i terrakotta) med THD. Elden i
hörnet tänds och fladdrar med värmen.

![Brasa](../../docs/screenshots/brasa-v5-tape.png)

| Radio | Crush | Fold |
|---|---|---|
| ![Radio](../../docs/screenshots/brasa-v5-radio.png) | ![Crush](../../docs/screenshots/brasa-v5-crush.png) | ![Fold](../../docs/screenshots/brasa-v5-fold.png) |

| Phone | Saw | Tube |
|---|---|---|
| ![Phone](../../docs/screenshots/brasa-v5-phone.png) | ![Saw](../../docs/screenshots/brasa-v5-saw.png) | ![Tube](../../docs/screenshots/brasa-v5-tube.png) |

| Fuzz | Avancerat läge | Blaze |
|---|---|---|
| ![Fuzz](../../docs/screenshots/brasa-v5-fuzz.png) | ![Avancerat](../../docs/screenshots/brasa-v5-advanced.png) | ![Blaze](../../docs/screenshots/brasa-v5-blaze.png) |

Bilderna för Radio, Crush, Fold och Fuzz är tillfälliga tills de riktiga är ritade.

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `type` | Type | Tape / Radio / Crush / Fold / Phone / Saw / Tube / Fuzz | Tape |
| `drive` | Drive | 0–100 % | 35 % |
| `tone` | Tone | −100–+100 % (mörkare … ljusare) | 0 % (Flat) |
| `dynamics` | Dynamics | −100 % squash … +100 % punch | 0 % (Even) |
| `mix` | Mix | 0–100 % (linjär, eftersom torr och våt är i fas) | 100 % |
| `lowCut` | Low Cut (före mättningen) | 20–1000 Hz (log), 20 = av | Av |
| `highCut` | High Cut (efter mättningen) | 1–20 kHz (log), 20 k = av | Av |
| `bias` | Bias | 0–100 % (mer jämna övertoner) | 0 % |
| `output` | Output | −12–+12 dB (steg 0.1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |
| `blaze` | Blaze | Off / On (15 dB mer in i mättningen, hetare eld) | Off |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Typerna

Varje typ har en egen kurva, egna filter och ett eget sätt att röra sig när du spelar:

- **Tape**: basen och diskanten trycks in i en mjuk kurva och tas tillbaka efteråt, så de mättas
  först. Fett och slätt. Anslagen rundas av, och när bandet är varmt drar varje hårt anslag i det så
  att tonen dyker till ett ögonblick.
- **Radio**: en gammal rörradio: ett lådigt band upp till ungefär 5 kHz och jämna övertoner.
  Stationen glider, mer ju varmare radion blir, och det sprakar när den pressas.
- **Crush**: tidig digital ljudteknik: samplingsfrekvensen sjunker när Drive ökar och kurvan har
  få trappsteg. Upplösningen följer spelet, så toner löses upp när de klingar ut.
- **Fold**: vågen viks tillbaka över sig själv, redan vid låg Drive. Anslagen viks längre, så
  övertonerna sveper ned genom varje slag.
- **Phone**: en 1960-talstelefon: smalt band med en mittenknöl. Kolmikrofonen packar ihop sig när
  det blir starkt, och raspar.
- **Saw**: svensk motorsågsfuzz: stor bas och hög mitten runt ett urgröpt mellanregister.
  Svansarna kapas tight, och ett yl stiger med spelet.
- **Tube**: ett rörsteg med mellanregistret långt fram. Nätdelen orkar inte riktigt: ljudet
  sjunker ihop under ett hårt anslag och sväller tillbaka.
- **Fuzz**: en utsvulten vintage-fuzz: tjock på anslaget, och hackas sönder när tonen dör.

## Elden

Alla typer delar samma eld. Den tar ungefär en sekund på sig att bli varm och svalnar under några
sekunder. Värmen trycker kurvan upp till 3 dB hårdare (utom i Saw, som redan ligger på max), ger mer
kropp och en mjukare topp, och driver typernas egna rörelser. Den följer med när du byter typ.

**Blaze** lägger på 15 dB in i mättningen, med nivån kompenserad, och elden brinner hetare. Med
autogain på ligger ljudstyrkan kvar.

**Bias** gör kurvan osymmetrisk för fler jämna övertoner. Biasen slappnar av med nivån, så starka
partier inte ger en likspänningsduns. **Dynamics** följer insignalen med en framförhållning:
positiva värden lyfter anslagen (punch), negativa trycker ihop (squash). **Tone** är en lutning
kring 1 kHz (±4,5 dB).

## Ljudkvalitet

- **4x översampling** med linjärfasade halvbandsfilter, så kurvan inte viker ned diskant i
  hörbart område: vikningen under 18 kHz är −62 dBc för Tape och −87 dBc för Fold med en hårt
  driven 3,5 kHz-ton. Saw är avsiktligt rå (−46 dBc), och Crush sänker samplingsfrekvensen med flit.
- **Latens 28 sampel** (0,6 ms vid 48 kHz), rapporterad till värden. Den torra signalen fördröjs
  lika mycket, så torr och våt är i fas och Mix blandar linjärt utan kamfilter. Mix 0 % är exakt
  insignalen, fördröjd med latensen.
- Drive och kompensation glider i dB, så nivån inte slår över när du vrider. Typbyte tonas över
  30 ms.
- Varje typ har inbyggd nivåkompensation (högst 4,1 dB från insignalen med skärt brus); med autogain på
  skiljer de högst 0,15 dB.
- CPU: 1,4–2,7 % av en kärna vid 48 kHz stereo.

## Förinställningar och slumpning

31 fabriksförinställningar i nio kategorier (Mix, Vocals, Drums, Bass, Guitar, Synth, Keys, Lo-fi, Creative), till exempel Warm Glow, Tube Glow, Old Radio, Eight Bit, Wavefolder, Woolly Fuzz, Chainsaw, Bonfire och Kitchen Phone. Användarförinställningar sparas i `%APPDATA%\Little Red Cabin\Brasa\Presets`.

Slumpningen har sju profiler (Subtle, Warm, Rich, Vintage, Bold, Soft, Experimental). Mycket
Drive ger mer Dynamics-utrymme, och Output sänks lite med Drive. Typen kan låsas med låset bredvid
namnet.

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
