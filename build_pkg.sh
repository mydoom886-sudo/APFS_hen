#!/bin/sh
# Run on the build PC: ./build_pkg.sh
set -e
cd "$(dirname "$0")"
SDK="${OOSDK:-$OO_PS4_TOOLCHAIN}"
[ -n "$SDK" ] || { echo "Set OO_PS4_TOOLCHAIN or OOSDK"; exit 1; }
[ -f sce_sys/icon0.png ] || { echo "Missing sce_sys/icon0.png"; exit 1; }

# runtime files are taken from the SDK samples
mkdir -p sce_module sce_sys/about pkg
for f in sce_module/libc.prx sce_module/libSceFios2.prx sce_sys/about/right.sprx; do
    [ -f "$f" ] && continue
    src=$(find "$SDK" -name "$(basename "$f")" | head -n 1)
    [ -n "$src" ] || { echo "Copy $f into the project by hand"; exit 1; }
    cp "$src" "$f"
done

make
python3 gen_sfo.py
cp sce_sys/template.xml project.gp4
[ -f sce_sys/pic1.png ] || sed -i '/pic1.png/d' project.gp4
DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 "$SDK/bin/linux/PkgTool.Core" pkg_build project.gp4 pkg
ls -l pkg
