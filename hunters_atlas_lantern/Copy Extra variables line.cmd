@echo off
setlocal DisableDelayedExpansion
set "HERE=%~dp0"
set "HERE=%HERE:~0,-1%"
if not "%HERE: =%"=="%HERE%" (
  echo This folder's path contains a space, and Lantern's Extra variables cannot hold one:
  echo   %HERE%
  echo Move Lantern Engine to a path without spaces and run this again.
  goto end
)
if not exist "%HERE%\ReShade64.dll" echo STILL MISSING: ReShade64.dll in this folder. See step 3 in READ ME FIRST.txt.
if not exist "%HERE%\..\hunters_atlas\maps-baked\atlas2-index.json" echo STILL MISSING: the folder maps-baked from MikeTat1988's Lantern download. See step 2 in READ ME FIRST.txt.
if not exist "%HERE%\..\hunters_atlas\reference\maps\atlas.json" echo STILL MISSING: the folder reference from MikeTat1988's Lantern download. See step 2 in READ ME FIRST.txt.
set "LINE=VK_INSTANCE_LAYERS=VK_LAYER_reshade VK_ADD_LAYER_PATH=%HERE% RESHADE_BASE_PATH_OVERRIDE=%HERE%"
<nul set /p "=%LINE%"| clip
echo.
echo Copied. Paste it into Lantern Engine: Settings - Diagnostics - Log, capture and extra variables - Extra variables.
echo.
echo %LINE%
:end
echo.
if "%~1"=="" pause
