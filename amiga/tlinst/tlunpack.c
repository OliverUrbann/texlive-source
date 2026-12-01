/* tlunpack: check and unpack one TeX Live package container.

   Part of the TeX Live installer for AmigaOS (amiga/tlinst).  The
   installer itself is a texlua script; this small program does the work
   that is too slow or needs too much memory in Lua on a 68k: the SHA-512
   check of the downloaded .tar.xz, the xz decompression and unpacking the
   tar archive.  Everything is streamed, so the memory needed does not
   depend on the size of the package (only the xz dictionary, at most a
   few MB for TeX Live's containers).

   usage: tlunpack [-c sha512] [-l listfile] [-d destdir] [-x prefix]
                   file.tar.xz
          tlunpack -s file          print the SHA-512 of a file
          tlunpack -sh file         run the command lines in file, one after
                                    the other (see below)
          tlunpack -mem [tier|auto] [texmf.cnf]
                                    memory settings (see below)

     -c sha512   expected SHA-512 (hex, as in texlive.tlpdb); unpack only
                 if it matches
     -l listfile write the names of the unpacked files to listfile, one per
                 line, relative to destdir (for uninstalling later)
     -d destdir  where to unpack (default: current directory); an Amiga
                 path like TeX: works
     -x prefix   skip the files whose names start with prefix (e.g. tlpkg/:
                 tlmgr's own files)
     -p          show the progress (a line every 1000 files), for big
                 archives

   -sh: tlinst writes the heavy work after an installation (building the
   formats, LuaLaTeX's font list) as command lines into a file instead of
   running it while its Lua process still holds a lot of memory; this
   small program runs them afterwards.  (An AmigaDOS script would do as
   well, but "Execute script >CON:..." does not send the output of the
   script's commands to the window.)  Lines starting with ";" are
   skipped; "?file command" runs command only if file exists.  The exit code is the highest of the commands.

   -mem: prints the Amiga's total memory in MB (on AmigaOS 4 and MorphOS
   the free memory) and sets the global
   variables TeXRAM (MB) and TeXMemory (the matching tier: 16, 32, 64, 128
   or 256).  With a tier (or "auto") and a texmf.cnf, it rewrites the part
   of texmf.cnf between "% >>> memory" and "% <<< memory" with TeX's
   array sizes for that tier; exit code 5 when the tier changed (the
   formats must be rebuilt then).

   Exit code: 0 ok, 5 (WARN) checksum mismatch, 10 (ERROR) other errors.
   Plain C with stdio; no Amiga-specific code apart from path joining, so
   the same source builds for Linux (to build the package on the host),
   AmigaOS 3 (ixemul), and later AmigaOS 4 and MorphOS.

   Uses XZ Embedded (amiga/tlinst/xz, public domain / 0BSD) and the
   SHA-512 code of pplib (libs/pplib).  */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>

#include "xz.h"
#include "util/utilsha.h"

#define RC_OK    0
#define RC_WARN  5
#define RC_ERROR 10

#define BUFSIZE  65536
#define DICT_MAX (64UL << 20)   /* largest xz dictionary we accept */

static const char *prog = "tlunpack";

static void
fail (const char *fmt, const char *arg)
{
  fprintf (stderr, "%s: ", prog);
  fprintf (stderr, fmt, arg);
  fputc ('\n', stderr);
  exit (RC_ERROR);
}

/* ---- SHA-512 -------------------------------------------------------- */

static void
sha512_file (const char *name, char hex[129])
{
  static unsigned char buf[BUFSIZE];
  sha512_state st;
  uint8_t dig[64];
  size_t n;
  int i;
  FILE *f = fopen (name, "rb");

  if (!f)
    fail ("cannot open %s", name);
  sha512_digest_init (&st);
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    sha512_digest_add (&st, buf, n);
  if (ferror (f))
    fail ("read error on %s", name);
  fclose (f);
  sha512_digest_get (&st, dig, 0);
  for (i = 0; i < 64; i++)
    sprintf (hex + 2 * i, "%02x", dig[i]);
  hex[128] = '\0';
}

/* ---- xz: a pull reader --------------------------------------------- */

static FILE *xz_in;
static struct xz_dec *xz;
static struct xz_buf xb;
static unsigned char xz_inbuf[BUFSIZE];
static int xz_done;

/* read exactly n bytes of decompressed data; returns the number read
   (less than n only at the end of the stream) */
static size_t
xz_read (unsigned char *out, size_t n)
{
  size_t got = 0;

  while (got < n && !xz_done) {
    enum xz_ret r;
    if (xb.in_pos == xb.in_size) {
      xb.in_size = fread (xz_inbuf, 1, sizeof xz_inbuf, xz_in);
      xb.in_pos = 0;
      if (ferror (xz_in))
        fail ("read error on %s", "input");
    }
    xb.out = out + got;
    xb.out_pos = 0;
    xb.out_size = n - got;
    r = xz_dec_run (xz, &xb);
    got += xb.out_pos;
    if (r == XZ_STREAM_END)
      xz_done = 1;
    else if (r == XZ_OK) {
      if (xb.in_size == 0 && xb.out_pos == 0)
        fail ("%s: unexpected end of the xz data", "input");
    } else if (r == XZ_UNSUPPORTED_CHECK) {
      /* data is fine, the check cannot be verified: go on */
    } else {
      static char msg[40];
      sprintf (msg, "xz error %d", (int) r);
      fail ("%s (damaged or not an xz file)", msg);
    }
  }
  return got;
}

/* ---- tar ------------------------------------------------------------ */

static unsigned long
octal (const char *p, int len)
{
  unsigned long v = 0;
  while (len > 0 && (*p == ' ' || *p == '\0'))
    p++, len--;
  while (len > 0 && *p >= '0' && *p <= '7')
    v = v * 8 + (unsigned long) (*p++ - '0'), len--;
  return v;
}

static char destdir[1024] = "";
static const char *skip_prefix = NULL;
static int progress = 0;

/* destdir + "/" + rel; an Amiga device name ("TeX:") needs no slash */
static void
join (char *out, size_t size, const char *rel)
{
  size_t d = strlen (destdir);
  if (d == 0)
    snprintf (out, size, "%s", rel);
  else if (destdir[d - 1] == ':' || destdir[d - 1] == '/')
    snprintf (out, size, "%s%s", destdir, rel);
  else
    snprintf (out, size, "%s/%s", destdir, rel);
}

/* create all parent directories of path (not path itself) */
static void
mkparents (char *path)
{
  char *p;
  /* skip an Amiga device part ("TeX:") */
  char *start = strchr (path, ':');
  start = start ? start + 1 : path;
  for (p = start + 1; *p; p++) {
    if (*p == '/') {
      *p = '\0';
      if (mkdir (path, 0755) != 0 && errno != EEXIST) {
        struct stat st;
        if (stat (path, &st) != 0 || !S_ISDIR (st.st_mode))
          fail ("cannot create directory %s", path);
      }
      *p = '/';
    }
  }
}

static int
safe_name (const char *n)
{
  const char *p;
  if (!*n || n[0] == '/' || strchr (n, ':'))
    return 0;
  for (p = n; *p; ) {
    if (p[0] == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\0'))
      return 0;
    p = strchr (p, '/');
    if (!p)
      break;
    p++;
  }
  return 1;
}

/* read the data of a pax extended header and return its "path" value */
static void
pax_path (unsigned long size, char *path, size_t pathsize)
{
  char *data = malloc (size + 1), *p;
  if (!data)
    fail ("%s", "out of memory");
  if (xz_read ((unsigned char *) data, size) != size)
    fail ("%s: truncated tar archive", "input");
  data[size] = '\0';
  /* records: "<len> key=value\n" */
  for (p = data; p < data + size; ) {
    char *sp = strchr (p, ' ');
    long len = strtol (p, NULL, 10);
    if (!sp || len <= 0)
      break;
    if (strncmp (sp + 1, "path=", 5) == 0) {
      char *v = sp + 6, *e = p + len - 1;  /* e: the newline */
      size_t l = (size_t) (e - v);
      if (l >= pathsize)
        fail ("%s: name too long", "input");
      memcpy (path, v, l);
      path[l] = '\0';
    }
    p += len;
  }
  free (data);
  /* skip the padding to the next 512-byte block */
  {
    unsigned char pad[512];
    size_t r = (512 - size % 512) % 512;
    if (r && xz_read (pad, r) != r)
      fail ("%s: truncated tar archive", "input");
  }
}

static int
untar (FILE *list)
{
  static unsigned char hdr[512];
  static unsigned char buf[BUFSIZE];
  char longname[1024] = "", name[1024], path[2048];
  int files = 0;

  for (;;) {
    unsigned long size, left;
    char type;

    if (xz_read (hdr, 512) != 512)
      break;                            /* end of data */
    if (hdr[0] == '\0')
      break;                            /* end-of-archive block */
    size = octal ((char *) hdr + 124, 12);
    type = (char) hdr[156];

    if (type == 'x' || type == 'L') {   /* pax header / GNU long name */
      if (type == 'x')
        pax_path (size, longname, sizeof longname);
      else {
        if (size >= sizeof longname)
          fail ("%s: name too long", "input");
        if (xz_read ((unsigned char *) longname, size) != size)
          fail ("%s: truncated tar archive", "input");
        longname[size] = '\0';
        {
          unsigned char pad[512];
          size_t r = (512 - size % 512) % 512;
          if (r && xz_read (pad, r) != r)
            fail ("%s: truncated tar archive", "input");
        }
      }
      continue;
    }
    if (type == 'g') {                  /* global pax header: skip */
      left = (size + 511) / 512 * 512;
      while (left > 0) {
        size_t n = left > sizeof buf ? sizeof buf : left;
        if (xz_read (buf, n) != n)
          fail ("%s: truncated tar archive", "input");
        left -= n;
      }
      continue;
    }

    if (longname[0]) {
      snprintf (name, sizeof name, "%s", longname);
      longname[0] = '\0';
    } else {
      char n1[101], pre[156];
      memcpy (n1, hdr, 100); n1[100] = '\0';
      memcpy (pre, hdr + 345, 155); pre[155] = '\0';
      if (memcmp (hdr + 257, "ustar", 5) == 0 && pre[0])
        snprintf (name, sizeof name, "%s/%s", pre, n1);
      else
        snprintf (name, sizeof name, "%s", n1);
    }
    while (strncmp (name, "./", 2) == 0)
      memmove (name, name + 2, strlen (name) - 1);

    if (skip_prefix && strncmp (name, skip_prefix, strlen (skip_prefix)) == 0) {
      if (type == '0' || type == '\0' || type == '7') {
        left = (size + 511) / 512 * 512;
        while (left > 0) {
          size_t n = left > sizeof buf ? sizeof buf : left;
          if (xz_read (buf, n) != n)
            fail ("%s: truncated tar archive", "input");
          left -= n;
        }
      }
      continue;
    }
    if (!safe_name (name))
      fail ("refusing to unpack %s", name);
    join (path, sizeof path, name);

    if (type == '5') {                  /* directory */
      size_t l = strlen (path);
      if (l && path[l - 1] == '/')
        path[l - 1] = '\0';
      strcat (path, "/x");
      mkparents (path);
      continue;
    }
    if (type == '2' || type == '1') {
      /* links: TeX Live containers hardly have any; AmigaOS 3 has no
         usable ones.  Copying the target would be possible, but the
         target may come later in the archive: report and go on. */
      fprintf (stderr, "%s: skipping link %s\n", prog, name);
      continue;
    }
    if (type != '0' && type != '\0' && type != '7') {
      fprintf (stderr, "%s: skipping %s (type %c)\n", prog, name, type);
      left = (size + 511) / 512 * 512;
      while (left > 0) {
        size_t n = left > sizeof buf ? sizeof buf : left;
        if (xz_read (buf, n) != n)
          fail ("%s: truncated tar archive", "input");
        left -= n;
      }
      continue;
    }

    /* a regular file */
    {
      FILE *out;
      unsigned long mtime = octal ((char *) hdr + 136, 12);
      mkparents (path);
      remove (path);              /* also clears a read-only old copy */
      out = fopen (path, "wb");
      if (!out)
        fail ("cannot write %s", path);
      left = size;
      while (left > 0) {
        size_t n = left > sizeof buf ? sizeof buf : left;
        if (xz_read (buf, n) != n)
          fail ("%s: truncated tar archive", "input");
        if (fwrite (buf, 1, n, out) != n)
          fail ("write error on %s (disk full?)", path);
        left -= n;
      }
      if (fclose (out) != 0)
        fail ("write error on %s (disk full?)", path);
      if (mtime) {
        struct utimbuf ut;
        ut.actime = ut.modtime = (time_t) mtime;
        utime (path, &ut);
      }
      /* padding */
      if (size % 512) {
        size_t r = 512 - size % 512;
        if (xz_read (buf, r) != r)
          fail ("%s: truncated tar archive", "input");
      }
      if (list)
        fprintf (list, "%s\n", name);
      files++;
      if (progress && files % 1000 == 0) {
        printf ("  %d files\n", files);
        fflush (stdout);
      }
    }
  }
  return files;
}

/* ---- main ----------------------------------------------------------- */

static void
usage (void)
{
  fprintf (stderr,
           "usage: %s [-c sha512] [-l listfile] [-d destdir] [-x prefix] file.tar.xz\n"
           "       %s -s file\n", prog, prog);
  exit (RC_ERROR);
}

#ifdef __amigaos__
/* ixemul's system() wants /bin/sh; run the line through the user's shell
   like kpathsea's amiga.c does */
#ifdef __MORPHOS__
#define __IXEMUL_EXEC_MIXING_ALLOWED   /* a few AmigaDOS calls are fine */
#endif
#define timeval amiga_ndk_timeval   /* NDK's timer.h vs. ixemul */
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/var.h>
#include <dos/dostags.h>
#undef timeval
#if defined (__amigaos4__) || defined (__MORPHOS__)
/* -mem counts the free memory here: these systems take 30-40 MB for
   themselves, and AmigaOS 4 crashes when TeX empties the memory */
#define TL_MEM_FLAGS MEMF_ANY
#else
#define TL_MEM_FLAGS MEMF_TOTAL
#endif
#ifdef __amigaos4__                   /* the calls through the interfaces */
#define SystemTagList(c, t) IDOS->SystemTagList (c, t)
#define AvailMem(f)         IExec->AvailMem (f)
#define SetVar(n, b, s, f)  IDOS->SetVar (n, b, s, f)
#endif
static int
run_line (const char *line)
{
  struct TagItem tags[] = {
    { SYS_UserShell, TRUE }, { NP_StackSize, 262144 }, { TAG_DONE, 0 }
  };
  return SystemTagList ((STRPTR) line, tags);
}
#else
static int
run_line (const char *line)
{
  return system (line);
}
#endif

/* TeX's array sizes per amount of memory, measured in FS-UAE (68030,
   Kickstart 3.1, Workbench running): building the formats and small
   documents.  main_memory and trie_size count when the formats are
   built, the rest at run time. */
static const struct tier {
  int mb;
  long main_memory, extra_mem_top, font_mem_size, pool_size, max_strings,
       hash_extra, buf_size, save_size, trie_size;
  const char *note;
} tiers[] = {
  { 16,  460000,       0,  640000,  800000,  80000,  30000,  50000,  50000,   30000,
    "LaTeX for small documents, English hyphenation only" },
  { 32, 1500000,       0,  800000, 1200000, 150000, 100000, 200000, 100000,  100000,
    "LaTeX, English hyphenation only" },
  { 64, 3000000,       0, 1500000, 2000000, 150000, 100000, 200000, 100000,  600000,
    "pdfLaTeX, English and European languages" },
  { 128, 3000000, 2000000, 2000000, 2000000, 150000, 100000, 200000, 100000, 1100000,
    "pdfLaTeX and LuaLaTeX, all languages" },
  { 256, 5000000, 2000000, 4000000, 4000000, 300000, 200000, 200000, 100000, 1100000,
    "pdfLaTeX and LuaLaTeX, all languages, big fonts" },
};
#define NTIERS ((int) (sizeof tiers / sizeof tiers[0]))

static long
total_mb (void)
{
#ifdef __amigaos__
  return (long) ((AvailMem (TL_MEM_FLAGS) + 512 * 1024) >> 20);
#else
  return 0;
#endif
}

static void
set_global (const char *name, long v)
{
#ifdef __amigaos__
  char b[16];
  sprintf (b, "%ld", v);
  SetVar ((STRPTR) name, (STRPTR) b, -1, GVF_GLOBAL_ONLY);
#else
  (void) name; (void) v;
#endif
}

static int
mem_main (int argc, char **argv)
{
  long mb = total_mb ();
  int t, auto_t = 0, want = -1;
  for (t = 0; t < NTIERS; t++)          /* a "64 MB" Amiga has 2 MB chip
                                           memory more, or a little less
                                           when the ROM is mapped */
    if (mb >= tiers[t].mb * 7 / 8)
      auto_t = t;
  set_global ("TeXRAM", mb);
  set_global ("TeXMemory", tiers[auto_t].mb);
  printf ("%ld MB memory: tier %d MB\n", mb, tiers[auto_t].mb);
  if (argc < 4)
    return RC_OK;
  if (strcmp (argv[2], "auto") == 0)
    want = auto_t;
  else
    for (t = 0; t < NTIERS; t++)
      if (atoi (argv[2]) == tiers[t].mb)
        want = t;
  if (want < 0)
    fail ("tier must be auto, 16, 32, 64, 128 or 256%s", "");
  {
    const struct tier *w = &tiers[want];
    FILE *f = fopen (argv[3], "rb");
    char *buf, *a, *b, *e, old[64] = "";
    long len;
    int changed;
    if (!f)
      fail ("cannot open %s", argv[3]);
    fseek (f, 0, SEEK_END);
    len = ftell (f);
    fseek (f, 0, SEEK_SET);
    buf = malloc (len + 1);
    if (!buf || fread (buf, 1, len, f) != (size_t) len)
      fail ("cannot read %s", argv[3]);
    buf[len] = '\0';
    fclose (f);
    a = strstr (buf, "% >>> memory");
    b = a ? strstr (a, "% <<< memory") : NULL;
    if (!a || !b)
      fail ("no \"%% >>> memory\" part in %s", argv[3]);
    e = strchr (b, '\n');
    e = e ? e + 1 : b + strlen (b);
    sscanf (a, "%% >>> memory: %63s", old);
    changed = atoi (old) != w->mb;
    f = fopen (argv[3], "wb");
    if (!f)
      fail ("cannot write %s", argv[3]);
    fwrite (buf, 1, a - buf, f);
    fprintf (f,
      "%% >>> memory: %d MB (%s).\n"
      "%% Written by the Installer or \"tlinst memory\", which rewrite this part.\n"
      "%% Raise extra_mem_top on \"TeX capacity exceeded [main memory size]\"\n"
      "%% (words of 8 bytes; no format rebuild needed).  After changing\n"
      "%% main_memory, hash_extra or trie_size rebuild the formats.\n"
      "main_memory = %ld\nextra_mem_top = %ld\nextra_mem_bot = 0\n"
      "font_mem_size = %ld\npool_size = %ld\nmax_strings = %ld\n"
      "hash_extra = %ld\nbuf_size = %ld\nsave_size = %ld\ntrie_size = %ld\n"
      "%% <<< memory\n",
      w->mb, w->note, w->main_memory, w->extra_mem_top, w->font_mem_size,
      w->pool_size, w->max_strings, w->hash_extra, w->buf_size, w->save_size,
      w->trie_size);
    fwrite (e, 1, strlen (e), f);
    if (fclose (f) != 0)
      fail ("cannot write %s", argv[3]);
    printf ("%s: settings for %d MB%s\n", argv[3], w->mb,
            changed ? " (changed: rebuild the formats)" : "");
    return changed ? RC_WARN : RC_OK;
  }
}

int
main (int argc, char **argv)
{
  const char *check = NULL, *listname = NULL, *file = NULL;
  FILE *list = NULL;
  int i, n;

  if (argc >= 2 && strcmp (argv[1], "-mem") == 0)
    return mem_main (argc, argv);
  if (argc == 3 && strcmp (argv[1], "-sh") == 0) {
    char line[4096];
    int worst = 0;
    FILE *f = fopen (argv[2], "r");
    if (!f)
      fail ("cannot open %s", argv[2]);
    while (fgets (line, sizeof line, f)) {
      size_t l = strlen (line);
      while (l && (line[l - 1] == '\n' || line[l - 1] == '\r'))
        line[--l] = '\0';
      char *cmd = line;
      if (l == 0 || line[0] == ';')
        continue;
      if (line[0] == '?') {
        /* "?file command": run command only if file exists */
        char *sp = strchr (line, ' ');
        FILE *t;
        if (!sp)
          continue;
        *sp = '\0';
        t = fopen (line + 1, "rb");
        if (!t)
          continue;
        fclose (t);
        cmd = sp + 1;
      }
      fflush (stdout);
      n = run_line (cmd);
      if (n > worst)
        worst = n;
    }
    fclose (f);
    return worst > RC_ERROR ? RC_ERROR : worst;
  }

  for (i = 1; i < argc; i++) {
    if (strcmp (argv[i], "-s") == 0 && i + 1 < argc) {
      char hex[129];
      sha512_file (argv[i + 1], hex);
      printf ("%s\n", hex);
      return RC_OK;
    } else if (strcmp (argv[i], "-c") == 0 && i + 1 < argc)
      check = argv[++i];
    else if (strcmp (argv[i], "-l") == 0 && i + 1 < argc)
      listname = argv[++i];
    else if (strcmp (argv[i], "-d") == 0 && i + 1 < argc)
      snprintf (destdir, sizeof destdir, "%s", argv[++i]);
    else if (strcmp (argv[i], "-p") == 0)
      progress = 1;
    else if (strcmp (argv[i], "-x") == 0 && i + 1 < argc)
      skip_prefix = argv[++i];
    else if (argv[i][0] == '-' || file)
      usage ();
    else
      file = argv[i];
  }
  if (!file)
    usage ();

  if (check) {
    char hex[129];
    sha512_file (file, hex);
    if (strcmp (hex, check) != 0) {
      fprintf (stderr, "%s: checksum mismatch for %s\n", prog, file);
      return RC_WARN;
    }
  }

  xz_in = fopen (file, "rb");
  if (!xz_in)
    fail ("cannot open %s", file);
  xz_crc32_init ();
#ifdef XZ_USE_CRC64
  xz_crc64_init ();
#endif
  xz = xz_dec_init (XZ_DYNALLOC, DICT_MAX);
  if (!xz)
    fail ("%s", "out of memory");
  xb.in = xz_inbuf;
  xb.in_pos = xb.in_size = 0;

  if (listname) {
    list = fopen (listname, "w");
    if (!list)
      fail ("cannot write %s", listname);
  }
  n = untar (list);
  if (list && fclose (list) != 0)
    fail ("write error on %s", listname);
  xz_dec_end (xz);
  fclose (xz_in);
  printf ("%d files\n", n);
  return RC_OK;
}
