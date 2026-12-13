@echo off
rem Build SyphonFilter2 Recompiled on this PC from your own discs (Windows x64).
rem   Build_From_Disc.cmd "C:\path\to\Syphon Filter 2 (USA) (Disc 1).cue" ["C:\path\to\SCPH1001.BIN"] ["...(Disc 2).cue"]
rem The arguments go in any order: the first .cue (or .chd) is Disc 1, a second one Disc 2, anything else the BIOS.
rem Without a Disc 2 argument, Disc 2 is looked for next to Disc 1 (same name with "Disc 2"); if it is not there
rem the script asks for it (Enter alone builds with Disc 1 only, which plays up to the disc change).
rem Double-click works too: it asks for the Disc 1 CUE. With a BIOS path it also compiles the SCPH-1001 backend.
rem The alternative to SyphonFilter2.exe (the setup launcher, the main way); also how to add Disc 2 to a build made
rem with Disc 1 only. Needs Python 3.11+ (py or python), else the Python SyphonFilter2.exe's setup installed.
rem Runs psxrecomp_cli.py generate (checks Disc 1, recompiles the game into generated\), scripts\kit_discs.py
rem (checks Disc 2 and records both discs in game.toml) and rebuild (downloads the portable cmake-clang toolchain
rem once, builds build-release\SyphonFilter2_Recompiled.exe).
rem Nothing is uploaded anywhere; the discs and BIOS stay where they are.
setlocal EnableExtensions
cd /d "%~dp0"

set "DISC="
set "DISC2="
set "BIOS="
:next_arg
if "%~1"=="" goto args_done
if /i "%~x1"==".cue" goto arg_disc
if /i "%~x1"==".chd" goto arg_disc
set "BIOS=%~f1"
shift
goto next_arg
:arg_disc
if defined DISC (set "DISC2=%~f1") else (set "DISC=%~f1")
shift
goto next_arg
:args_done

if defined DISC goto have_disc
set /p "DISC=Drag your Syphon Filter 2 (USA) Disc 1 .cue file here and press Enter: "
if not defined DISC goto no_disc
set "DISC=%DISC:"=%"
:have_disc
if not exist "%DISC%" goto no_disc
if defined DISC2 if not exist "%DISC2%" goto no_disc2
if defined BIOS if not exist "%BIOS%" goto no_bios

set "PY="
py -3 -c "import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)" >nul 2>nul
if not errorlevel 1 set "PY=py -3"
if not "%PY%"=="" goto have_py
python -c "import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)" >nul 2>nul
if not errorlevel 1 set "PY=python"
if not "%PY%"=="" goto have_py
rem No Python installed: the Python that SyphonFilter2.exe's setup brought with the build tools, if it ran here.
set "PACKPY=%USERPROFILE%\.local\share\retcomm\toolchains\cmake-clang-v1\latest\python\python.exe"
if not exist "%PACKPY%" goto no_py
set PY="%PACKPY%"
:have_py

for /f "usebackq delims=" %%v in ("VERSION") do set "VERSION=%%v"
echo == SyphonFilter2 Recompiled %VERSION%: build from "%DISC%"

if not defined BIOS %PY% psxrecomp\psxrecomp_cli.py generate --config game.toml --project-root "%CD%" --disc "%DISC%"
if defined BIOS %PY% psxrecomp\psxrecomp_cli.py generate --config game.toml --project-root "%CD%" --disc "%DISC%" --bios "%BIOS%"
if errorlevel 1 goto failed

rem Disc 2: checked against packaging\kit\disc2.toml, then both discs go in game.toml's [game] discs (disc change).
if defined DISC2 %PY% -I scripts\kit_discs.py --disc1 "%DISC%" --disc2 "%DISC2%"
if not defined DISC2 %PY% -I scripts\kit_discs.py --disc1 "%DISC%" --ask
if errorlevel 1 goto failed

rem The flavor of every SF2 build: PGXP hooks (always on in CMakeLists.txt), ENHANCED execution, SDL3. Keep in step
rem with build_from_disc.sh, scripts\build_kit_cache.sh and codegen_setup.c (kRebuildCmakeExtra).
%PY% psxrecomp\psxrecomp_cli.py rebuild --config game.toml --project-root "%CD%" --build-dir build-release --exe-basename SyphonFilter2_Recompiled --no-pgo --cmake-extra=-DPSX_EXECUTION_PROFILE=ENHANCED --cmake-extra=-DPSX_SDL_BACKEND=SDL3 --cmake-extra=-DPSX_PGXP_VARIANT=OFF --cmake-extra=-DBUILD_TESTING=OFF --cmake-extra=-DPSX_GAME_VERSION=%VERSION%
if errorlevel 1 goto failed
if not exist "build-release\SyphonFilter2_Recompiled.exe" goto failed

rem The notes, as in the local Windows package. Players start SyphonFilter2_Recompiled.exe (its launcher).
rem shaders\ is staged by the build itself (CMakeLists.txt); mods\bundled by the framework.
if exist "packaging\windows\HOW_TO_RUN.txt" copy /y "packaging\windows\HOW_TO_RUN.txt" "build-release\" >nul

echo.
echo Done. The game is in "%CD%\build-release". See HOW_TO_RUN.txt there.
echo Start it with SyphonFilter2_Recompiled.exe in that folder (it opens now).
explorer /select,"%CD%\build-release\SyphonFilter2_Recompiled.exe"
pause
exit /b 0

:no_disc
echo Disc not found: "%DISC%"
goto usage
:no_disc2
echo Disc 2 not found: "%DISC2%"
goto usage
:no_bios
echo BIOS not found: "%BIOS%"
goto usage
:usage
echo Usage: Build_From_Disc.cmd "C:\path\to\Syphon Filter 2 (USA) (Disc 1).cue" ["C:\path\to\SCPH1001.BIN"] ["C:\path\to\Syphon Filter 2 (USA) (Disc 2).cue"]
pause
exit /b 2
:no_py
echo Python 3.11 or newer is required: https://www.python.org/downloads/windows/
echo Tick "Add python.exe to PATH" in the installer, then run this again.
echo (Or double-click SyphonFilter2.exe instead: its setup brings its own Python.)
pause
exit /b 2
:failed
echo.
echo The build failed. The messages above say which step stopped.
pause
exit /b 1
