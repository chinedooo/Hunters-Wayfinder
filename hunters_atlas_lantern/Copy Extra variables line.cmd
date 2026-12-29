@echo off
setlocal DisableDelayedExpansion
set "HERE=%~dp0"
set "HERE=%HERE:~0,-1%"
set "BAD="
if not exist "%HERE%\..\engine\" set "BAD=1" & echo WRONG FOLDER: hunters_atlas and hunters_atlas_lantern must be in your Lantern Engine folder, next to Lantern Engine.exe.
if not exist "%HERE%\ReShade64.dll" set "BAD=1" & echo STILL MISSING: ReShade64.dll in this folder. Extract the download again. If it disappears again, your virus scanner may be removing it.
if not exist "%HERE%\hunters_atlas.addon64" set "BAD=1" & echo STILL MISSING: hunters_atlas.addon64 in this folder. Extract the download again. If it disappears again, your virus scanner may be removing it.
if not exist "%HERE%\..\hunters_atlas\maps-baked\atlas2-index.json" set "BAD=1" & echo STILL MISSING: hunters_atlas\maps-baked. Extract the whole download again.
if not exist "%HERE%\..\hunters_atlas\maps\atlas.json" set "BAD=1" & echo STILL MISSING: hunters_atlas\maps. Extract the whole download again.
if defined BAD goto bad
set "LINE=VK_INSTANCE_LAYERS=VK_LAYER_reshade VK_ADD_LAYER_PATH=..\hunters_atlas_lantern RESHADE_BASE_PATH_OVERRIDE=..\hunters_atlas_lantern"
<nul set /p "=%LINE%"| clip
echo.
echo Copied. Paste it into Lantern Engine: Settings - Diagnostics - Log, capture and extra variables - Extra variables.
echo.
echo %LINE%
goto end
:bad
echo.
echo Nothing was copied. Fix this first, then run this file again.
:end
echo.
if "%~1"=="" pause
