#!/bin/sh
# Build RMiHARG.prx (Linux). Needs: clang, ld.lld, OpenOrbis PS4 toolchain, GoldHEN Plugins SDK.
#   export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain
#   export GOLDHEN_SDK=/path/to/GoldHEN_Plugins_SDK
#
# Two targets:
#   ./build.sh          → build/RMiHARG-public.prx  (license-gated, for distribution)
#   ./build.sh owner    → build/RMiHARG.prx          (your personal copy, no license check)
set -e
T=${OO_PS4_TOOLCHAIN:?set OO_PS4_TOOLCHAIN}; G=${GOLDHEN_SDK:?set GOLDHEN_SDK}
mkdir -p build

CF_BASE="-D__FINAL__=1 -D__USE_PRINTF__ --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -I$G/include -I$T/include -I."
LDFLAGS="-m elf_x86_64 -pie --script $T/link.x --eh-frame-hdr -L$T/lib -L$G -L$G/lib"
LIBS="-lSceLibcInternal -lGoldHEN_Hook -lkernel -lSceSysmodule -lSceUserService -lSceNet"

if [ "$1" = "owner" ]; then
    # ---- OWNER BUILD: no license check, never distribute ----
    echo "=== Building OWNER build (no license) ==="
    CF="$CF_BASE -DOWNER_BUILD"
    clang $CF -c main.c          -o build/main_owner.o
    clang $CF -c plugin_common.c -o build/plugin_common_owner.o
    ld.lld $LDFLAGS \
      $G/build/crtprx.o build/main_owner.o build/plugin_common_owner.o \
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
    clang $CF -c main.c          -o build/main.o
    clang $CF -c plugin_common.c -o build/plugin_common.o
    ld.lld $LDFLAGS \
      $G/build/crtprx.o build/main.o build/plugin_common.o \
      $LIBS -o build/RMiHARG-public.elf
    rm -f build/RMiHARG-public.oelf build/RMiHARG-public.prx
    $T/bin/linux/create-fself -in=build/RMiHARG-public.elf -out=build/RMiHARG-public.oelf \
      --lib=build/RMiHARG-public.prx --paid 0x3800000000000011
    echo "=== PUBLIC build done ==="
    ls -la build/RMiHARG-public.prx
fi
# NOTE: always give each new console copy a fresh name (RMiHARG-v2.prx etc.)
# The PS4 caches by filename — same name = old build may still load.
