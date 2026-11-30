#!/bin/sh
# Build RMiHARG.prx (Linux). Needs: clang, clang++, ld.lld, OpenOrbis PS4 toolchain, GoldHEN Plugins SDK.
#   export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain
#   export GOLDHEN_SDK=/path/to/GoldHEN_Plugins_SDK
#
# Two targets:
#   ./build.sh          → build/RMiHARG-public.prx  (license-gated, for distribution)
#   ./build.sh owner    → build/RMiHARG.prx          (your personal copy, no license check)
set -e
T=${OO_PS4_TOOLCHAIN:?set OO_PS4_TOOLCHAIN}; G=${GOLDHEN_SDK:?set GOLDHEN_SDK}
mkdir -p build

# ---- Compiler flags ----
# PS4/FreeBSD target flags (matches GoldHEN Makefile exactly):
#   -isystem $T/include        : PS4 C headers (orbis/, libkernel, etc.)
#   -I/usr/include/x86_64-linux-gnu : glibc multiarch bits (bits/libc-header-start.h etc.)
#   -I$G/include               : GoldHEN SDK headers
#   -I.                        : project root (plugin_common.h, imgui_integration.h, etc.)
# C flags for main.c / plugin_common.c (need Linux glibc bits/ for host headers)
CF_BASE="-D__FINAL__=1 -D__USE_PRINTF__ -DNDEBUG --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 \
  -isystem $T/include -I$G/include -I/usr/include/x86_64-linux-gnu -I."

# C++ flags for ImGui — same headers as C, but with extra defines to suppress glibc redirects
# -U__USE_ISOC99 and -D__USE_ISOC99=0 stop glibc's stdio.h from remapping sscanf → __isoc99_sscanf
# IMGUI_DISABLE_DEFAULT_ALLOCATORS avoids new/delete which need libstdc++
CXX_BASE="$CF_BASE -fno-rtti -fno-exceptions -std=c++17 \
  -DIMGUI_DISABLE_OBSOLETE_FUNCTIONS -DNDEBUG \
  -DIMGUI_DISABLE_FILE_FUNCTIONS \
  -D_ISOC99_SOURCE=1 -U__REDIRECT_NTH -U__REDIRECT"

LDFLAGS="-m elf_x86_64 -pie --script $T/link.x --eh-frame-hdr -L$T/lib -L$G/build -L$G/lib --allow-shlib-undefined"
LIBS="-lSceLibcInternal -lGoldHEN_Hook -lkernel -lSceSysmodule -lSceUserService -lSceNet"

# ---- Dear ImGui source files (same set for owner and public) ----
IMGUI_SRCS="imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_widgets.cpp imgui/imgui_tables.cpp"

compile_imgui() {
    PREFIX="$1"
    CXX_FLAGS="$2"
    echo "  Compiling Dear ImGui..."
    clang++ $CXX_FLAGS -c imgui/imgui.cpp          -o build/imgui_${PREFIX}.o
    clang++ $CXX_FLAGS -c imgui/imgui_draw.cpp      -o build/imgui_draw_${PREFIX}.o
    clang++ $CXX_FLAGS -c imgui/imgui_widgets.cpp   -o build/imgui_widgets_${PREFIX}.o
    clang++ $CXX_FLAGS -c imgui/imgui_tables.cpp    -o build/imgui_tables_${PREFIX}.o
    echo "  Compiling PS4 backend..."
    clang++ $CXX_FLAGS -c imgui_ps4_backend.cpp     -o build/imgui_ps4_backend_${PREFIX}.o
    echo "  Compiling ImGui menu..."
    clang++ $CXX_FLAGS -c imgui_menu.cpp            -o build/imgui_menu_${PREFIX}.o
    echo "  Compiling ImGui integration bridge..."
    clang++ $CXX_FLAGS -c imgui_integration.cpp     -o build/imgui_integration_${PREFIX}.o
    # IMGUI_DISABLE_FILE_FUNCTIONS: ImGui disables all file I/O internally — no stubs needed
}

compile_shim() {
    PREFIX="$1"
    CF_FLAGS="$2"
    echo "  Compiling PS4 libc shim..."
    clang $CF_FLAGS -c ps4_libc_shim.c -o build/ps4_libc_shim_${PREFIX}.o
}

if [ "$1" = "owner" ]; then
    # ---- OWNER BUILD: no license check, never distribute ----
    echo "=== Building OWNER build (no license) ==="
    CF="$CF_BASE -DOWNER_BUILD"
    CXX="$CXX_BASE -DOWNER_BUILD"
    echo "  Compiling C sources..."
    clang   $CF  -c main.c          -o build/main_owner.o
    clang   $CF  -c plugin_common.c -o build/plugin_common_owner.o
    compile_shim owner "$CF"
    compile_imgui owner "$CXX"
    echo "  Linking..."
    ld.lld $LDFLAGS \
      $G/build/crtprx.o \
      build/main_owner.o \
      build/plugin_common_owner.o \
      build/ps4_libc_shim_owner.o \
      build/imgui_owner.o \
      build/imgui_draw_owner.o \
      build/imgui_widgets_owner.o \
      build/imgui_tables_owner.o \
      build/imgui_ps4_backend_owner.o \
      build/imgui_menu_owner.o \
      build/imgui_integration_owner.o \
      $LIBS -o build/RMiHARG.elf
    rm -f build/RMiHARG.oelf build/RMiHARG.prx
    $T/bin/linux/create-fself -in=build/RMiHARG.elf -out=build/RMiHARG.oelf \
      --lib=build/RMiHARG.prx --paid 0x3800000000000011
    echo "=== OWNER build done ==="
    ls -la build/RMiHARG.prx
else
    # ---- PUBLIC BUILD: license-gated, safe to share ----
    echo "=== Building PUBLIC build (license required) ==="
    CF="$CF_BASE"
    CXX="$CXX_BASE"
    echo "  Compiling C sources..."
    clang   $CF  -c main.c          -o build/main.o
    clang   $CF  -c plugin_common.c -o build/plugin_common.o
    compile_shim public "$CF"
    compile_imgui public "$CXX"
    echo "  Linking..."
    ld.lld $LDFLAGS \
      $G/build/crtprx.o \
      build/main.o \
      build/plugin_common.o \
      build/ps4_libc_shim_public.o \
      build/imgui_public.o \
      build/imgui_draw_public.o \
      build/imgui_widgets_public.o \
      build/imgui_tables_public.o \
      build/imgui_ps4_backend_public.o \
      build/imgui_menu_public.o \
      build/imgui_integration_public.o \
      $LIBS -o build/RMiHARG-public.elf
    rm -f build/RMiHARG-public.oelf build/RMiHARG-public.prx
    $T/bin/linux/create-fself -in=build/RMiHARG-public.elf -out=build/RMiHARG-public.oelf \
      --lib=build/RMiHARG-public.prx --paid 0x3800000000000011
    echo "=== PUBLIC build done ==="
    ls -la build/RMiHARG-public.prx
fi
# NOTE: always give each new console copy a fresh name (RMiHARG-v2.prx etc.)
# The PS4 caches by filename — same name = old build may still load.
