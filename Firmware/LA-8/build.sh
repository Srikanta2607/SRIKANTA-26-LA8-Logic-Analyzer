#!/usr/bin/env bash
# Build outside the source tree. With Arm GNU, put arm-none-eabi-gcc on PATH.
set -euo pipefail
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to the Pico SDK 2.1.0 checkout}"
src=$(cd "$(dirname "$0")" && pwd)
build=${1:?Usage: build.sh ABSOLUTE_BUILD_DIRECTORY}
mkdir -p "$build"
build=$(cd "$build" && pwd)
if [[ -n ${LA8_XILINX_ROOT:-} ]]; then
    # The outer Vivado wrapper adds --gc-sections even to the boot2 link. Use
    # the vendor compiler launcher directly with the vendor's v6-M sysroot.
    toolbin="$build/compiler/bin"
    mkdir -p "$toolbin"
    for name in gcc g++ objcopy objdump; do
        launcher="$LA8_XILINX_ROOT/x86_64-oesdk-linux/usr/bin/arm-xilinx-eabi/arm-xilinx-eabi-$name"
        test -x "$launcher"
        flags=()
        if [[ $name == gcc || $name == g++ ]]; then
            flags=("--sysroot=$LA8_XILINX_ROOT/armv7r-xilinx-eabi" -fno-pie -no-pie)
        fi
        { printf '#!/usr/bin/env bash\nexec '; printf '%q ' "$launcher" "${flags[@]}"; printf '"$@"\n'; } > "$toolbin/arm-none-eabi-$name"
        chmod +x "$toolbin/arm-none-eabi-$name"
    done
    export PICO_TOOLCHAIN_PATH="$build/compiler"
fi
cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel 6
