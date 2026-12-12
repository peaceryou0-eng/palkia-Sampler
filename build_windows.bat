@echo off
rem Build the VST3 with Visual Studio (2022 or newer is detected automatically)
cmake -B build -A x64
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
echo.
echo Built: build\DrumSampler_artefacts\Release\VST3\Drum Sampler.vst3
echo Copy it to: C:\Program Files\Common Files\VST3\
