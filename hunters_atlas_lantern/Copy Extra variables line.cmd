@echo off
setlocal DisableDelayedExpansion
set "HERE=%~dp0"
set "HERE=%HERE:~0,-1%"
if not exist "%HERE%\ReShade64.dll" echo STILL MISSING: ReShade64.dll in this folder. See step 2 in READ ME FIRST.txt.
if not exist "%HERE%\..\hunters_atlas\maps-baked\atlas2-index.json" echo STILL MISSING: hunters_atlas\maps-baked. Extract the whole download into your Lantern Engine folder again.
if not exist "%HERE%\..\hunters_atlas\maps\atlas.json" echo STILL MISSING: hunters_atlas\maps. Extract the whole download into your Lantern Engine folder again.
set "LINE=VK_INSTANCE_LAYERS=VK_LAYER_reshade VK_ADD_LAYER_PATH=..\hunters_atlas_lantern RESHADE_BASE_PATH_OVERRIDE=..\hunters_atlas_lantern"
<nul set /p "=%LINE%"| clip
echo.
echo Copied. Paste it into Lantern Engine: Settings - Diagnostics - Log, capture and extra variables - Extra variables.
echo.
echo %LINE%
:end
echo.
if "%~1"=="" pause
