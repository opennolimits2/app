@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "PLATFORM=windows_x64"
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "PLATFORM=windows_arm64"
if /i "%PROCESSOR_ARCHITEW6432%"=="ARM64" set "PLATFORM=windows_arm64"
if not exist "tools\nolimits-nlp_%PLATFORM%.exe" set "PLATFORM=windows_x64"
set "NLP=tools\nolimits-nlp_%PLATFORM%.exe"
set "DEFAULT=C:\Program Files (x86)\Steam\steamapps\common\NoLimits 2"
echo Open NoLimits 2 setup
echo.
echo Enter the path of your NoLimits 2 folder (the folder that contains "data"),
echo or drag the folder into this window.
echo Press Enter to use: %DEFAULT%
set "SOURCE="
set /p "SOURCE=> "
if not defined SOURCE set "SOURCE=%DEFAULT%"
set "SOURCE=%SOURCE:"=%"
if "%SOURCE:~-1%"=="\" set "SOURCE=%SOURCE:~0,-1%"
if not exist "%SOURCE%\data\data2000.nlpx" (
    echo.
    echo Not found: "%SOURCE%\data\data2000.nlpx"
    pause
    exit /b 1
)
set "REQUIRED=2.6.9.0"
set "FOUND="
set "VERSION_LINE="
for /f "delims=" %%L in ('findstr /c:"Version v" "%SOURCE%\readme.txt" 2^>nul') do if not defined VERSION_LINE set "VERSION_LINE=%%L"
if defined VERSION_LINE set "VERSION_LINE=%VERSION_LINE:*Version v=%"
if defined VERSION_LINE for /f "tokens=1" %%V in ("%VERSION_LINE%") do set "FOUND=%%V"
if not "%FOUND%"=="%REQUIRED%" (
    echo.
    if defined FOUND (
        echo Found NoLimits 2 v%FOUND%, Open NoLimits 2 requires v%REQUIRED%. Please update NoLimits 2.
    ) else (
        echo Open NoLimits 2 requires NoLimits 2 v%REQUIRED%. Please update NoLimits 2.
    )
    pause
    exit /b 1
)
echo.
echo Copying game files from "%SOURCE%" ...
for %%D in ("altpac demos" cartextures controller_config openvr parks plugins "scene objects" telemetry) do (
    if exist "%SOURCE%\%%~D" robocopy "%SOURCE%\%%~D" "%%~D" /E /NFL /NDL /NJH /NJS /NP > nul
)
if exist "%SOURCE%\help" (
    move help help_update > nul
    robocopy "%SOURCE%\help" help /E /NFL /NDL /NJH /NJS /NP > nul
    robocopy help_update help /E /NFL /NDL /NJH /NJS /NP > nul
    rmdir /s /q help_update
)
for %%F in ("EULA.txt" "readme.txt" "DO NOT ADD OR CHANGE ANY FILES.txt") do (
    if exist "%SOURCE%\%%~F" copy /y "%SOURCE%\%%~F" . > nul
)
echo.
echo Converting game data, this takes a few minutes ...
for %%F in ("%SOURCE%\data\*.nlpx" "%SOURCE%\data\*.nlpz") do (
    %NLP% convert "%%~fF" "data\%%~nF.nlp" || goto failed
)
echo.
echo Done. Start app\open_nolimits2_%PLATFORM%.exe
pause
exit /b 0
:failed
echo.
echo Conversion failed.
pause
exit /b 1
