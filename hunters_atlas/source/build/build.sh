#!/bin/sh
# Builds hunters_atlas.addon64 with GCC (MinGW-w64, UCRT, 64-bit). Run it in this folder.
#   VULKAN   folder with vulkan/vulkan.h and vk_video/     (Vulkan-Headers 1.4.304, "include")
#   JSON     folder with nlohmann/json.hpp
#   RESHADE  folder with reshade_api_device.hpp            (ReShade 6.8.0, "include")
#   SDL3DLL  Lantern Engine's engine/out/SDL3.dll          VULKANDLL  C:/Windows/System32/vulkan-1.dll
: "${VULKAN:?}" "${JSON:?}" "${RESHADE:?}" "${SDL3DLL:?}"; VULKANDLL=${VULKANDLL:-/c/Windows/System32/vulkan-1.dll}
S=..; O=obj; N=$S/native; G=$N/gpu/third_party/imgui; rm -rf "$O"; mkdir -p "$O"
F="-std=c++23 -O2 -DNDEBUG -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Iinc -I$VULKAN -I$JSON -I$S/compact -I$S/atlas2 -I$N/gpu/shim -I$N/src -I$G -I$G/backends"
c() { "$@" -o "$O/$(basename "$f" | sed 's/\.[a-z]*$//').o" || echo "failed: $f"; }
f=$S/lantern/lantern.cpp; c g++ -std=c++20 -O2 -Wall -Wextra -Wno-attributes -Wno-cast-function-type -Iinc -I"$RESHADE" -c $f &
f=$S/lantern/map.cpp; c g++ $F -Wall -Wextra -Wno-missing-field-initializers -c $f &
f=$S/compact/vector_backend.cpp; c g++ $F -DIMGUI_IMPL_VULKAN_NO_PROTOTYPES -c $f &
f=sha256.c; c gcc -O2 -c $f &
for f in $S/compact/bbport_map.cpp $S/compact/map_vector.cpp; do c g++ $F -c $f & done; wait
for f in $N/gpu/shim/bbport_map_art.cpp $N/gpu/shim/bbport_map_controller.cpp $N/gpu/shim/bbport_map_features.cpp $N/gpu/shim/bbport_atlas_menu.cpp unzip.cpp; do c g++ $F -c $f & done; wait
for f in $G/imgui.cpp $G/imgui_draw.cpp $G/imgui_tables.cpp $G/imgui_widgets.cpp; do c g++ $F -c $f & done; wait
g++ -shared -static -s -o hunters_atlas.addon64 "$O"/*.o "$VULKANDLL" "$SDL3DLL" -lbcrypt
