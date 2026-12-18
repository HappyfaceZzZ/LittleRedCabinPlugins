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
  <a href="Plugins/L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <a href="Flora/README.md">FLORA</a>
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
      <a href="Plugins/Saturator/README.md"><img src="docs/screenshots/brasa-v2-tube.png" alt="Brasa"></a>
      <h3><a href="Plugins/Saturator/README.md">Brasa</a> <sup>under arbete</sup></h3>
      En mättare med sex typer som väljs med bilder: <b>Tape</b>, <b>Tube</b>, <b>Iron</b>, <b>Clip</b>,
      <b>Phone</b> och <b>Saw</b>. Fyra rattar (Drive, Tone, Dynamics, Mix), 4x översampling med fasrätt
      torr signal, en display med kurva och övertoner. Fokusband, autogain, 18 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="Plugins/Reverb/README.md"><img src="docs/screenshots/norrsken-v4-aurora-100.png" alt="Norrsken"></a>
      <h3><a href="Plugins/Reverb/README.md">Norrsken</a> <sup>under arbete</sup></h3>
      En ambient-reverb med sex lägen som gör allt vackrare: <b>Shimmer</b>, <b>Bloom</b>, <b>Cloud</b>,
      <b>Chorale</b>, <b>Swell</b> och <b>Echo</b>. Fem rattar (Decay, Size, Aurora, Air, Mix), en levande
      svans, Freeze som fortsätter att skimra och ducking. Aurora-ratten för hela fönstret från dag till
      en natt med rörligt norrsken. Fokusband, autogain, 18 förinställningar.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
    </td>
  </tr>
</table>

### På gång

| | |
|---|---|
| **FLORA** | Modulär effektplattform där effekterna kopplas ihop i en kedja. Krusning och Eko är redan byggda för den. [Designanteckningar](Flora/README.md) |

## Bygga

Krav: Windows, Visual Studio 18 (eller 2022) med C++, CMake 3.22 eller senare och Ninja (följer med
Visual Studio). JUCE 8.0.18 laddas ned automatiskt av CMake.

| Plugin | Kommando (från repots rot) | Resultat |
|---|---|---|
| Krusning | `build.bat` | `build\LRCChorus_artefacts\Release\VST3\Krusning.vst3` |
| Eko | `build.bat` (samma bygge) | `build\LRCDelay_artefacts\Release\VST3\Eko.vst3` |
| Brasa | `build.bat` (samma bygge) | `build\LRCSaturator_artefacts\Release\VST3\Brasa.vst3` |
| Norrsken | `build.bat` (samma bygge) | `build\LRCReverb_artefacts\Release\VST3\Norrsken.vst3` |
| L.U.P.P | `cmake -S Plugins\L.U.P.P -B Plugins\L.U.P.P\build -G Ninja -DCMAKE_BUILD_TYPE=Release` och sedan `cmake --build Plugins\L.U.P.P\build` | `Plugins\L.U.P.P\build\LUPP_artefacts\Release\VST3\L.U.P.P.vst3` |

Installera genom att kopiera `.vst3`-mappen till `C:\Program Files\Common Files\VST3\`
(kräver administratörsrättigheter). Mer om bygge och tester finns på varje plugins sida.

## Struktur

```
Shared/          gemensam grund för effekterna
  Audio/           ren C++-DSP: effektmodul, fördröjning, filter, modulation, översampling, fokusband, autogain
  Parameters/      parameterdefinitioner, gemensamma parametrar, JUCE-brygga
  Presets/         förinställningar och A/B
  Randomization/   slumpprofiler, motor och lås
  UI/              tema, logga, rattar, kontroller, bandremsa, mätare, header och footer
  Plugin/          gemensamt VST3/Standalone-skal (processor och fönster) för alla effekter
  Resources/       typsnitt (SIL OFL) och varumärkesfiler (brand/source)
Effects/Chorus/  Krusnings DSP, parametrar, förinställningar och editorer
Effects/Delay/   Ekos (delay) DSP, parametrar, förinställningar och editorer
Effects/Saturator/ Brasas (mättare) DSP, parametrar, förinställningar och editor
Effects/Reverb/  Norrskens (reverb) DSP, parametrar, förinställningar och editor
Plugins/
  Chorus/          VST3/Standalone-skal för Krusning
  Delay/           VST3/Standalone-skal för Eko
  Saturator/       VST3/Standalone-skal för Brasa
  Reverb/          VST3/Standalone-skal för Norrsken
  L.U.P.P/         L.U.P.P, ett fristående CMake-projekt
Flora/           designanteckningar för FLORA
Tests/           tester för den gemensamma grunden, Krusning, Eko, Brasa och Norrsken
docs/            skärmdumpar
```

Effekterna bygger på `Shared/`. L.U.P.P är fristående och beror inte på `Shared/` eller FLORA.
