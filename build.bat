@echo off
rem Builds Krusning (Chorus), Eko (Delay), Brasa (Saturator) and Norrsken (Reverb) and the tests with Visual Studio's compiler + Ninja.
rem Usage: build.bat [JUCE_DIR]
rem   JUCE_DIR is optional; without it JUCE 8.0.18 is downloaded by CMake.

setlocal
set VCVARS="C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist %VCVARS% set VCVARS="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
call %VCVARS% >nul || exit /b 1

cd /d "%~dp0"
set JUCE_ARG=
if not "%~1"=="" set JUCE_ARG=-DJUCE_DIR="%~1"

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLRC_BUILD_TESTS=ON %JUCE_ARG% || exit /b 1
cmake --build build --target LRCChorus_VST3 LRCChorus_Standalone ChorusDspTest ChorusPluginTest ChorusScreenshots LRCDelay_VST3 LRCDelay_Standalone DelayDspTest DelayPluginTest DelayScreenshots LRCSaturator_VST3 LRCSaturator_Standalone SaturatorDspTest SaturatorPluginTest SaturatorScreenshots LRCReverb_VST3 LRCReverb_Standalone ReverbDspTest ReverbPluginTest ReverbScreenshots LrcHostTest || exit /b 1
