#!/bin/sh
# collect-ppc.sh <target> <build-dir>: mktexlsr and the stripped programs
# into <build-dir>/dist/TeX/bin/<target> (after a rebuild in <build-dir>/cross).
set -e
src=$(cd "$(dirname "$0")/.." && pwd)
target=$1; build=$2
case $target in
ppc-morphos) flags="-UAMIGA -Uamiga -include $src/amiga/morphos-fixes.h" ;;
ppc-amigaos) flags="-mcrt=clib4 -athread=native -D_LARGEFILE64_SOURCE -UAMIGA -Uamiga -include $src/amiga/clib4-fixes.h" ;;
esac
cd "$build/cross"
$target-gcc $flags -O2 -std=gnu17 -DHAVE_CONFIG_H -Itexk -I"$src/texk" -o mktexlsr \
	"$src/amiga/mktexlsr.c" texk/kpathsea/.libs/libkpathsea.a -lm
dist=$build/dist/TeX/bin/$target
mkdir -p "$dist"
for p in texk/web2c/tex texk/web2c/pdftex texk/web2c/luahbtex texk/web2c/bibtex \
	texk/makeindexk/makeindex texk/kpathsea/kpsewhich mktexlsr; do
	$target-strip -o "$dist/$(basename $p)" $p
done
