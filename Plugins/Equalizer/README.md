<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <b>Sila</b> &nbsp;·&nbsp;
  <a href="../../Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <a href="../../Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Sila

*Sila: som när solljuset silar genom löven.*

En equalizer med upp till 24 band som du ritar direkt i spektrumet. Varje band kan vara stilla, röra
sig med musiken eller bara dämpa de toner som sticker ut. För den som är ny finns ett eget läge med sex rattar
och vardagliga ord.

![Sila](../../docs/screenshots/sila-v5-vocal.png)

**Star:** välj låtens stjärna, så gör de andra spåren plats för den medan låten spelar.

![Star](../../docs/screenshots/sila-v5-star.png)

| Dynamiskt band | Spektral dynamik | Vänster, höger, mitt och sida |
|---|---|---|
| ![Dynamiskt](../../docs/screenshots/sila-v5-dynamic.png) | ![Spektralt](../../docs/screenshots/sila-v5-spectral.png) | ![Stereo](../../docs/screenshots/sila-v5-stereo.png) |

| Sketch: en kurva i ett drag | Match: klangen i en referens | Random: tärningen bestämmer |
|---|---|---|
| ![Sketch](../../docs/screenshots/sila-v5-sketch.png) | ![Match](../../docs/screenshots/sila-v5-match.png) | ![Random](../../docs/screenshots/sila-v5-random.png) |

| Vår | Sommar | Höst | Vinter |
|---|---|---|---|
| ![Vår](../../docs/screenshots/sila-v5-spring.png) | ![Sommar](../../docs/screenshots/sila-v5-summer.png) | ![Höst](../../docs/screenshots/sila-v5-autumn.png) | ![Vinter](../../docs/screenshots/sila-v5-winter.png) |

| Wind: grenarna svajar | Morph: glid mellan två kurvor | Grow: banden växer av sig själva |
|---|---|---|
| ![Wind](../../docs/screenshots/sila-v5-wind.png) | ![Morph](../../docs/screenshots/sila-v5-morph.png) | ![Grow](../../docs/screenshots/sila-v5-grow.png) |

| Follow: banden följer tonen | Blind test: hör du skillnaden? |
|---|---|
| ![Follow](../../docs/screenshots/sila-v5-follow.png) | ![Blind test](../../docs/screenshots/sila-v5-blind.png) |

| Neighbours: var två spår krockar | Piano under spektrumet | Calm med sidokedja |
|---|---|---|
| ![Neighbours](../../docs/screenshots/sila-v5-neighbours.png) | ![Piano](../../docs/screenshots/sila-v5-piano.png) | ![Calm med sidokedja](../../docs/screenshots/sila-v5-calm-room.png) |

| Calm | Calm med allt framme | Daylight |
|---|---|---|
| ![Calm](../../docs/screenshots/sila-v5-calm-simple.png) | ![Calm med allt framme](../../docs/screenshots/sila-v5-calm.png) | ![Daylight](../../docs/screenshots/sila-v5-daylight.png) |

## Ny eller van?

Första gången frågar Sila om du är ny eller redan kan EQ. Svaret sparas på datorn och gäller bara Sila. Låten
minns vilket läge den hade. Du byter när du vill under kugghjulet uppe till höger. Där finns också **Ask every
time** (Fråga varje gång), för datorer som många delar på. Båda lägena styr samma ljud: inget ändras när du byter.

![Välj läge](../../docs/screenshots/sila-v5-setup.png)

## Läget för den som är ny

På svenska eller engelska. Kurvan överst och rattarna under visar samma sak: rör den ena så rör sig den andra.

![Läget för den som är ny](../../docs/screenshots/sila-v5-learn.png)

- **Blommorna** är de fyra delarna. Dra i dem. Ängen under är ljudet, och solen går upp när det spelar.
- **Fyra delar, sex rattar:** bas, låg mitt, hög mitt och diskant. De två i mitten har också en ratt för *var*.
  Varje del går 12 dB upp eller ner.
- **Orden** sitter på sina platser i ljudet: muller, bommigt, grötigt, burkigt, nasalt, vasst, väsigt, frasigt.
  Mixarordet på engelska står under. Drar du långt frågar ordet dig, och drar du ner för mycket byts det:
  burkigt blir ihåligt.
- **Håll in ett ord** så överdrivs den platsen i ditt eget ljud. Resten sänks, så det blir högst 3 dB starkare där.
- **Raden längst ner** förklarar det du rör vid.
- **Jämför:** före och efter, lika starkt.
- **Dölj kurvan** när du vill öva på att bara lyssna.
- **Övning:** en plats i din låt överdrivs och du väljer vilket ord som passar. Fem rundor. Inget sparas.
- **Börja om** nollställer de fyra delarna.

| Håll in ett ord | Övning |
|---|---|
| ![Håll in ett ord](../../docs/screenshots/sila-v5-learn-word.png) | ![Övning](../../docs/screenshots/sila-v5-learn-exercise.png) |

De fyra delarna är band 21 till 24 i det fulla läget. Fler band låter som vanligt och räknas nere till höger på
kurvan. Har en del gjorts om till något annat i det fulla läget är dess rattar släckta. Ordens gränser är
ungefärliga och beror på ljudet. Övningen behöver att du spelar upp något: Sila har inga egna ljud.

## Tre sidor

I det fulla läget väljer du sida uppe till höger: **Bands**, **Calm** eller **Daylight**. Ljudet går genom Calm,
sedan Daylight och sist banden, vilken sida du än tittar på. En prick på knappen visar att sidan är på. Att byta sida
ändrar inget i ljudet.

## Calm

Lugnar det som ringer, sticker och skär. Calm letar hela tiden efter smala toner som sticker ut från båda sina
grannar och sänker dem.

Du behöver bara en ratt: **Depth**, hur mycket. **Listen** låter dig höra bara det som tas bort. Hör du mycket av själva
sången är det för mycket. Dra in strecken på sidorna för att bara arbeta mellan två frekvenser.

**More** visar resten. Står det **More \*** är något där ändrat. Valet gäller båda sidorna och sparas i projektet.

- **Sharpness:** brett och mjukt eller smalt och exakt. **Selectivity:** högt = bara det som sticker ut mest.
- **Speed:** hur snabbt den arbetar. **Release:** hur snabbt den släpper. Den tar tag direkt men släpper långsamt, över ett
  par sekunder, så att ljudet inte fladdrar. Båda går fortare i diskanten än i basen. **Mix:** blanda in det orörda ljudet.
- **Soft** är förlåtande och sparar anslagen. **Hard** tar i mer och går djupare.
- **Max cut:** så mycket får den sänka som mest. **Link:** 100 % = båda sidor sänks lika, 0 % = var för sig.
- **De fem blommorna:** dra upp där den ska vara ivrigare och ner där den ska vara försiktigare. Längst ner lämnar den
  platsen i fred. Hjulet över en blomma bestämmer hur långt den når.
- **Side chain:** gör plats för ett annat spår. Lägg Calm på musiken och skicka sången till sidokedjan, så sänks
  musiken bara där sången är.
- **Stereo, Left, Right, Mid, Side:** vilken del av stereobilden.

Dubbelklicka på en blomma eller ett streck för att nollställa. Styrkan på spåret spelar ingen roll. En ton som ligger ensam är
ljudet självt, så den sänks mindre än en som sticker ut ur en helhet. Calm är försiktigast i basen och ivrigast vid några kHz.

## Daylight

Släpper fram det som göms och håller tillbaka det som tar över, i hela ljudet på en gång och med ungefär samma styrka.

Två rattar räcker långt. **Reveal** lyfter det som ligger dolt bakom starkare ljud. **Hold back** sänker det som tar över.
Bakom **More** finns resten:

- **Tone:** mörkare eller ljusare. **Speed:** normalt som lugna händer på en
  equalizer, över ett par sekunder. Högt = följer musiken tätare.
- **Bias:** flyttar gränsen mellan de två. Uppåt lyfts mer, neråt hålls mer tillbaka.
- **Bass:** fyller på i botten när låten är tunn och slutar när det räcker.
- **Mix**, **Listen** och strecken på sidorna fungerar som i Calm.

Kurvan visar vad som ändras. Den lilla nivåjustering som håller styrkan jämn syns inte där.

## Star

Välj vilket spår som ska höras mest, till exempel sången. De andra spåren sänks bara där stjärnan hörs, och bara medan
den hörs. Ingen sidokedja behöver kopplas, och det ger ingen latens.

1. Lägg Sila på stjärnan och på de spår som ska göra plats.
2. Öppna **Star** i vilket som helst av dem och tryck på **Star** vid rätt spår. Första gången ställs de andra på 50 %.
3. Dra i reglagen för att bestämma hur mycket varje spår ger plats. Vid 100 % sänks det som mest 12 dB.

Den ljusa ytan högst upp i bilden visar vad spåret ger bort just nu.

- **Låt mastern och bussar som stjärnan går genom stå på 0 %.** Annars sänks stjärnan också. Spår som heter Master, Mix,
  Main, Bus eller Output lämnas på 0 % av sig själva.
- Det kräver att DAW:en kör pluginen tillsammans; en del håller dem isär.
- Volymreglaget i DAW:en kommer efter Sila och räknas inte med.
- Två exporter kan skilja sig lite, eftersom DAW:en själv väljer i vilken ordning spåren räknas.
- Valet sparas i projektet men inte i förinställningar.

## Live

Knappen **Live** gäller både Calm och Daylight. Då försvinner fördröjningen, så att du kan sjunga eller spela genom dem.
Calm och Daylight reagerar då lite senare, och datorn arbetar lite mer.

Utan **Live** ser de en bit framåt och hinner fram i tid, även till ett plötsligt slag. Ljudet får en liten fasvridning men
inget hörs före slaget. I **Linear Phase** är fasen orörd, men då kan ett svagt eko höras strax före hårda slag.

## I mastring

Börja med förinställningen **Master Daylight**: båda sidorna på, med lätt hand. Håll ändringarna på en eller två dB.
Välj **Linear Phase** om fasen ska vara orörd, även i Calm och Daylight när **Live** är av. **Resolution** på High är
noggrannast i basen. Utan **Live** ger Calm och Daylight 1280, 2560 eller 5120 samplingars latens vid 44,1 och 48 kHz
(Low, Medium, High), och 2048 till 8192 i Linear Phase. Sila har ingen limiter.

## Band

- **Tio former:** Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf, Flat Tilt och All Pass.
- **Frekvens** 10 Hz till 30 kHz, **gain** ±30 dB, **Q** 0,025 till 40.
- **Lutning** upp till 96 dB/oktav, även mellan de fasta stegen, och **Brickwall** för Low Cut och High Cut.
  Notch, Band Pass och All Pass går i hela steg.
- **Placering:** Stereo, Left, Right, Mid eller Side. Ett band kan delas i två med ett klick.
- **Gain-Q** gör klockor smalare ju mer gain de får.

## Dynamik

Vrid på **Dynamic** så rör sig bandet när ljudet blir starkt: nedåt med minus, uppåt med plus. Tröskeln
följer ljudet av sig själv (**Auto**) eller ställs för hand. **Attack** och **Release** på 50 % passar
bandets frekvens. Bandet kan lyssna på sidokedjan (**Side chain**) eller på ett eget frekvensområde
(**Free trigger**). Håll in **Listen** för att höra vad som styr det.

**Spectral** flyttar bara de toner som sticker ut inuti bandet. **Density** bestämmer hur smalt. Det ger latens.

## Fas

| Läge | Vad det gör | Latens |
|---|---|---|
| Zero Latency | Den analoga kurvan ända upp till 20 kHz, utan fördröjning | 0 |
| Natural Phase | Även den analoga fasen | 128 samplingar |
| Linear Phase | Ändrar nivån men lämnar fasen orörd | 3072 till 66560 samplingar vid 44,1 kHz |

I Linear Phase väljer **Resolution** hur noggrann basen är. Spektrala band, och dynamiska band i Linear
Phase, lägger till 2048 till 8192 samplingar. Latensen visas i raden längst ner och rapporteras till DAW:en.

## Så gör du

| Gest | Resultat |
|---|---|
| Dra i linjen | Nytt band |
| Dubbelklicka | Nytt band där du klickar: Low Cut längst till vänster, High Cut längst till höger, Notch långt ner |
| Alt, eller Alt + Shift, samtidigt | Dynamiskt band, eller spektralt |
| Dra i en punkt | Frekvens och gain. Shift = fint, Alt = en riktning, Ctrl = Q |
| Hjulet | Q, eller lutning för Low Cut och High Cut. Ctrl = gain, Alt = dynamik |
| Ctrl-klicka, Shift-klicka eller dra en ruta | Välj flera band |
| Alt-klicka på en punkt | Av eller på |
| Dubbelklicka på en punkt | Skriv värden: `2k`, `A4`, `C#3+13`, eller `2x`, `/2` och `50%`. Tab går vidare |
| Klicka i ett bands färgade yta | Väljer bandet |
| Dra i ringen vid ett dynamiskt band | Hur långt det rör sig |
| Klicka på en pianotangent | Det valda bandet flyttar till tonen. Pianot slås på under **Analyzer** |
| Högerklicka | Meny med form, lutning, placering, kopiera, dela och mer |
| Dra i frekvensskalan | Zooma och panorera. Dubbelklicka för att se allt |
| Håll in Solo | Hör bara det bandet arbetar med. Dra i sidled för att leta |

Delete tar bort, Ctrl + A väljer alla, och Ctrl + C och Ctrl + V flyttar band mellan fönster.

## Tools

Under **Tools** finns Sketch, Match, Random, Grow, Seasons, Morph och Blind test. Knappen visar namnet på det som är
öppet, och lyser också när Seasons, Wind eller Morph påverkar ljudet.

## Sketch

Rita kurvan du vill ha i ett enda drag, från sida till sida, så växer banden fram medan du ritar. På en tom
display är det bara att börja. Finns det redan band väljer du **Sketch** under **Tools** först.

- En kulle eller dal blir en Bell. Ju smalare du ritar, desto högre Q.
- Börjar eller slutar strecket en bit från 0 dB längst ut blir det en Low Shelf eller High Shelf.
- Går det ner mot botten där blir det en Low Cut eller High Cut, med lutning efter hur brant du ritar.
- Dra tillbaka i samma drag för att ta bort band, och rita vidare därifrån.
- Hela strecket är ett steg att ångra.

## Match

**Match** jämför spåret med en referens och gör de band som behövs för att klangen ska bli densamma.

1. Spela upp spåret. Sila lyssnar och bygger ett medelspektrum. Tystnad räknas inte.
2. Välj referens: sidokedjan (**Side chain**), samma spår på ett annat ställe i låten (**This track**) eller en
   ljudfil (**Audio file**). En ljudfil kan också släppas direkt på fönstret.
3. Den ljusa linjen visar skillnaden. Efter minst två sekunder ljud går det att trycka på **Match**. Längre
   lyssning, gärna en halv minut, ger ett säkrare resultat.
4. **Detail** väljer antalet band: få följer grunddragen, många följer detaljerna. Sila föreslår ett antal.
5. **Done** behåller banden, **Back** tar bort dem. Hela matchningen är ett steg att ångra.

Nivåskillnaden mellan ljuden lämnas orörd. Stereoband som redan finns räknas in, men inte deras dynamik och
inte band för bara vänster, höger, mitt eller sida.

## Random

Kör fast, eller vill bli överraskad? Välj **Random** under **Tools**.

1. **Mixing:** välj vad som ligger på spåret. Vocals, Kick, Snare, Hats and cymbals, Drum bus, Bass, Electric guitar,
   Acoustic guitar, Piano and keys, Synth lead, Pads and strings, Brass and winds, Full mix eller Anything.
2. **How wild:** till vänster några få försiktiga band där ljudet brukar behöva dem. Till höger upp till tio kraftiga
   band lite var som helst, även dynamiska band och band för bara mitt eller sida.
3. **Random** slår nya band. Tryck igen tills det låter kul.

- Ett nytt slag ersätter det förra. Band du har gjort själv, eller ändrat efter slaget, ligger kvar.
- Varje slag är ett steg att ångra, så det går att backa till ett som var bättre.
- Hela kurvan har ett tak, och ljudets viktigaste område urholkas aldrig helt. Vid fullt utslag är taket 15 dB, så
  håll ett öga på nivån.

## Seasons

En ring som färgar hela ljudet som en årstid. Dra runt året, så byter trädet löv, även i fönstrets överkant.

| Årstid | Låter |
|---|---|
| Spring | Lätt och luftigt, lite bredare |
| Summer | Varmt och fylligt |
| Autumn | Mörkt och mjukt |
| Winter | Klart och kallt, tunnare i basen |

Mitt emellan två årstider får du lite av båda. **How much season** bestämmer hur mycket. Ljudet är ungefär lika
starkt året runt. Årstiden ligger utanför banden, så de går att använda som vanligt.

## Wind

Finns på samma kort. Banden svajar sakta runt sina platser, var och en för sig: ljusa band är tunna kvistar och
rör sig mest, basen är stammen och rör sig minst. **Wind speed** går från ett svaj på 50 sekunder till fyra i
sekunden, eller i takt med låten (1/8 till 4 takter, räknat i 4/4). I takt låter samma ställe i låten likadant
varje gång. Utan band finns det inget som kan svaja.

## Morph

1. Gör en kurva och tryck på **Keep as target**.
2. Ändra banden till något annat.
3. Dra i reglaget: Sila glider från banden till målet, den streckade linjen.

Band som har en motsvarighet flyttar sig dit, resten växer fram eller tonar bort. **Swap** byter plats på banden och
målet. Reglaget går att automatisera, och latensen är densamma hela vägen. Målet sparas i projektet men inte i
förinställningar, och A och B delar på samma mål.

## Grow

Välj **Grow** under **Tools** och spela upp spåret. Efter ett par sekunder växer band fram där ljudet behöver dem: toner som
sticker ut dämpas, hål fylls försiktigt. Sila lyssnar vidare i upp till 16 sekunder och justerar. **How much grows**
vrider allt upp eller ner. Dina egna band ligger kvar, och allt som växt är ett steg att ångra.

Sila jämför bara ljudet med sig självt. Den vet inte vad som är meningen, så lyssna och ta bort det som inte passar.

## Neighbours

Lägg Sila på två spår och spela låten. **Neighbours** visar det andra spårets ljud i samma bild och märker ut var de
två vill ha samma plats. **Make room** sänker det här spåret lite på de värsta ställena, med högst tre mjuka band. Ångra tar
tillbaka allt i ett steg. Det kräver att DAW:en kör pluginen tillsammans; en del håller dem isär.

## Follow

Knappen under **Frequency**. Bandet flyttar sig till tonen som spelas (**Note**) eller en av dess övertoner (2 till 8).
Då kan du till exempel lyfta grundtonen i en basgång, vilken ton den än spelar. Bandet ligger kvar på sista tonen när det
blir tyst. Det fungerar med en ton i taget mellan 28 och 800 Hz: bas, sång, lead. Med ackord blir det gissningar.

## Blind test

Hör du verkligen skillnad? Sila spelar spåret med och utan equalizern, lika starkt och i hemlig ordning. Lyssna på
**Sound 1** och **Sound 2**, växla till ditt svar och tryck på **This one**. Efter tio rundor får du veta hur det
gick. Välj mellan att peka ut equalizern och att välja det som låter bäst.

Medan testet pågår är spektrumet efter equalizern och nivåmätaren dolda. Det starkare ljudet sänks till det svagares nivå.

Match och Grow räknar inte med Seasons, Wind, Morph, Follow, Calm eller Daylight.

## Raden längst ner

**Analyzer**, **Freeze** och **Grab** hör till sidan Bands. **Analyzer** visar ljudet före, efter och från sidokedjan. **Freeze** håller kvar det. **Grab** märker ut
topparna: dra i en topp så får den ett eget band. **Character** lägger till lite mättnad (Subtle, Warm).
Här finns också **Gain Scale**, balans (L/R eller M/S), utnivå, polaritet, **Auto gain** och **Bypass**.

Auto gain räknar på kurvan, inte på det uppmätta ljudet. Dynamiska rörelser räknas inte med.

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
