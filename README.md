# TeX Live for the Amiga

This fork of [texlive-source](https://github.com/TeX-Live/texlive-source)
brings TeX Live 2025 to AmigaOS 3.x (68020 or better), AmigaOS 4.1 and
MorphOS, with native programs for each system: pdfTeX, LuaHBTeX, TeX,
BibTeX and MakeIndex, ported from the original sources.

## Getting started

Download `TeXLive2025.lha` from the
[releases page](https://github.com/OliverUrbann/texlive-source/releases)
(also on Aminet), unpack it anywhere (`LhA x TeXLive2025.lha Work:`) and
double-click `TeX-Shell` in the new drawer `TeX`. The first start builds
the formats, after that you have a working LaTeX system: `pdflatex`,
`lualatex`, `bibtex`, `makeindex`. It is a minimal one (LaTeX with the
basic packages and fonts, English only), enough for simple documents.

## More packages

The package bundles on the releases page upgrade it. Download only the
ones you need, put them in one directory, double-click `Install-Packages`
in the drawer `TeX`, choose "package bundles" and that directory. The
installer unpacks them and builds the formats and LuaLaTeX's font list.
Single packages can be added later in the TeX-Shell with
`tlinst install <name>` (over the network from TeX Live's historic
archive).

| Bundle | Size | Contents |
|---|---|---|
| `TeXLive2025-Paper.tar.xz` | 189 MB | for papers and theses: recommended and additional LaTeX packages, TikZ/pgfplots, mathematics/computer science, BibTeX styles, standard fonts |
| `TeXLive2025-AllPackages.tar.xz` | 547 MB | everything except other languages and the extra fonts |
| `TeXLive2025-European.tar.xz` | 11 MB | European languages in Latin script, with German |
| `TeXLive2025-Cyrillic.tar.xz` | 67 MB | Cyrillic |
| `TeXLive2025-Greek.tar.xz` | 65 MB | Greek |
| `TeXLive2025-ArabicIndic.tar.xz` | 34 MB | Arabic, Hebrew, Indic and others |
| `TeXLive2025-Chinese.tar.xz` | 133 MB | Chinese |
| `TeXLive2025-Japanese.tar.xz` | 156 MB | Japanese (LuaLaTeX only) |
| `TeXLive2025-Korean.tar.xz` | 138 MB | Korean |
| `TeXLive2025-PopularFonts.tar.xz` | 52 MB | newtx, Libertinus, STIX2, Source Pro, Inconsolata, EB Garamond, kpfonts, MLModern, Iwona, FontAwesome |
| `TeXLive2025-AllFonts.tar.xz` | 676 MB | all extra fonts |

## Requirements

AmigaOS 3.x with a 68020 or better (68030 and up recommended, a Vampire
or an emulator with JIT is comfortable), AmigaOS 4.1 or MorphOS 3. The
archive has the programs for all three systems; the TeX-Shell takes the
right ones, and `Install-Packages` can delete the others.

Memory: from 16 MB for small documents, 64 MB for big documents and
European languages, 128 MB for LuaLaTeX, 256 MB for Chinese, Japanese,
Korean or several scripts in one document; the installer detects the
memory and sets TeX up for it. Disk space: about 3 times the size of the
bundles you install.

## More

- [amiga/ReadMe](amiga/ReadMe): the user documentation in the package
  (German and English)
- [amiga/README.amiga.md](amiga/README.amiga.md): what works, what is
  missing, how it was ported, how to build
- [README](README): the original TeX Live source README; the original
  README.md of TeX-Live/texlive-source follows below

Everything specific to the Amiga is in `amiga/` and inside `#if`s for
the Amiga systems in the sources; nothing of TeX Live was removed.

---

*Original README.md of TeX-Live/texlive-source:*

$Id$

This README.md file exists for people browsing on github.

The TeX-Live project on github (https://github.com/TeX-Live) is a mirror
of the upstream Subversion repository (https://tug.org/texlive/svn). We
use it primarily for automatic building of the sources on several platforms.

The releases built here (https://github.com/TeX-Live/texlive-source/releases)
are not usable TeX systems on their own, but bare binary directories.
They can be dropped into a TeX Live installation as some bin/newdir and
they should work, including resolving the dangling symlinks that are in
the bare tarballs.

For reports and other feedback, we prefer using mailing lists:
tex-live@tug.org for general bugs and discussion, tex-k@tug.org for bugs
and patches for the compiled programs, and so on. All the TL mailing
lists: https://tug.org/texlive/lists.html.

However, if you prefer to open issues or submit PRs on github, that's
ok. We will see them and will reply as soon as we can.

One common problem: Package bug reports should go to the package
maintainer, however they wish to receive reports, not to any general
TeX Live list. TL redistributes what is uploaded to CTAN without changes.

For technical information about the source tree here, see the ./README
file here, not this README.md.
