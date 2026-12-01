#!/bin/sh
# Put together the core archive: programs, ixemul.library, the TeX-Shell
# and the package installer (tlpkg/), without TeX Live packages or with
# only a few.  Everything else is installed on the Amiga with
# Install-Packages or tlinst, from the frozen TeX Live year the index
# was made for.
#
# usage: amiga/mkcore.sh <build-dir> <tlinst.idx> <ixemul-dir> <out-dir> [package...]
#
#   build-dir   the directory given to amiga/build.sh (uses dist/TeX)
#   tlinst.idx  made by amiga/tlinst/mkindex.py from texlive.tlpdb
#   ixemul-dir  a directory with ixemul.library and ixnet.library
#               (68020 versions from ixemul 80.1)
#   out-dir     the drawer is created as out-dir/TeX
#   package...  TeX Live packages to put in already (e.g. scheme-basic),
#               installed with tlinst on this host: needs texlua in PATH
#               and a host tlunpack (amiga/tlinst/build-tlunpack.sh).
#               The formats are built on the Amiga at the first start of
#               the TeX-Shell.
#
# Environment: TLUNPACK (host tlunpack, default: tlunpack in PATH),
#              REPOSITORY (default: from the index),
#              PPCBUILD_OS4, PPCBUILD_MOS: build dirs of amiga/build-ppc.sh
#              for AmigaOS 4 and MorphOS (left out if not set),
#              CLIB4: clib4.library for AmigaOS 4.
set -e
src=$(cd "$(dirname "$0")/.." && pwd)
build=$1 idx=$2 ixemul=$3 out=$4
[ -n "$out" ] || { sed -n '2,24p' "$0"; exit 1; }
shift 4

pkg=$out/TeX
bin=$pkg/bin/m68k-amigaos
mkdir -p "$bin" "$pkg/Libs" "$pkg/S" "$pkg/tlpkg" "$pkg/texmf-local" \
	"$pkg/texmf-var" "$pkg/examples" "$pkg/texmf-dist/web2c"

echo "== programs"
# luatex is left out (luahbtex does all it does); pdflatex and lualatex
# are copies that tlinst makes on the Amiga.  One directory per system
# (TeX-Assigns picks one, Install-Packages removes the others):
#   m68k-amigaos  $build/dist        (amiga/build.sh)
#   ppc-amigaos   $PPCBUILD_OS4/dist (amiga/build-ppc.sh ppc-amigaos), optional
#   ppc-morphos   $PPCBUILD_MOS/dist (amiga/build-ppc.sh ppc-morphos), optional
progs="tex pdftex luahbtex bibtex makeindex kpsewhich mktexlsr"
for p in $progs; do
	cp "$build/dist/TeX/bin/m68k-amigaos/$p" "$bin/"
done
m68k-amigaos-strip "$bin"/* 2>/dev/null || true
PATH=/opt/amiga/bin:$PATH "$src/amiga/tlinst/build-tlunpack.sh" "$bin/tlunpack" \
	"m68k-amigaos-gcc -mcrt=ixemul -m68020 -s"
if [ -n "$PPCBUILD_OS4" ]; then
	mkdir -p "$pkg/bin/ppc-amigaos"
	for p in $progs; do cp "$PPCBUILD_OS4/dist/TeX/bin/ppc-amigaos/$p" "$pkg/bin/ppc-amigaos/"; done
	PATH=/opt/ppc-amigaos/bin:$PATH "$src/amiga/tlinst/build-tlunpack.sh" \
		"$pkg/bin/ppc-amigaos/tlunpack" "ppc-amigaos-gcc -mcrt=clib4 -s"
	cp "${CLIB4:-/opt/ppc-amigaos/ppc-amigaos/SDK/clib4/clib4.library}" "$pkg/Libs/"
fi
if [ -n "$PPCBUILD_MOS" ]; then
	mkdir -p "$pkg/bin/ppc-morphos"
	for p in $progs; do cp "$PPCBUILD_MOS/dist/TeX/bin/ppc-morphos/$p" "$pkg/bin/ppc-morphos/"; done
	PATH=/gg/bin:$PATH "$src/amiga/tlinst/build-tlunpack.sh" \
		"$pkg/bin/ppc-morphos/tlunpack" "ppc-morphos-gcc -s"
fi
cp "$src/amiga/texmf.cnf" "$pkg/texmf.cnf"
cp "$src/texk/kpathsea/texmf.cnf" "$pkg/texmf-dist/web2c/texmf.cnf"
cp "$ixemul/ixemul.library" "$ixemul/ixnet.library" "$pkg/Libs/"

echo "== installer"
cp "$src/amiga/tlinst/tlinst.lua" "$src/amiga/tlinst/tlnet.lua" "$idx" "$pkg/tlpkg/"
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/Install-Packages" >"$pkg/Install-Packages"

echo "== TeX-Shell, scripts, documentation"
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/TeX-Shell" >"$pkg/TeX-Shell"
# icons: drawer (next to the TeX drawer), TeX-Shell, Installer
python3 "$src/amiga/mkicons.py" "$src/amiga/icons" "$pkg"
mv "$pkg/TeX.info" "$pkg/../TeX.info"
for f in TeX-Startup TeX-Assigns tlinst; do
	iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/S/$f" >"$pkg/S/$f"
done
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/MakeFormats" >"$pkg/MakeFormats"
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/ReadMe" >"$pkg/ReadMe"
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/texmf-local-ReadMe" >"$pkg/texmf-local/ReadMe"
cp "$src"/amiga/examples/*.tex "$src"/amiga/examples/*.bib "$src"/amiga/examples/*.png "$pkg/examples/"
iconv -f UTF-8 -t ISO-8859-1 "$src/amiga/examples/ReadMe" >"$pkg/examples/ReadMe"

if [ $# -gt 0 ]; then
	echo "== packages: $*"
	set -- --root "$pkg" --tlunpack "${TLUNPACK:-tlunpack}" --mktexlsr lua \
		--no-formats --no-fontlist ${REPOSITORY:+--repository "$REPOSITORY"} install "$@"
	texlua "$src/amiga/tlinst/tlinst.lua" "$@" | grep -v '^\[' || true
	rm -rf "$pkg/tlpkg/download"
fi

cp "$src/amiga/TeXLive2025.readme" "$pkg/" 2>/dev/null || true

echo "== ls-R"
for d in texmf-dist texmf-local texmf-var; do
	(cd "$pkg/$d" && { echo '% ls-R -- filename database for kpathsea; do not change this line.'; echo; LC_ALL=C ls -R ./ ; } > ls-R)
done
du -sh "$pkg"
