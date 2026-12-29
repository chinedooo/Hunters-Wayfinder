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
echo Everything is in the right place.
echo.
echo Next: copy the line from READ ME FIRST.txt or the mod page, and paste it into Lantern Engine:
echo Settings - Diagnostics - Log, capture and extra variables - Extra variables.
goto end
:bad
echo.
echo Fix this first, then run this file again.
:end
echo.
if "%~1"=="" pause
