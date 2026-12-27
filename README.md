<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/logo-b-dark.png">
    <img alt="Little Red Cabin" src="docs/screenshots/logo-b.png" width="360">
  </picture>
</p>

<p align="center">
  <b>Hem</b> &nbsp;·&nbsp;
  <a href="Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="Plugins/Equalizer/README.md">Sila</a> &nbsp;·&nbsp;
  <a href="Plugins/Compressor/README.md">Kram</a> &nbsp;·&nbsp;
  <a href="Plugins/Loudness/README.md">Dunder</a> &nbsp;·&nbsp;
  <a href="Plugins/L.U.P.P/README.md">L.U.P.P</a>
</p>

# Little Red Cabin Plugins

Ljudplugins för mix och produktion, byggda med omsorg i en liten röd stuga.

Little Red Cabin gör verktyg som ska kännas varma och enkla att använda, men vara noggranna under
ytan. Formspråket är skandinaviskt 60/70-tal: elfenbensvit yta, mörkbruna skärmar, hårfina linjer
och lugna accentfärger. Varje effekt ska låta bra, vara ärlig och gå att lita på i en mix.

- **Ärliga jämförelser:** autogain håller nivån lika in och ut, så du hör effekten och inte en
  volymskillnad.
- **Precision där det behövs:** effekternas fokusband låter dem verka i ett valt frekvensområde,
  med fasrätta delningsfilter.
- **Tryggt i studion:** klickfri bypass och automation, och automatiska tester som körs mot den
  byggda VST3-filen, precis som en DAW laddar den.

## Installera

Allt installeras och uppdateras med **[Stugan](Hub/README.md)**: ladda ned `Stugan.exe` från [senaste utgåvan](https://github.com/HappyfaceZzZ/LittleRedCabinPlugins/releases/latest) och starta den. Allt är fortfarande under arbete, så ljud, utseende och inställningar kan ändras.

<a href="https://github.com/HappyfaceZzZ/LittleRedCabinPlugins/releases/latest"><img src="docs/screenshots/stugan-v2-updates.png" alt="Bild av programmet Stugan" width="640"></a>

*Bilden visar hur programmet ser ut. Klicka på den för att komma till nedladdningen.*

### Vad datorn behöver

- Windows 10 (version 1607) eller Windows 11, 64 bitar, och ett program som läser VST3.
- Vilken 64-bitars x64-processor som helst. Inga nyare instruktioner krävs.
- Inget grafikkort behövs. Fungerar inte grafikkortet ritar pluginen sina fönster med processorn, och
  tar det lugnare med det som rör sig om datorn är långsam. Ljudet går alltid före.
- På en äldre dator: välj 256 samplingar eller mer i ljudinställningarna, framför allt med Silas tyngsta lägen.

## Plugins

<table>
  <tr>
    <td width="50%" valign="top">
      <a href="Plugins/Chorus/README.md"><img src="docs/screenshots/krusning-v4-classic.png" alt="Krusning"></a>
      <h3><a href="Plugins/Chorus/README.md">Krusning</a></h3>
      Ringar på vattnet: en varm stereo-chorus med tre algoritmer: <b>Classic</b>, <b>Ensemble</b> och <b>Dimension</b>.
      Fokusband, autogain, 16 förinställningar, A/B och smart slumpning.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
      <a href="Plugins/Delay/README.md"><img src="docs/screenshots/eko-v5-tape.png" alt="Eko"></a>
      <h3><a href="Plugins/Delay/README.md">Eko</a></h3>
      Ett eko med tre algoritmer: <b>Tape</b> med glidande tonhöjd och bandmättnad, <b>Digital</b> rent
      och exakt, <b>Diffuse</b> som smetas ut mot en rumsklang. Ping-pong, tempo-synk, ducking, Freeze,
      fokusband och autogain som klarar ekosvansar. 17 förinställningar, A/B och smart slumpning.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="Plugins/L.U.P.P/README.md"><img src="Plugins/L.U.P.P/docs/images/lupp-hero-4.png" alt="L.U.P.P"></a>
      <h3><a href="Plugins/L.U.P.P/README.md">L.U.P.P</a></h3>
      Referens- och A/B-plugin för mix och mastring. Växla mellan din mix och referenslåtar med
      matchad loudness, och jämför ton, bredd, dynamik och fas band för band.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
      <a href="Plugins/Saturator/README.md"><img src="docs/screenshots/brasa-v5-tape.png" alt="Brasa"></a>
      <h3><a href="Plugins/Saturator/README.md">Brasa</a> <sup>under arbete</sup></h3>
      En mättare som brinner: den blir varmare när du tar i, och <b>Blaze</b> får den att flamma upp. Åtta typer: <b>Tape</b>, <b>Radio</b>, <b>Crush</b>, <b>Fold</b>,
      <b>Phone</b>, <b>Saw</b>, <b>Tube</b> och <b>Fuzz</b>. Fyra rattar (Drive, Tone, Dynamics, Mix), 4x översampling med fasrätt
      torr signal, en display med kurva och övertoner. Fokusband, autogain, 31 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="Plugins/Reverb/README.md"><img src="docs/screenshots/norrsken-v7-aurora-100.png" alt="Norrsken"></a>
      <h3><a href="Plugins/Reverb/README.md">Norrsken</a> <sup>under arbete</sup></h3>
      En ambient-reverb med sex lägen som gör allt vackrare: <b>Shimmer</b>, <b>Bloom</b>, <b>Cloud</b>,
      <b>Chorale</b>, <b>Swell</b> och <b>Echo</b>. Fem rattar (Decay, Size, Aurora, Air, Mix), en levande
      svans, Freeze som fortsätter att skimra och ducking. Aurora-ratten för hela fönstret från dag till
      en natt med rörligt norrsken. Fokusband, autogain, 27 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
      <a href="Plugins/Equalizer/README.md"><img src="docs/screenshots/sila-v5-vocal.png" alt="Sila"></a>
      <h3><a href="Plugins/Equalizer/README.md">Sila</a> <sup>under arbete</sup></h3>
      En equalizer med 24 band som du ritar direkt i spektrumet: tio former, dynamiska och spektrala band,
      vänster, höger, mitt och sida, och fas efter behov (utan latens, naturlig eller linjär).
      Rita en hel kurva i ett drag, matcha klangen i en referens, eller låt Calm och Daylight lugna och
      balansera ljudet av sig själva. Välj låtens stjärna, så gör de andra spåren plats. Har också ett läge för den som är ny.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="Plugins/Compressor/README.md"><img src="docs/screenshots/kram-v6-map.png" alt="Kram"></a>
      <h3><a href="Plugins/Compressor/README.md">Kram</a> <sup>under arbete</sup></h3>
      En kompressor som håller om ljudet på åtta sätt: <b>Clean</b>, <b>Opto</b>, <b>FET</b>, <b>Bus</b>, <b>Punch</b>,
      <b>Grit</b>, <b>Tube</b> och <b>Desk</b>. Den lyssnar på låten och visar en karta med en sol att dra i.
      <b>Spectral</b> håller bara det som sticker ut. Går att göra om till en enda ratt. Sidokedja, grupper, fokusband och 26 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
      <a href="Plugins/Loudness/README.md"><img src="docs/screenshots/dunder-v1-lift.png" alt="Dunder"></a>
      <h3><a href="Plugins/Loudness/README.md">Dunder</a> <sup>under arbete</sup></h3>
      Starkare utan högre toppar. <b>Fill</b> fyller ut vågorna under taket utan att pumpa, <b>Lift</b> lyfter det
      svaga, håller det starka och lägger till övertoner och bredd. Displayen visar hur mycket starkare det blev.
      Fokusband, rättvis jämförelse och 16 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
</table>
