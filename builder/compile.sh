#!/bin/sh
set -eu
cd "$(dirname "$0")"
Z="${ZIG:-zig}"
mkdir -p build
test "$(wc -c <build/InitialD-084.idpkg)" -eq 33554500
flags="-std=c11 -O2 -Wall -Wextra -Werror"
compile_crypto() {
  "$Z" build-lib src/crypto.zig -static -O ReleaseSafe -lc -target "$2" -femit-bin="build/crypto-$1.a"
}
case "$1" in
 host)
    compile_crypto native native
    mkdir -p build/MacOS build/Resources
    cp build/InitialD-084.idpkg build/Resources/
    "$Z" cc $flags src/core.c src/macos.c build/crypto-native.a -o build/MacOS/builder
    cc -c src/embedded.S -o build/embedded.o
    "$Z" cc $flags src/core.c tests/driver.c build/embedded.o build/crypto-native.a -o build/driver
    ;;
 windows)
    compile_crypto windows x86_64-windows-gnu
    # Reassemble the read-only asset on every build, even with a warm compiler cache.
    sed "s@build/InitialD-084.idpkg@build/$(sha256sum build/InitialD-084.idpkg | cut -d' ' -f1).idpkg@" src/embedded.S > build/windows.S
    cp build/InitialD-084.idpkg "build/$(sha256sum build/InitialD-084.idpkg | cut -d' ' -f1).idpkg"
    "$Z" cc -target x86_64-windows-gnu $flags -municode -Wl,--subsystem,windows src/core.c src/windows.c src/version.rc build/windows.S build/crypto-windows.a -lbcrypt -lcomdlg32 -lcomctl32 -luser32 -lgdi32 -o build/InitialDRomBuilder-0.8.4.exe
    ;;
 macos)
    for pair in arm64:aarch64-macos.12.0 amd64:x86_64-macos.12.0; do
        name=${pair%:*}
        target=${pair#*:}
        compile_crypto "$name" "$target"
        # Omit debug symbols with local build paths before signing the two slices.
        "$Z" cc -s -target "$target" $flags -Wl,-headerpad,0x400 src/core.c src/macos.c "build/crypto-$name.a" -o "build/$name"
    done
    python3 -B assemble.py
    ;;
 *) echo "Choose host, windows or macos" >&2; exit 64;;
esac
