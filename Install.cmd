@echo off
setlocal
set "SRC=%~dp0Discord Bridge.vst3"
set "COMMON64=%CommonProgramW6432%"
if not defined COMMON64 set "COMMON64=%CommonProgramFiles%"
set "DEST=%COMMON64%\VST3\Discord Bridge.vst3"
if not exist "%SRC%\Contents\x86_64-win\Discord Bridge.vst3" (
  echo Windows x64 VST3 not found beside this script. Use the Ready-to-install folder.
  pause
  exit /b 1
)
echo Close FL Studio before continuing.
echo This copies the VST3 only. VB-CABLE is installed separately.
echo Destination: "%DEST%"
pause
robocopy "%SRC%" "%DEST%" /E /NFL /NDL /NJH /NJS
if errorlevel 8 (
  echo Installation failed. Close FL Studio and right-click Install.cmd, Run as administrator.
  pause
  exit /b 1
)
echo Installed. Open FL Studio, Options, Manage plugins, Find installed plugins.
pause
