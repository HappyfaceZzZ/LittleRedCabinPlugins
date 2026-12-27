<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <b>Dunder</b> &nbsp;·&nbsp;
  <a href="../../Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Dunder

*Dunder: åskan låter störst när den är nära.*

Dunder gör ljudet starkare utan att topparna blir högre. Den har två lägen: **Fill** fyller ut varje våg under
taket, och **Lift** lyfter det svaga, håller det starka och lägger till övertoner och bredd. Den bygger på samma
grund som de andra effekterna, med fokusband, autogain, förinställningar, A/B, ångra/gör om och smart slumpning.

Läget väljs med bilderna i kolumnen till vänster. Displayen visar ljudet som kommer in, och glöden runt om är det
som blev starkare. Siffran **Louder** säger hur mycket, mätt som örat hör det. Till höger syns kurvan, med en
punkt för ljudets nivå just nu.

![Dunder](../../docs/screenshots/dunder-v1-fill.png)

| Lift | Lift, mycket |
|---|---|
| ![Lift](../../docs/screenshots/dunder-v1-lift.png) | ![Lift, mycket](../../docs/screenshots/dunder-v1-loud.png) |

| Fill, avancerat | Lift, avancerat |
|---|---|
| ![Fill avancerat](../../docs/screenshots/dunder-v1-fill-more.png) | ![Lift avancerat](../../docs/screenshots/dunder-v1-lift-more.png) |

## Lägena

**Fill** formar vågen direkt. Den har inga tider, så den kan inte pumpa, och den går aldrig över taket.

- **Amount**: hur mycket vågorna sväller.
- **Shape**: uppåt växer också det svaga, tätare och starkare. Nedåt växer mest det starka, med mer liv kvar.
- **Three Bands** (Advanced): bas, mellan och topp sväller var för sig, så basen inte skymmer resten. Balansen kan ändras lite.
- **Clip** (Advanced): på klipps det som når över taket. Av viks upp till 6 dB över taket mjukt nedåt i stället.

**Lift** arbetar med nivåerna.

- **Press**: lyfter det svaga, håller det starka och lutar sig mot taket, allt i en ratt. Brus långt ner lyfts mindre.
- **Overtones** och **Kind**: nya övertoner som örat hör som starkare. **Sheen** glittrar bara i toppen, **Bite** är
  hård och knastrig, **Warm** är rund med jämna övertoner.
- **Width**: bredare i stereo, med basen kvar i mitten. I mono är ljudet oförändrat.
- **Tilt** (Advanced): var tyngden hamnar, nere i basen eller uppe i diskanten.

## Tak och jämförelse

- **Ceiling** är den högsta topp som kommer ut. Allt effekten gör räknas därifrån. Därför gör en svag signal mindre
  motstånd: höj **Input**, eller slå på **Match Peaks**.
- **Match Peaks** låter taket följa den starkaste toppen som kommit in. Topparna stannar där de var, bara
  ljudstyrkan ändras.
- **Hold Peaks** fångar det som ändå sticker upp, också mellan samplen. Av ger den rena effekten.
- **Auto Gain** gör ut lika starkt som in, så att du hör skillnaden och inte bara volymen. Här är den av från
  början, eftersom starkare är själva meningen. Slå på den för att jämföra och av igen när du är klar.
- **Output** och Auto Gain ligger efter taket, och under 100 % **Mix** blandas det orörda ljudet in med sina toppar.

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas. Varje läge har egna reglage.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `mode` | Mode | Fill / Lift | Fill |
| `input` | Input | −12–+12 dB | 0 dB |
| `ceiling` | Ceiling | −24–0 dB | 0 dB |
| `mix` | Mix | 0–100 % | 100 % |
| `holdPeaks` | Hold Peaks | Off / On | On |
| `matchPeaks` | Match Peaks | Off / On | Off |
| `fillAmount` | Fill Amount | 0–100 % | 50 % |
| `fillShape` | Fill Shape | −50–+50 | 0 |
| `fillBands` | Fill Three Bands | Off / On | Off |
| `fillClip` | Fill Clip | Off / On | On |
| `liftPress` | Lift Press | 0–100 % | 35 % |
| `liftOvertones` | Lift Overtones | 0–100 % | 20 % |
| `liftKind` | Lift Kind | Sheen / Bite / Warm | Sheen |
| `liftWidth` | Lift Width | 0–100 % | 15 % |
| `liftTilt` | Lift Tilt | −100–+100 % | 0 |
| `output` | Output | −24–+24 dB (steg 0,1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Ljudkvalitet

- Så mycket starkare blev röst, sång, trummor, bas och mix med samma toppar in som ut: Fill 1,5–1,8 LU vid 50 % och
  2,7–3,2 LU vid 100 %. Lift 2,1–3,4 LU som den startar och 5,8–8,8 LU med Press på 100 %.
- Inget sampel går över taket. Vågen mellan samplen stannade inom 0,1 dB på de inspelade ljuden med normala
  inställningar. Vitt brus med innehåll ända upp mot 24 kHz kan nå längre: 0,7 dB med förinställningarna, och omkring
  1 dB med allt på max.
- Räknar på 4x samplingsfrekvens. Det som viks tillbaka från en stark 7 kHz-ton ligger under
  −95 dB i vanligt bruk. I värsta fall, Lift med Press och Bite på max, mättes −59 dB.
- **Latens 60 sampel** vid 44,1 och 48 kHz (1,3 ms), alltid densamma och rapporterad till värden. Mix 0 % är exakt
  insignalen, fördröjd med latensen.
- Värdens blockstorlek ändrar ingenting, och ljudet är detsamma från 44,1 till 192 kHz.
- CPU vid 48 kHz stereo: ungefär 2 % av en kärna.

## Förinställningar och slumpning

16 fabriksförinställningar för mix, trummor, bas, sång, gitarr och synt. Slumpningen rör aldrig Input, Ceiling eller Match Peaks. Användarförinställningar sparas i `%APPDATA%\Little Red Cabin\Dunder\Presets`.

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
