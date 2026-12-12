@echo off
rem Build the VST3 with Visual Studio 2022 (run from "x64 Native Tools Command Prompt" or a normal cmd)
cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
echo.
echo Built: build\DrumSampler_artefacts\Release\VST3\Drum Sampler.vst3
echo Copy it to: C:\Program Files\Common Files\VST3\
