/* clib4-fixes.h: force-included (gcc -include) into every compilation
   for AmigaOS 4 (ppc-amigaos, clib4).  See amiga/README.amiga.md.
   Macros only, no system headers (see ixemul-fixes.h).  */

#ifndef TL_CLIB4_FIXES_H
#define TL_CLIB4_FIXES_H

/* No fork in clib4; LuaTeX's os.spawn then fails as on a fork error.  */
#define fork() (-1)

/* No telldir/seekdir; only zziplib's zzip_telldir/zzip_seekdir use them,
   and LuaTeX never calls those.  */
#define telldir(d) ((void) (d), 0L)
#define seekdir(d, o) ((void) (d), (void) (o))

/* luaffi asks for the page size by its Linux name */
#define _SC_PAGE_SIZE _SC_PAGESIZE

/* clib4 2.5's sscanf does not know %X (only %x): pdfTeX and LuaTeX read
   ToUnicode values with "%lX".  This one turns %X into %x
   (texk/kpathsea/amiga.c).  C only: <cstdio> needs the real one, and
   no C++ code here scans with %X.  */
#ifndef __cplusplus
int tl_clib4_sscanf (const char *str, const char *format, ...);
#define sscanf tl_clib4_sscanf
#endif

/* clib4's popen hangs when the command fails; texk/kpathsea/amiga.c
   has one through a file in T:.  The macros also rename the
   declarations in <stdio.h>.  */
#define popen tl_amiga_popen
#define pclose tl_amiga_pclose

/* No hstrerror (luasocket's message for resolver errors) */
#define hstrerror(e) ((void) (e), "host name lookup failure")

#endif
