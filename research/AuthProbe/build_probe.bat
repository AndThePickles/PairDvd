@echo off
rem Standalone research build. Local build by default.
setlocal enableextensions
pushd "%~dp0..\.." || exit /b 1
if not exist "OutputConsole.cpp" goto :fail
if "%XEDK%"=="" set "XEDK=C:\Program Files (x86)\Microsoft Xbox 360 SDK"
rem ATG framework lives under atg. Override %ATG_DIR% to use an external
rem checkout instead (must contain Common\*.h and Common\Release_LTCG\AtgFramework.lib).
if "%ATG_DIR%"=="" set "ATG_DIR=%CD%\atg"
if "%XEXTOOL%"=="" set "XEXTOOL=%CD%\tools\XexTool.exe"

for %%F in (AtgConsole.h AtgInput.h AtgUtil.h Release_LTCG\AtgFramework.lib) do (
  if not exist "%ATG_DIR%\Common\%%F" (
    echo Missing "%ATG_DIR%\Common\%%F"
    echo Check ATG_DIR or run AtgFramework-installer.bat from the PairDvd root.
    popd
    endlocal
    exit /b 1
  )
)
if not exist "%XEXTOOL%" (
  echo Missing "%XEXTOOL%". Check XEXTOOL or restore tools\XexTool.exe.
  popd
  endlocal
  exit /b 1
)

set "OUTDIR=bin\AuthProbe"
set "NAME=AuthProbe"

rem Xbox 360 title build: use the XBOX includes/libs only (NOT include\win32, which
rem is for host tools and whose xnamath.h rejects Xbox 360).
set "PATH=%XEDK%\bin\win32;%PATH%"
set "INCLUDE=%XEDK%\include\xbox;%XEDK%\include\xbox\sys"
set "LIB=%XEDK%\lib\xbox"

if not exist "%OUTDIR%" mkdir "%OUTDIR%"

set "DEFS=/DNDEBUG /D_XBOX /DXBOX /D_XBOX_CRT_DEPRECATE_INSECURE"
set "INCS=/I"%ATG_DIR%\Common" /I."
rem Debug only changes how our code is built. NDEBUG and /LTCG stay on so it still links
rem against the release libs (the prebuilt LTCG AtgFramework.lib and the SDK's).
set "CLCONFIG=/Zi /Od /Fd"%OUTDIR%\%NAME%_cl.pdb""
set "LINKCONFIG=/DEBUG /PDB:"%OUTDIR%\%NAME%.pdb" /OPT:REF /OPT:NOICF"
if /i "%~1"=="release" (
  set "CLCONFIG=/O2 /GL"
  set "LINKCONFIG=/RELEASE /OPT:REF /OPT:ICF"
)
set "CLFLAGS=/nologo /c %CLCONFIG% /EHsc /GF /Gy %DEFS% %INCS%"

echo [1/4] Compiling...
cl %CLFLAGS% /Fo"%OUTDIR%\main.obj"          research\AuthProbe\Probe.cpp || goto :fail
cl %CLFLAGS% /Fo"%OUTDIR%\OutputConsole.obj" OutputConsole.cpp || goto :fail

rem /XEX:NO is required: without it link.exe emits a finished XEX as the .exe, and imagexex
rem then ignores /section when given that as /IN. Same as the NAND flasher's project.
echo [2/4] Linking...
set "LIBS=AtgFramework.lib xapilib.lib vcomp.lib d3d9ltcg.lib d3dx9.lib xgraphics.lib xaudio2.lib x3daudioltcg.lib xmcoreltcg.lib xboxkrnl.lib xbdm.lib"
link /nologo /LTCG /subsystem:xbox /XEX:NO %LINKCONFIG% ^
  /LIBPATH:"%ATG_DIR%\Common\Release_LTCG" ^
  /OUT:"%OUTDIR%\%NAME%.exe" ^
  "%OUTDIR%\main.obj" "%OUTDIR%\OutputConsole.obj" %LIBS% || goto :fail

rem /section embeds font.xpr as the XEX resource AtgResource loads as "embed:\font"
rem (XGetModuleSection). Matches the flasher's <AdditionalSections>font=...,RO.
echo [3/4] Building XEX...
imagexex /NOLOGO /IN:"%OUTDIR%\%NAME%.exe" /OUT:"%OUTDIR%\%NAME%_img.xex" /CONFIG:xex.xml /section:font=font.xpr,RO || goto :fail

echo [4/4] Removing restrictions (devkit, unencrypted, uncompressed)...
"%XEXTOOL%" -r a -m d -e u -c u -o "%OUTDIR%\%NAME%.xex" "%OUTDIR%\%NAME%_img.xex" || goto :fail

echo.
echo BUILD OK -^> %OUTDIR%\%NAME%.xex
if /i not "%~1"=="deploy" goto :done
set "PROBE_DIR=devkit:\AuthProbe"
set "PROBE_FILE=%PROBE_DIR%\%NAME%.xex"
echo Copying "%OUTDIR%\%NAME%.xex" to "%PROBE_FILE%" on the default console...
"%XEDK%\bin\win32\xbcp.exe" /y /t "%OUTDIR%\%NAME%.xex" "%PROBE_FILE%" || goto :copy_failed
echo COPY OK -^> %PROBE_FILE%

:done
popd & endlocal & exit /b 0

:copy_failed
echo COPY FAILED - check XbCp and the default console.
echo If "%PROBE_DIR%" is a file, rename it before retrying.
echo Local build available at "%OUTDIR%\%NAME%.xex".
popd & endlocal & exit /b 2

:fail
echo.
echo BUILD FAILED (errorlevel %errorlevel%)
popd & endlocal & exit /b 1
