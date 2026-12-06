@echo off
rem Installs Raygun AutoTune V2 (VST3) into the system VST3 folder.
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "DEST=%CommonProgramFiles%\VST3"
if not exist "%DEST%" mkdir "%DEST%"
if exist "%DEST%\Raygun AutoTune V2.vst3" rmdir /s /q "%DEST%\Raygun AutoTune V2.vst3"
xcopy /e /i /y "%~dp0Raygun AutoTune V2.vst3" "%DEST%\Raygun AutoTune V2.vst3" >nul
echo.
echo Raygun AutoTune V2 is installed in %DEST%
echo Rescan plug-ins in your DAW.
pause
