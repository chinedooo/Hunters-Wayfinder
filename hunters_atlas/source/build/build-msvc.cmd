@echo off
rem Builds hunters_atlas.addon64 with Microsoft's compiler (Visual Studio 2022, x64). Run it in this folder from a "x64 Native Tools" prompt.
rem VULKAN, JSON and RESHADE: the header folders, as in build.sh.
setlocal
set S=..
set N=%S%\native
set G=%N%\gpu\third_party\imgui
if not exist objm mkdir objm
set W=/nologo /c /O2 /MT /EHsc /utf-8 /bigobj /Brepro /Zc:__cplusplus /Zc:preprocessor /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS /Foobjm\ /Iinc
set F=%W% /std:c++latest /DWIN32_LEAN_AND_MEAN /DIMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS /I"%VULKAN%" /I"%JSON%" /I%S%\compact /I%S%\atlas2 /I%N%\gpu\shim /I%N%\src /I%G% /I%G%\backends
set BAD=0
cl %W% /std:c++20 /W3 /I"%RESHADE%" %S%\lantern\lantern.cpp || set BAD=1
cl %F% %S%\lantern\map.cpp || set BAD=1
cl %F% /DIMGUI_IMPL_VULKAN_NO_PROTOTYPES %S%\compact\vector_backend.cpp || set BAD=1
cl %W% sha256.c || set BAD=1
cl %F% /MP %S%\compact\bbport_map.cpp %S%\compact\map_vector.cpp %N%\gpu\shim\bbport_map_art.cpp %N%\gpu\shim\bbport_map_controller.cpp %N%\gpu\shim\bbport_map_features.cpp %N%\gpu\shim\bbport_atlas_menu.cpp unzip.cpp %G%\imgui.cpp %G%\imgui_draw.cpp %G%\imgui_tables.cpp %G%\imgui_widgets.cpp || set BAD=1
ml64 /nologo /c /Foobjm\sysv.obj %S%\lantern\sysv.asm || set BAD=1
rc /nologo /foobjm\version.res version.rc || set BAD=1
lib /nologo /def:sdl3.def /machine:x64 /out:objm\sdl3.lib || set BAD=1
lib /nologo /def:vulkan-1.def /machine:x64 /out:objm\vulkan-1.lib || set BAD=1
if %BAD%==1 exit /b 1
link /nologo /dll /Brepro /opt:ref /opt:icf /out:hunters_atlas.addon64 /implib:objm\out.lib objm\*.obj objm\version.res objm\sdl3.lib objm\vulkan-1.lib bcrypt.lib user32.lib shell32.lib || exit /b 1
