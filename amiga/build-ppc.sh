#!/bin/sh
# Cross-build TeX Live for MorphOS (ppc-morphos, ixemul) or AmigaOS 4
# (ppc-amigaos, clib4) on Linux.  Same programs as amiga/build.sh.
#
# usage: amiga/build-ppc.sh ppc-morphos|ppc-amigaos [build-dir]
#
# Needs in PATH: ppc-morphos-gcc (MorphOS SDK) or ppc-amigaos-gcc (adtools
# with clib4), and the native tangle/ctangle/tie in <build-dir>/../native-bin
# (amiga/build.sh makes them) or in PATH.
set -e

src=$(cd "$(dirname "$0")/.." && pwd)
target=$1
build=${2:-$PWD/build-$target}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 2)}

case $target in
ppc-morphos)
	# ixemul (MorphOS's own, PPC); __ixemul__ is predefined
	flags="-UAMIGA -Uamiga -include $src/amiga/morphos-fixes.h"
	extra=""
	;;
ppc-amigaos)
	# -athread=native: libstdc++ needs the __gthread_* functions
	flags="-mcrt=clib4 -athread=native -D_LARGEFILE64_SOURCE -UAMIGA -Uamiga -include $src/amiga/clib4-fixes.h"
	extra=""
	;;
*)	echo "usage: $0 ppc-morphos|ppc-amigaos [build-dir]" >&2; exit 1 ;;
esac
command -v $target-gcc >/dev/null || { echo "$target-gcc not found in PATH" >&2; exit 1; }
mkdir -p "$build"
build=$(cd "$build" && pwd)
[ -d "$build/../native-bin" ] && PATH=$(cd "$build/../native-bin" && pwd):$PATH
command -v tangle >/dev/null || { echo "native tangle not found (run amiga/build.sh first)" >&2; exit 1; }
export PATH

mkdir -p "$build/cross"
cd "$build/cross"
if [ ! -f Makefile ]; then
	echo "== configure for $target"
	"$src/configure" \
		--host=$target --build="$("$src/build-aux/config.guess")" \
		--disable-all-pkgs --enable-web2c --enable-tex --enable-pdftex \
		--enable-makeindexk \
		--disable-etex --disable-ptex --disable-eptex --disable-uptex \
		--disable-euptex --disable-aleph --disable-hitex --disable-texprof \
		--disable-xetex --disable-mf --disable-mf-nowin --disable-mflua \
		--disable-mfluajit --enable-luatex --disable-luajittex \
		--enable-luahbtex --disable-luajithbtex --disable-mp --disable-pmp \
		--disable-upmp \
		--disable-mktexfmt-default --disable-mktexmf-default \
		--disable-mktexpk-default --disable-mktextfm-default \
		--disable-synctex --disable-tex-synctex --disable-pdftex-synctex \
		--without-x --disable-shared --enable-static --disable-largefile \
		CC="$target-gcc $flags" CXX="$target-g++ $flags" \
		CFLAGS="-O2 -std=gnu17" CXXFLAGS="-O2" LIBS="-lm" $extra \
		>configure.log 2>&1 || { echo "configure failed, see $build/cross/configure.log" >&2; exit 1; }
fi

libs_without_icu () {
	sed -n 's/^MAKE_SUBDIRS = //p' libs/Makefile | tr ' ' '\n' |
		grep -v '^icu$' | tr '\n' ' '
}
echo "== build"
{
	make recurse -j"$jobs" &&
	make -C texk/kpathsea -j"$jobs" &&
	make -C libs -j"$jobs" MAKE_SUBDIRS="$(libs_without_icu)" &&
	make -C texk -j"$jobs"
} >make.log 2>&1 || { echo "build failed, see $build/cross/make.log" >&2; exit 1; }

echo "== mktexlsr"
$target-gcc $flags -O2 -std=gnu17 -DHAVE_CONFIG_H \
	-Itexk -I"$src/texk" -o mktexlsr "$src/amiga/mktexlsr.c" \
	texk/kpathsea/.libs/libkpathsea.a >>make.log 2>&1 ||
	{ echo "mktexlsr failed, see $build/cross/make.log" >&2; exit 1; }

dist=$build/dist/TeX
mkdir -p "$dist/bin/$target"
for p in texk/web2c/tex texk/web2c/pdftex texk/web2c/luahbtex \
	texk/web2c/bibtex \
	texk/makeindexk/makeindex texk/kpathsea/kpsewhich mktexlsr; do
	$target-strip -o "$dist/bin/$target/$(basename $p)" $p
done
echo "== done:"
ls -l "$dist/bin/$target"
