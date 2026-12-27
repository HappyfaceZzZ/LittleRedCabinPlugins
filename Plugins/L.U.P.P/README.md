<p align="center">
  <a href="../../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <a href="../../Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <b>L.U.P.P</b>
</p>

# L.U.P.P — Level, Unity & Precision Plugin

![L.U.P.P](docs/images/lupp-hero-4.png)

Från **Little Red Cabin**. Ett referens- och A/B-plugin för mix och mastring. Lägg det sist på master-bussen, dra in referenslåtar och växla mellan din mix (A) och referensen (B) med matchad loudness. Det är en lupp för din mix.

Looken är varm och platt: en elfenbensvit kropp med mörkbruna skärmar, hårfina linjer och versala tangenter. **Salviagrön = A (mix)**, **terrakotta = B (referens)**, med ockra för matchning och markeringar. Loggan är Little Red Cabins: den handritade stugan med LITTLE / RED / CABIN i geometriska versaler, följd av L.U.P.P. Typsnitten (Inter och JetBrains Mono, båda SIL OFL) är inbäddade i pluginet, så det ser likadant ut på alla datorer.

## Sidor

![Alla sidor](docs/images/lupp-overview-4.png)

Analysytan har sju flikar. Bandisoleringen (dra i en frekvensgraf) fungerar på alla frekvenssidor, och A är alltid salviagrön och B terrakotta.

| Flik | Vad den visar |
|---|---|
| **Compare** | Jämför mixen med referensen (eller korridoren) i sju band: ton, bredd, dynamik och fas (med frekvensen för en smal fasdipp, så att den inte låter som att hela bandet är ur fas). Ger en matchningspoäng och konkreta förslag i klartext, till exempel "Add about 2.1 dB in the High mids (1.5k-5k Hz)" |
| **Playback** | Vågform för referensen med mixens toppar ovanpå, fyra cue-punkter, loopregion, zoom och short-term-loudness för A och B under vågformen |
| **Spectrum** | Ett mjukt, högupplöst spektrum: överlagrat eller separat, snitt eller live, korridor, B vs A |
| **Correlation** | Faskorrelation per band för A och B (rött där mixen är ur fas), korrelation för hela signalen, förlust vid mononedmixning och svagaste bandet |
| **Stereo Image** | Spectral pan (vänster/höger per band), stereobredd per band eller mid/side-spektrum, vektorskop för A och B |
| **Dynamics** | PSR över tid för A och B, banddynamik (hur mycket varje band rör sig, lägre = mer komprimerat), PSR/PLR/LRA |
| **Loudness** | Short-term och momentary över tid för A och B mot målnivån, tabell med integrated/max/LRA/true peak/PLR, streamingnormalisering för 8 tjänster med förhandslyssning |

### Smarta verktyg

- **Compare:** en bandvis jämförelse som visar var mixen skiljer sig och vad du kan göra åt det. Allt är nivåmatchat efter kurvornas egen loudness (ett tyst intro skjuter alltså inte hela jämförelsen snett) och bygger på mixens långtidssnitt sedan senaste reset
- **Blind test:** X och Y är mixen och referensen i slumpad ordning, fem rundor. Nivåmatchningen slås på automatiskt (det som är starkare låter alltid bättre), och analysen döljs tills testet är klart
- **Snapshot** (Spectrum): fryser mixens kurva som en streckad linje, så att du ser före och efter en ändring. Upp till 3 sparas, och de följer med projektet
- **Snabbguide** (H eller ?): alla kortkommandon och musgester. Den visas automatiskt första gången
- **Högerklick i referenslistan:** relinka en flyttad fil, visa i Utforskaren, flytta upp/ner, ta bort
- **True peak i mätarna:** gul över −1 dBTP, röd över 0
- **Dubbelklicka på en mätare** för att nollställa
- **Save image:** sparar en PNG av hela fönstret
- Fönstret öppnas i samma storlek som sist, och Add... kommer ihåg senaste mappen

### Kortkommandon

B växlar A/B, A startar Auto sync, 1–9 väljer referens, upp/ner byter till föregående/nästa referens, M slår av och på mono, S slår av och på side, L växlar mellan Sync och Loop, Tab byter sida, Esc stänger av bandet och H visar guiden. Pluginfönstret måste ha tangentbordsfokus.

### Playback

- **Sync:** referensen följer projektets tidslinje. Ett klick i vågformen flyttar referensen så att den punkten spelas där DAW:en står nu
- **Auto sync:** för att jämföra två versioner av samma låt (två mixar, mix mot master). Tryck på Auto sync och spela låten i DAW:en. L.U.P.P lyssnar på 8 sekunder av mixen, hittar samma ställe i referensen och ställer in startpunkten på samplet. Det spelar ingen roll var filerna börjar eller hur mycket tystnad de har i början. Har du redan spelat 8 sekunder utan att stoppa sker det direkt. Om en del av låten upprepas exakt väljs det ställe som ligger närmast den gamla startpunkten, och statusraden säger till. Hittas inte låten står det också där
- **To playhead:** referensen börjar där DAW:en står nu
- Referenser med en annan samplingsfrekvens än projektet räknas om när de laddas, med ett filter som är platt (inom 0,0001 dB upp till 18 kHz) och utan fördröjning, så de spelar exakt i tid och på rätt nivå
- **Loop:** referensen loopar sin loopregion så länge DAW:en spelar. Loopen är sömlös (5 ms crossfade vid varje varv)
- **Cue 1–4:** ett klick hoppar dit, Shift-klick sätter cue-punkten vid spelhuvudet och Alt-klick tar bort den. Cue-punkterna kan också dras i vågformen. **Loop 1-2** loopar mellan cue 1 och 2
- **Shift + dra** i vågformen skapar en loopregion. **Högerklick** öppnar en meny, **scrollhjulet** zoomar och **Shift + scroll** bläddrar
- Startpunkten kan vara negativ, för referenser som ska börja före projektets start

### Streamingnormalisering

Spotifys regler kommer från Spotify själva: −14 LUFS, höjning bara upp till 1 dB under full skala, och Loud-läget −11 LUFS med limiter. Apple Music (−16), YouTube (−14, sänker bara), TIDAL, Amazon Music och Deezer är observerade värden och märks med ~. Klicka på en rad för att lyssna på A och B med den tjänstens nivåjustering. Den ersätter då loudness-matchningen.

## Status

- [x] Upp till 16 referenser, dra och släpp in i pluginet (WAV, AIFF, FLAC, MP3, OGG, plus det Windows Media kan läsa)
- [x] Referenserna synkas med DAW:ens transport, med valbar startpunkt, knappen "To playhead" och Auto sync som hittar samma ställe i två versioner av en låt
- [x] A/B med 30 ms linjär crossfade: inga klick, och ingen nivåpuckel mellan två versioner av samma låt. Kortkommando **B** i pluginet, **1–9** väljer referens
- [x] EBU R128-mätning för båda sidor: momentary, short-term, integrated, LRA, sample peak, PLR och max-värden
- [x] Loudness-matchning: Ref → Mix, Mix → Ref, mål-LUFS och tystaste
- [x] **Match over**, i sidofältet: *Whole track* jämför hela referensen med det du har spelat av mixen (bäst för andra låtar). *Same passage* mäter båda över exakt samma spelade ställen (bäst för två versioner av samma låt: linjera dem med Auto sync först). Då stämmer nivån även om du bara har spelat versen, och direkt när du byter referens. I loopläget jämförs mixen med loopregionen
- [x] Monitorering: stereo, mono, vänster, höger och side
- [x] Referenslistan går att sortera med drag
- [x] Fritt skalbart fönster
- [x] Rendering/bounce släpper alltid igenom mixen orörd, så L.U.P.P kan aldrig råka hamna i en export
- [x] Allt sparas i projektet, och loudness-analysen cachas tills filen ändras

### Spektrumanalysator

- [x] Logaritmisk frekvensaxel 20 Hz–20 kHz, fyllda kurvor, tilt (0/3/4,5/6 dB/okt) och utjämning (1/12, 1/6 eller 1/3 oktav)
- [x] **Överlagrat:** A och B i samma graf. Ytan mellan dem färgas terrakotta där referensen har mer energi och salviagrön där mixen har mer
- [x] **Separat:** A överst, referenserna under
- [x] **Skillnad:** en enda kurva, referensen minus mixen, på ±12, ±8 eller ±5 dB. Över nollinjen har referensen mer (lägg till i mixen), under har mixen mer (ta bort). Breda skillnader på 2–3 dB syns tydligt här, fast de ser små ut bland hela spektrumet
- [x] **Omfång:** vanliga spektrumvyn kan visa 60, 36 eller 24 dB. De zoomade lägena följer den starkaste kurvan
- [x] **Snitt:** långtidsspektrum för hela referensfilen (räknas ut i bakgrunden när filen läggs in) och för mixen sedan senaste reset
- [x] **Live:** det som spelas just nu, med valbar hastighet
- [x] Upp till 4 referenser som egna kurvor (den valda plus tre till, som slås på med pricken i listan)
- [x] **Korridor:** snitt och spridning för valfritt antal referenser (C-knappen i listan avgör vilka som ingår)
- [x] Level match: alla kurvor visas som om låtarna vore lika starka. Snittkurvor matchas på kurvans egen loudness, live på integrated LUFS
- [x] Hovra över grafen för att se frekvens, ton, A, B och skillnaden B−A

### Bandisolering

- [x] **Dra i grafen** för att markera ett band. Det spelas solo direkt
- [x] **Solo / Mute:** lyssna bara på bandet, eller ta bort det
- [x] **Dra i kanterna** för att ändra bandet, **dra i mitten** för att flytta det och **scrolla** för att göra det smalare eller bredare
- [x] **Dubbelklick** lägger ett band på en oktav kring den frekvensen
- [x] **Alt + dra** lyssnar tillfälligt på ett band som följer musen, och släpp stänger av
- [x] **Esc** stänger av bandet
- [x] Brantheten är 24 eller 48 dB/okt (Linkwitz-Riley). I Mute-läge summeras allt utanför bandet platt
- [x] Bandet gäller A och B lika, så du kan A/B:a inom bandet
- [x] Etiketten visar **B vs A** inom bandet, alltså hur mycket starkare eller svagare referensen är där (nivåmatchat)
- [x] Alla bandparametrar går att automatisera

### Klickfritt

- [x] A/B-växling (30 ms equal-power)
- [x] Byte av referens under uppspelning: den gamla spelar tills den nya är laddad och tonas sedan ut över 10 ms
- [x] Hopp i tidslinjen (loop, klick i linjalen) och play/stopp: 5 ms crossfade från den gamla positionen
- [x] Bandet på/av och byte mellan Solo och Mute

## Installera

Installeras och uppdateras med [Stugan](../../Hub/README.md).
