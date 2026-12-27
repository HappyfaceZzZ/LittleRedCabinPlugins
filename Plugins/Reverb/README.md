<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <b>Norrsken</b> &nbsp;·&nbsp;
  <a href="../../Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <a href="../../Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Norrsken

*Norrsken: svenska för norrsken, ljusridåerna som rör sig över vinterhimlen.*

En ambient-reverb med sex lägen som bara finns för att göra saker vackra: **Shimmer**, **Bloom**,
**Cloud**, **Chorale**, **Swell** och **Echo**. Sex rattar räcker för det mesta: **Decay**,
**Size**, **Aurora** (lägets egen magi), **Crystals** (slumpen), **Air** (luft eller värme) och **Mix**. Svansen lever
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
terrakotta. Pre-delay, Bloom, Swell, ekona och Freeze syns i kurvan, och Crystals tänder små stjärnor
under den.

Varje bild ligger på en egen ljus platta, så att den syns lika bra på dagen som på natten.

![Norrsken](../../docs/screenshots/norrsken-v7-aurora-100.png)

| Aurora 0 % | Aurora 30 % | Aurora 70 % |
|---|---|---|
| ![Aurora 0](../../docs/screenshots/norrsken-v7-aurora-0.png) | ![Aurora 30](../../docs/screenshots/norrsken-v7-aurora-30.png) | ![Aurora 70](../../docs/screenshots/norrsken-v7-aurora-70.png) |

![Crystals](../../docs/screenshots/norrsken-v7-crystals.png)

| Bloom | Cloud | Chorale |
|---|---|---|
| ![Bloom](../../docs/screenshots/norrsken-v7-bloom.png) | ![Cloud](../../docs/screenshots/norrsken-v7-cloud.png) | ![Chorale](../../docs/screenshots/norrsken-v7-chorale.png) |

| Swell | Echo | Freeze | Avancerat läge |
|---|---|---|---|
| ![Swell](../../docs/screenshots/norrsken-v7-swell.png) | ![Echo](../../docs/screenshots/norrsken-v7-echo.png) | ![Freeze](../../docs/screenshots/norrsken-v7-freeze.png) | ![Avancerat](../../docs/screenshots/norrsken-v7-advanced.png) |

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
| `crystals` | Crystals | 0–100 % (0 = av) | Av |

Därtill de gemensamma `bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain` och `delta`.

## Lägena

Alla lägen delar en kärna: ett lågskärningsfilter, pre-delay, diffusion i allpassfilter, tidiga
reflexer från en stor sals väggar (olika på varje sida) och ett nät av sexton fördröjningslinjer
med återkoppling (FDN) med tvåbandsdämpning. Varje sida lyssnar på alla linjer två gånger, vid
slutet och en bit in, med egna tecken, så ett enda klick blir en tät, brusmjuk ström redan efter
en halv sekund och de två sidorna blir helt olika: svansen omsluter lyssnaren även från en
monokälla. Varje linje har ett eget allpassfilter som också rör sig, och linjerna vandrar
långsamt och slumpmässigt, så svansen aldrig fastnar i ett mönster. Efter kärnan ligger en
långsam stereochorus med två rörliga kopior per sida, som gör svansen bred och frodig. Varje läge
har sin egen storlek, rörelse, chorusdjup och färg
(Shimmer klar och kall, Bloom varm, Cloud mörk, Echo dov), ett eget steg före eller efter kärnan och en
egen betydelse för **Aurora**. Varje läge är en plats i Sverige, med något som inget annat läge gör:

- **Shimmer, norrsken över fjället** (Aurora = glitter): svansen klättrar i oktaver, och över 75 %
  Aurora kommer en svag kvint ovanför. Oktaven hörs som ridåer av ljus som långsamt vandrar mellan
  sidorna och skiftar i ljusstyrka. En oktav under ligger som mark. Tonhöjden flyttas med fyra
  överlappande, långa korn, så oktaven blir ren: deltonerna ligger över 20 dB över allt mellan dem.
- **Bloom, midsommarnatt** (Aurora = hur länge den öppnar sig): reverben växer fram efter varje ton,
  med toppen efter 0,15–2,5 s. Den börjar som en mörk glöd och öppnar sig mot ljuset, från
  skymning till gryning.
- **Cloud, dimma över en skogssjö** (Aurora = dimma och djup): ingen attack och inga ekon. Ljudet
  tonas in över 0,4–1,4 s under ett lågt lock, med en oktav under som sjöbotten och långsamma vågor
  (en var fjortonde sekund) som rullar från sida till sida. Air lyfter eller sänker locket.
- **Chorale, kör i en stenkyrka** (Aurora = kör): kören andas in (0,25–0,6 s), glider mellan oo, oh
  och ah och sjungs av tre röster per sida, som var och en glider några cent. Under dem sjunger
  basar en oktav ned, och ovanför en öppen kvint, varken dur eller moll. Över rösterna ligger
  andning: luften över 3,5 kHz.
- **Swell, nyckelharpa** (Aurora = hur långsamt tonen stryks fram): anslagen tas bort och varje ton
  tonas in över 0,1–2,5 s, som en stråke. Tolv resonanssträngar, en per halvton, klingar med när
  tonen stämmer med dem, så de följer vilken tonart som helst. De dämpas ett ögonblick vid varje
  nytt stråk.
- **Echo, ett rop över en frusen sjö** (Aurora = mängden svar): tre ekohuvuden med wow och flutter.
  Det första svaret är ropet självt. Varje svar därefter går genom isen en gång till, där höga toner
  hinner fram före låga, så de böjs till sjöisens fallande sång. Size styr ekotiden (110–430 ms).

**Crystals** lägger till slump i vilket läge som helst. Vid slumpvisa tillfällen klipps en skärva
(0,14–0,62 s) ut ur de senaste sekunderna och spelas upp på en egen plats mellan sidorna. Tre av fyra
spelas baklänges. En del flyttas en oktav eller en kvint, efter läget: gnistor uppåt i Shimmer, låga
skepnader i Cloud, kvinter i Chorale. Skärvorna hörs både direkt och genom rummet, och spelas in
igen, så att de splittras vidare. Högre värde ger fler och tätare skärvor. I Freeze klipps de ur den
hållna svansen. På 0 är ljudet exakt som utan Crystals.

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
- Med standardinställningar ligger alla lägen inom −4,5 till +3 dB från insignalen.
- Svansen rapporteras till värden (oändlig i Freeze).
- CPU: 5–7 % av en kärna vid 48 kHz stereo.

## Förinställningar och slumpning

27 fabriksförinställningar i fem kategorier (Ambient, Vocals, Pads, Keys, Guitar), minst tre per läge. Sex av dem är en plats per läge: Fell Winter, Midsummer Night, Forest Lake, Stone Church, Key Fiddle och Singing Ice. Tre är byggda kring Crystals: Splintered Light, Falling Upwards och Half-Remembered. Andra exempel är Northern Lights, Glass Cathedral, Slow Bloom, Endless Haze, Distant Choir, Volume Swell och Echo Galaxy. Freeze ingår aldrig i en förinställning. Användarförinställningar sparas i `%APPDATA%\Little Red Cabin\Norrsken\Presets`.

Slumpningen har sju profiler (Subtle, Warm, Lush, Vintage, Wide, Dreamy, Experimental). Mycket
långa svansar (över 15 s) får alltid Low Cut över 120 Hz och Mix under 70 %, och Output sänks lite
med Mix. Freeze slumpas aldrig. Läget kan låsas med låset bredvid namnet.

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
