/* amiga.h: compatibility definitions for Amiga-like systems.

   Copyright 2026 Oliver Urbann.

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   Included from <kpathsea/config.h>.  Sections are keyed by the reason,
   not by the machine, so that AmigaOS 4 (newlib/clib4) and MorphOS can
   later pick only what they need:

     __ixemul__     AmigaOS 3.x with ixemul.library (the current port):
                    a Unix view of the file system (/Work/dir), but an
                    old BSD 4.3-style C library.
     __amigaos4__   AmigaOS 4 with clib4 (Unix paths switched on).
     __MORPHOS__    MorphOS, with its own (PPC) ixemul.library: also
                    __ixemul__, but a newer C library.  */

#ifndef KPATHSEA_AMIGA_H
#define KPATHSEA_AMIGA_H

/* A Unix view of the Amiga file system ("/Work/dir" for "Work:dir"):
   ixemul (AmigaOS 3, MorphOS) and clib4 with Unix paths (AmigaOS 4).
   Program directory and "Work:doc/a.tex" on the command line are
   handled alike (amiga.c).  */
#if defined (__ixemul__) || defined (__amigaos4__)
#define TL_AMIGA_UNIXVIEW 1
#endif

#if defined (__ixemul__)
/* No large-file API in ixemul 48 (AmigaOS 3); off_t is 32 bits anyway.
   MorphOS's ixemul has them.  */
#if !defined (__MORPHOS__) && !defined (fseeko)
#define fseeko fseek
#endif
#if !defined (__MORPHOS__) && !defined (ftello)
#define ftello ftell
#endif
#endif /* __ixemul__ */

#if defined (TL_AMIGA_UNIXVIEW)
/* amiga.c: the program's directory in Unix form ("/Work/TeX/bin"),
   from AmigaDOS, or NULL.  Used by kpathsea_selfdir.  */
extern char *kpathsea_amiga_progdir (void);

/* amiga.c: if NAME is an AmigaDOS path with a volume ("Work:doc/a.tex",
   "RAM:a.tex"), return a new string with the Unix form ("/Work/doc/a.tex").
   Return NULL if NAME is not such a path: options, TeX commands
   ("\\input a", "&fmt") and names without a colon in the first
   component.  */
extern char *kpathsea_amiga_unix_path (const char *name);
#endif /* TL_AMIGA_UNIXVIEW */

#if defined (__amigaos4__)
/* amiga.c: whether a block of SIZE bytes may be allocated.  AmigaOS 4
   crashes (Grim Reaper) when an allocation empties the free memory,
   instead of malloc returning NULL; xmalloc, xrealloc and xcalloc ask
   first and report "memory exhausted" as on other systems.  */
extern int kpathsea_amiga_mem_ok (size_t size);
#endif

#endif /* not KPATHSEA_AMIGA_H */
