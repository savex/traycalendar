#!/bin/bash
# Cross-compile TrayCalendar for Windows on an Apple Silicon Mac.
# Uses Apple clang, the lld bundled with Rust, and mingw-w64 headers/libs.
# Compiles in a temporary directory; only dist/ is written.
# Override if needed: MINGW=<mingw-w64 prefix>  LLD=<path to rust-lld>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MINGW="${MINGW:-/usr/local/Cellar/mingw-w64/11.0.1}"
LLD="${LLD:-$HOME/.rustup/toolchains/stable-aarch64-apple-darwin/lib/rustlib/aarch64-apple-darwin/bin/rust-lld}"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
mkdir -p "$ROOT/dist"
cp "$ROOT/hdays.dat" "$ROOT/dist/"
cp "$ROOT"/*.cpp "$ROOT"/*.h "$W"
# Prebuilt resources: no resource compiler is available with this toolchain.
# If TrayCalendar.rc changes, regenerate this file (rc.exe or windres).
cp "$ROOT/MyConfig/TrayCalendar.res" "$W"
cd "$W"
RES="$(clang -print-resource-dir)/include"
for a in i686 x86_64; do
  R="$MINGW/toolchain-$a"; M="$R/$a-w64-mingw32"
  G="$(dirname "$(ls "$R/lib/gcc/$a-w64-mingw32"/*/libgcc.a | head -1)")"
  if [ "$a" = i686 ]; then m=i386pe; n=x86; else m=i386pep; n=x64; fi
  for f in SystemTrayIcon TrayCalendar; do
    clang++ --target="$a-w64-mingw32" -nostdinc -nostdinc++ -isystem "$RES" -isystem "$M/include" \
      -DWIN32 -DNDEBUG -D_WINDOWS -DUNICODE -D_UNICODE -fno-exceptions -fno-rtti -w -Os -c "$f.cpp" -o "$f.$a.o"
  done
  "$LLD" -flavor gnu -m "$m" -Bstatic --subsystem windows -s -o "$ROOT/dist/TrayCalendar-mac-$n.exe" \
    "$M/lib/crt2.o" "SystemTrayIcon.$a.o" "TrayCalendar.$a.o" TrayCalendar.res -L"$M/lib" -L"$G" \
    --start-group -lstdc++ -lwinpthread -lmingw32 -lgcc -lgcc_eh -lmoldname -lmingwex -lmsvcrt \
    -lkernel32 -luser32 -lgdi32 -lshell32 -ladvapi32 --end-group
  echo "built dist/TrayCalendar-mac-$n.exe"
done
