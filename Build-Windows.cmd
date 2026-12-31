@echo off
setlocal
pushd "%~dp0"
where cmake.exe >nul 2>&1
if errorlevel 1 (
  echo Install CMake for Windows and add it to PATH. See BUILD.md.
  goto :failed
)
cmake -S . -B build-win64 -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :failed
cmake --build build-win64 --config Release --target DiscordBridge_VST3 bridge_core_tests bridge_processor_tests bridge_vst3_probe --parallel
if errorlevel 1 goto :failed
ctest --test-dir build-win64 -C Release --output-on-failure
if errorlevel 1 goto :failed
set "BUNDLE=build-win64\DiscordBridge_artefacts\Release\VST3\Discord Bridge.vst3"
if not exist "%BUNDLE%\Contents\x86_64-win\Discord Bridge.vst3" (
  echo ERROR: Windows x64 VST3 binary was not found.
  goto :failed
)
if not exist Ready-to-install mkdir Ready-to-install
robocopy "%BUNDLE%" "Ready-to-install\Discord Bridge.vst3" /E /NFL /NDL /NJH /NJS
if errorlevel 8 goto :failed
copy /Y Install.cmd Ready-to-install\Install.cmd >nul
copy /Y START_HERE.html Ready-to-install\START_HERE.html >nul
copy /Y LICENSE Ready-to-install\LICENSE.txt >nul
copy /Y THIRD_PARTY.md Ready-to-install\THIRD_PARTY.md >nul
copy /Y third_party\miniaudio\LICENSE Ready-to-install\miniaudio-LICENSE.txt >nul
if exist "third_party\JUCE\LICENSE.md" (
  copy /Y "third_party\JUCE\LICENSE.md" Ready-to-install\JUCE-LICENSE.md >nul
  copy /Y "third_party\JUCE\modules\juce_audio_processors\format_types\VST3_SDK\LICENSE.txt" Ready-to-install\VST3-LICENSE.txt >nul
) else (
  copy /Y "build-win64\_deps\juce-src\LICENSE.md" Ready-to-install\JUCE-LICENSE.md >nul
  copy /Y "build-win64\_deps\juce-src\modules\juce_audio_processors\format_types\VST3_SDK\LICENSE.txt" Ready-to-install\VST3-LICENSE.txt >nul
)
echo.
echo SUCCESS. Send the Ready-to-install folder to your friend, together with the source archive.
if /I not "%~1"=="--ci" pause
popd
exit /b 0
:failed
echo.
echo BUILD FAILED. See the error above and BUILD.md.
if /I not "%~1"=="--ci" pause
popd
exit /b 1
