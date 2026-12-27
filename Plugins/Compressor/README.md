<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <b>Kram</b> &nbsp;·&nbsp;
  <a href="../../Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <a href="../../Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Kram

*Kram: den håller om ljudet, löst eller hårt.*

En kompressor med åtta typer som håller på åtta sätt: **Clean**, **Opto**, **FET**, **Bus**, **Punch**,
**Grit**, **Tube** och **Desk**. Allt som bestämmer hur den håller finns på framsidan: en karta med en sol att dra i, och
rattarna **Threshold**, **Ratio**, **Attack**, **Release**, **Spectral** och **Mix**. Typer som sköter sina tider själva har
färre rattar, och sina egna: **Mode** och **Air** i Opto, **Curve** och **Time** i Tube.

Bakom **More** ligger finliret: knä, lookahead, tak, spår som följer varandra, pump i takt med låten och sidokedjans
filter. Inget där ändrar ljudet i smyg. Det som är på visas på framsidan under **Also on**, med sitt värde, och ett
klick på det går dit. Vill du ha det ännu enklare finns **One knob** i menyn.

Kompressorn bygger på samma grund som de andra effekterna, med fokusband, autogain, förinställningar, A/B, ångra/gör om
och smart slumpning.

Typen väljs med bilder i kolumnen till vänster. Displayen visar de senaste sekunderna: ljudet som går in
ligger bakom, ljudet som kommer ut framför, och det som tas bort hänger uppifrån i senap. Stapeln bredvid
visar var ljudet håller till, från de svagare delarna upp till topparna. Pilen är Threshold: inne i stapeln gör
den nytta, ovanför gör den ingenting.

![Kram](../../docs/screenshots/kram-v6-map.png)

## En enda ratt

Välj **One knob** i menyn med kugghjulet, så blir hela pluginet en ratt: **Compression**. Den säger hur mycket de starka
delarna ska hållas, från ingenting till omkring 14 dB, och Kram hittar själv gränsen för just det ljud som spelas. Det
tar ett par sekunder, och sedan följer den med om ljudet blir starkare eller svagare. Typen väljs som vanligt.

Allt annat står kvar som det var. Är något av det på visas det bredvid ratten. Välj **One knob** igen, så är alla
rattar tillbaka. Valet sparas med låten, inte i förinställningar.

![En enda ratt](../../docs/screenshots/kram-v6-one.png)

## Kartan

Spela låten, så lyssnar Kram i sex sekunder. Sedan går solen upp över kartan:

- **Uppåt** hålls ljudet hårdare, **nedåt** lösare.
- **Åt höger** kommer slagen igenom och kompressorn släpper fortare, **åt vänster** blir det mjukt och jämnt.

När solen dras vrids typens egna rattar till det som passar just det här ljudet. Det går att fortsätta för hand
därifrån; då blir solen ihålig, för rattarna har gått sin egen väg. Ett drag är ett steg i ångra. **Listen again**
lyssnar på nytt, till exempel på ett annat spår. Det kartan har hört sparas med låten. I Opto och Punch, som sköter
sina tider själva, spelar bara upp och ned roll.

| Lyssnar | More |
|---|---|
| ![Kram lyssnar](../../docs/screenshots/kram-v6-listening.png) | ![More](../../docs/screenshots/kram-v6-level.png) |

Bakom **More** finns kurvan, fokusbandet och tre sidor: **Shape** (hur ljudet hålls),
**Level and group** (nivå och spår som följer med) och **Trigger and stereo** (vad kompressorn
lyssnar på).

## Spectral

En kompressor sänker allt på en gång: slår kicken, dyker cymbalerna också. **Spectral** håller bara det som sticker ut
och ger tillbaka nivån till resten. Kicken hålls, sången ligger kvar. En vass ton hålls, ackordet runt den ligger kvar.
Ett jämnt ljud hålls som en helhet, precis som vanligt.

Med **Side Chain** på vänds det: bara det som ligger i vägen för det andra spåret kliver åt sidan. Skicka sången
till sidokedjan på en matta, så sänks mattan där sången är och botten får ligga kvar.

Spectral arbetar i sexton band och lägger inte till någon fördröjning. På 0 % finns den inte alls. Topparna ut blir lite
högre med den på, för det som ges tillbaka hörs ju.

## Ride

**Ride** är en långsam hand på reglaget före kompressorn. Den jämnar ut vers och refräng (högst 10 dB upp eller ned),
så kompressorn får ett jämnare ljud att arbeta med. Den rör sig långsamt, så
fraserna behåller det mesta av sitt eget liv, och i pauser ligger den still.

## Grupp

Kram på flera spår kan hålla ihop. Välj samma **Group** (A, B, C eller D) på dem. När en ratt vrids för hand på
ett spår vrids den lika långt på de andra, och de behåller sina avstånd. Typens egna rattar följer med mellan spår som har samma
typ. Output, sidokedja och stereoläge är alltid spårets egna. Automation, förinställningar och ångra skickas inte vidare.
Det fungerar när värden kör pluginen i samma process, och det gör de flesta.

| Opto | FET | Bus |
|---|---|---|
| ![Opto](../../docs/screenshots/kram-v6-opto.png) | ![FET](../../docs/screenshots/kram-v6-fet.png) | ![Bus](../../docs/screenshots/kram-v6-bus.png) |

| Punch | Grit | Tube |
|---|---|---|
| ![Punch](../../docs/screenshots/kram-v6-punch.png) | ![Grit](../../docs/screenshots/kram-v6-grit.png) | ![Tube](../../docs/screenshots/kram-v6-tube.png) |

| Desk | Desk, More | Fokusband på |
|---|---|---|
| ![Desk](../../docs/screenshots/kram-v6-desk.png) | ![Desk, More](../../docs/screenshots/kram-v6-desk-more.png) | ![Fokusband](../../docs/screenshots/kram-v6-band.png) |

## Typerna

- **Clean**: exakt och osynlig. Lägger inte till någonting.
- **Opto**: ljus på en långsam cell. Mjuk på röster och bas: släpper först snabbt, sedan allt långsammare,
  och minns hur länge den har hållit. **Air** gör den känsligare för diskant, så vassa ord hålls tillbaka.
- **FET**: snabb och framåt. Ratio **All** är alla knappar intryckta på en gång: den pumpar och river.
- **Bus**: binder ihop en hel mix. Release **Auto** följer musiken.
- **Punch**: släpper igenom slaget och tar sedan tag. Attack och release sköter sig själva: ju starkare
  slag, desto snabbare.
- **Grit**: en egen kurva för varje ratio, från mycket mjuk till **Flat** som krossar allt. **Harmonics**
  lägger till jämna (Warm) eller udda (Edge) övertoner, och **Ear** hör det vassa i mellanregistret starkare.
- **Tube**: långsam, bred och tät. Sex tidslägen; 5 och 6 är snabba efter slag och tålmodiga efter
  refränger. **Curve** går från en fast gräns till en lång, mjuk sluttning.
- **Desk**: fast, med basen kvar. **Weight** gör att kompressorn hör mindre bas, så botten förblir stor.
  **Sense** väljer om den lyssnar på det som går in (exakt) eller det som kommer ut (mjukt).

**Threshold** betyder samma nivå i alla typer, så det går att byta typ medan man lyssnar och jämföra rättvist.

## Auto release

Knappen **Auto** vid Release låter musiken styra hur snabbt kompressorn släpper: snabbt efter enstaka slag,
långsamt där ljudet är starkt hela tiden. Då pumpar den oftast mindre utan att hålla sämre. Release-ratten finns kvar
och bestämmer hur snabbt det går i stort. I Bus är Auto sista steget på Release.

Knappen finns i de fem typer som har en Release-ratt: Clean, FET, Bus, Grit och Desk. Opto, Punch och Tube
(läge 5 och 6) följer alltid musiken av sig själva.

## Auto threshold

Med **Auto** vid Threshold följer gränsen hur starkt ljudet är. Då hålls en svag vers lika mycket som en stark
refräng, och en förinställning fungerar vilken nivå spåret än har. Threshold-ratten bestämmer fortfarande hur mycket
som hålls. Efter ett byte av låtdel tar det några sekunder innan gränsen har hunnit ikapp. Tystnad rör den inte.

## Range och Up

- **Range** är taket för hur mycket ljudet får dämpas. På 6 dB dämpas det aldrig mer än 6 dB, hur starkt det än blir.
- **Up** gör tvärtom mot en vanlig kompressor: den lyfter det som ligger under Threshold. Rum, efterklang och svaga
  ord kommer fram medan topparna ligger kvar. Nästan helt tysta ställen lämnas i fred, så bruset inte lyfts.
  Displayen visar lyftet i grönt bredvid dämpningen.

![Up och auto threshold](../../docs/screenshots/kram-v6-up.png)

## Pump i takt med låten

**Tempo Pump** dämpar ljudet på varje taktdel, från 1/1 till 1/16, även punkterat och trioler. Det behövs ingen kick
i sidokedjan. Threshold, Ratio och Range bestämmer hur djupt, **Pump Length** hur länge, och Release hur det
kommer tillbaka. Fungerar i alla typer.

![Pump i takt med låten](../../docs/screenshots/kram-v6-pump.png)

## Mitt och sidor

**Stereo** väljer vad kompressorn arbetar på: **Left/Right**, **Mid/Side** (mitten och sidorna hålls var för sig),
**Mid Only** eller **Side Only** (den andra delen rörs inte).

## Autogain

Autogain gör ljudet lika starkt in och ut, mätt som örat hör det. Den lyssnar längre och längre medan
inställningarna står still och lägger sig sedan till ro, så den inte motarbetar kompressorn. **Output** ligger
ovanpå.

## Sidokedja

Pluginet har en sidokedjeingång. Med **Side Chain** på bestämmer ett annat spår när det ska kompressas.
**SC Low Cut** tar bort bas ur det som kompressorn hör, och **SC Listen** låter dig höra det.

## Parametrar

Parameter-id:n är stabila och får aldrig ändras eller återanvändas. Varje typ har egna reglage, så en
sparad inställning betyder alltid samma sak även om fler typer läggs till.

| Id | Namn | Område | Standard |
|---|---|---|---|
| `type` | Type | Clean / Opto / FET / Bus / Punch / Grit / Tube / Desk | Clean |
| `threshold` | Threshold | −60–0 dB | −20 dB |
| `autoThreshold` | Auto Threshold | Off / On | Off |
| `range` | Range (alla typer) | 0–40 dB, 40 = av | Av |
| `up` | Up (alla typer) | 0–18 dB | 0 dB |
| `ride` | Ride (alla typer) | 0–100 % | 0 % |
| `spectral` | Spectral (alla typer) | 0–100 % | 0 % |
| `group` | Group | Off / A / B / C / D | Off |
| `oneKnob` | One Knob | Off / On | Off |
| `amount` | Compression (ratten i One Knob) | 0–100 % | 40 % |
| `stereoMode` | Stereo Mode | Left/Right / Mid/Side / Mid Only / Side Only | Left/Right |
| `pump` | Tempo Pump | Off / 1/1 / 1/2 / 1/4 dot / 1/4 / 1/4 trip / 1/8 dot / 1/8 / 1/8 trip / 1/16 | Off |
| `pumpLength` | Pump Length | 1–90 % av steget | 20 % |
| `mix` | Mix | 0–100 % | 100 % |
| `color` | Color (typens egna övertoner och ton) | 0–200 % | 100 % |
| `link` | Stereo Link | 0–100 % | 100 % |
| `scLowCut` | Side Chain Low Cut | 20–500 Hz (log), 20 = av | Av |
| `scExternal` | External Side Chain | Off / On | Off |
| `scListen` | Side Chain Listen | Off / On | Off |
| `lookahead` | Lookahead (alla typer) | Off / 1 / 3 / 5 / 10 ms | Off |
| `cleanRatio`, `cleanAttack`, `cleanRelease` | Clean Ratio, Attack, Release | 1–20, 0,05–200 ms, 5–2000 ms | 4, 10 ms, 120 ms |
| `cleanKnee`, `cleanAuto` | Clean Knee, Auto Release | 0–24 dB, Off / On | 6 dB, Off |
| `optoMode`, `optoAir` | Opto Mode, Air | Compress / Limit, 0–100 % | Compress, 0 % |
| `fetRatio` | FET Ratio | 4:1 / 8:1 / 12:1 / 20:1 / All | 4:1 |
| `fetAttack`, `fetRelease` | FET Attack, Release | 1–7 (7 är snabbast) | 4, 5 |
| `fetAuto`, `gritAuto`, `deskAuto` | FET / Grit / Desk Auto Release | Off / On | Off |
| `busRatio` | Bus Ratio | 2:1 / 4:1 / 10:1 | 4:1 |
| `busAttack` | Bus Attack | 0,1 / 0,3 / 1 / 3 / 10 / 30 ms | 10 ms |
| `busRelease` | Bus Release | 0,1 / 0,3 / 0,6 / 1,2 s / Auto | Auto |
| `punchRatio` | Punch Ratio | 1–20 | 4 |
| `gritRatio` | Grit Ratio | 2:1 / 3:1 / 4:1 / 6:1 / 10:1 / 20:1 / Flat | 6:1 |
| `gritAttack`, `gritRelease` | Grit Attack, Release | 0–10 (0 är snabbast) | 5, 4 |
| `gritHarmonics`, `gritEar` | Grit Harmonics, Ear | Clean / Warm / Edge, Off / On | Clean, Off |
| `tubeTime`, `tubeCurve` | Tube Time, Curve | 1–6, 0–100 % | 2, 40 % |
| `deskRatio` | Desk Ratio | 1.5:1 / 2:1 / 3:1 / 4:1 / 6:1 / 10:1 / Limit | 4:1 |
| `deskAttack` | Desk Attack | 0,03 / 0,1 / 0,3 / 1 / 3 / 10 / 30 ms | 3 ms |
| `deskRelease` | Desk Release | 0,05 / 0,1 / 0,2 / 0,5 / 1 / 2 s | 0,2 s |
| `deskKnee`, `deskWeight`, `deskSense` | Desk Knee, Weight, Sense | Soft / Medium / Hard, Even / More / Most, Back / Forward | Medium, More, Forward |
| `output` | Output | −24–+24 dB (steg 0,1) | 0 dB |
| `bypass` | Bypass | Off / On | Off |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Ljudkvalitet

- De färgade typerna räknar på 4x samplingsfrekvens. Det som viks tillbaka från en stark 7 kHz-ton ligger
  under −80 dB i alla typer. Clean lägger inte till övertoner.
- **Latens 28 sampel** (0,6 ms vid 48 kHz) plus Lookahead, rapporterad till värden. Torr och våt är i fas, och
  Mix 0 % är exakt insignalen, fördröjd med latensen.
- Värdens blockstorlek ändrar ingenting, och rörelsen är densamma från 44,1 till 192 kHz (högst 0,05 dB skillnad).
- CPU vid 48 kHz stereo: under 1 % av en kärna för Clean, 2–6 % för de andra, omkring 7 % för den tyngsta med allt på.

## Förinställningar och slumpning

26 fabriksförinställningar för sång, trummor, bas, gitarr, klaviatur, mix och sidokedja. Threshold är ratten att röra först när en är laddad. Användarförinställningar sparas i `%APPDATA%\Little Red Cabin\Kram\Presets`.

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
