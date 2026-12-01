/* morphos-fixes.h: force-included (gcc -include) into every compilation
   for MorphOS (ppc-morphos, ixemul).  See amiga/README.amiga.md.

   MorphOS's ixemul.library has a newer C library than ixemul 48 on
   AmigaOS 3 (amiga/ixemul-fixes.h); only a few functions are missing.
   Macros only, no system headers (see ixemul-fixes.h).  */

#ifndef TL_MORPHOS_FIXES_H
#define TL_MORPHOS_FIXES_H

#define flockfile(f)     ((void) 0)
#define funlockfile(f)   ((void) 0)
#define getc_unlocked(f) getc (f)
#define putc_unlocked(c, f) putc (c, f)

/* <unistd.h> hides fork (it does not work in ixemul); vfork + exec does,
   and that is all LuaTeX's os.spawn does with it.  */
#define fork vfork

#endif
