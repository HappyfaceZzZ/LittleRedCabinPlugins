<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Shared/Resources/brand/source/White/Little-Red-Cabin-512-White.png">
    <img alt="Little Red Cabin" src="Shared/Resources/brand/source/Black/Little-Red-Cabin-512.png" width="300">
  </picture>
</p>

<p align="center">
  <b>Hem</b> &nbsp;·&nbsp;
  <a href="Plugins/Chorus/README.md">Chorus</a> &nbsp;·&nbsp;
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
      <a href="Plugins/Chorus/README.md"><img src="docs/screenshots/chorus_classic.png" alt="Chorus"></a>
      <h3><a href="Plugins/Chorus/README.md">Chorus</a></h3>
      Varm stereo-chorus med tre algoritmer: <b>Classic</b>, <b>Ensemble</b> och <b>Dimension</b>.
      Fokusband, autogain, 16 förinställningar, A/B och smart slumpning.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
    <td width="50%" valign="top">
      <a href="Plugins/L.U.P.P/README.md"><img src="Plugins/L.U.P.P/docs/images/hero.png" alt="L.U.P.P"></a>
      <h3><a href="Plugins/L.U.P.P/README.md">L.U.P.P</a></h3>
      Referens- och A/B-plugin för mix och mastring. Växla mellan din mix och referenslåtar med
      matchad loudness, och jämför ton, bredd, dynamik och fas band för band.
      <br><br><code>VST3</code> <code>Standalone</code> <code>Windows</code>
    </td>
  </tr>
</table>

### På gång

| | |
|---|---|
| **FLORA** | Modulär effektplattform där effekterna kopplas ihop i en kedja. Chorus är redan byggd för den. [Designanteckningar](Flora/README.md) |
| **Delay** | Nästa effekt. Den återanvänder Chorus fördröjningslinjer, modulation och tempo-synk |

## Bygga

Krav: Windows, Visual Studio 18 (eller 2022) med C++, CMake 3.22 eller senare och Ninja (följer med
Visual Studio). JUCE 8.0.18 laddas ned automatiskt av CMake.

| Plugin | Kommando (från repots rot) | Resultat |
|---|---|---|
| Chorus | `build.bat` | `build\LRCChorus_artefacts\Release\VST3\Chorus.vst3` |
| L.U.P.P | `cmake -S Plugins\L.U.P.P -B Plugins\L.U.P.P\build -G Ninja -DCMAKE_BUILD_TYPE=Release` och sedan `cmake --build Plugins\L.U.P.P\build` | `Plugins\L.U.P.P\build\LUPP_artefacts\Release\VST3\L.U.P.P.vst3` |

Installera genom att kopiera `.vst3`-mappen till `C:\Program Files\Common Files\VST3\`
(kräver administratörsrättigheter). Mer om bygge och tester finns på varje plugins sida.

## Struktur

```
Shared/          gemensam grund för effekterna
  Audio/           ren C++-DSP: effektmodul, fördröjning, filter, modulation, fokusband, autogain
  Parameters/      parameterdefinitioner, gemensamma parametrar, JUCE-brygga
  Presets/         förinställningar och A/B
  Randomization/   slumpprofiler, motor och lås
  UI/              tema, logga, rattar, kontroller, bandremsa, mätare, header och footer
  Resources/       typsnitt (SIL OFL) och varumärkesfiler (brand/source)
Effects/Chorus/  Chorus-DSP, parametrar, förinställningar och editorer
Plugins/
  Chorus/          VST3/Standalone-skal för Chorus
  L.U.P.P/         L.U.P.P, ett fristående CMake-projekt
Flora/           designanteckningar för FLORA
Tests/           tester för den gemensamma grunden och Chorus
docs/            skärmdumpar
```

Effekterna bygger på `Shared/`. L.U.P.P är fristående och beror inte på `Shared/` eller FLORA.
