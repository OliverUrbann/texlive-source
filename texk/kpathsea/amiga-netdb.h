/* amiga-netdb.h: getaddrinfo & co. for MorphOS's ixemul.library, whose
   <netdb.h> stops at gethostbyname (and <arpa/inet.h> at inet_aton).  The definitions follow BSD (as in
   ixemul 48's <netdb.h>); the functions are in kpathsea/amiga.c.  */

#ifndef KPATHSEA_AMIGA_NETDB_H
#define KPATHSEA_AMIGA_NETDB_H

#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

#ifndef EAI_NONAME
struct addrinfo {
  int ai_flags;
  int ai_family;
  int ai_socktype;
  int ai_protocol;
  socklen_t ai_addrlen;
  char *ai_canonname;
  struct sockaddr *ai_addr;
  struct addrinfo *ai_next;
};

#define EAI_ADDRFAMILY   1
#define EAI_AGAIN        2
#define EAI_BADFLAGS     3
#define EAI_FAIL         4
#define EAI_FAMILY       5
#define EAI_MEMORY       6
#define EAI_NODATA       7
#define EAI_NONAME       8
#define EAI_SERVICE      9
#define EAI_SOCKTYPE    10
#define EAI_SYSTEM      11
#define EAI_BADHINTS    12
#define EAI_PROTOCOL    13
#define EAI_OVERFLOW    14

#define AI_PASSIVE      0x00000001
#define AI_CANONNAME    0x00000002
#define AI_NUMERICHOST  0x00000004
#define AI_NUMERICSERV  0x00000008

#define NI_MAXHOST      1025
#define NI_MAXSERV      32
#define NI_NOFQDN       0x00000001
#define NI_NUMERICHOST  0x00000002
#define NI_NAMEREQD     0x00000004
#define NI_NUMERICSERV  0x00000008
#define NI_DGRAM        0x00000010

#ifdef __cplusplus
extern "C" {
#endif
int getaddrinfo (const char *, const char *, const struct addrinfo *,
                 struct addrinfo **);
int getnameinfo (const struct sockaddr *, socklen_t, char *, socklen_t,
                 char *, socklen_t, int);
void freeaddrinfo (struct addrinfo *);
char *gai_strerror (int);
#ifdef __cplusplus
}
#endif
#endif /* EAI_NONAME */

/* inet_pton, inet_ntop: IPv4 only (only luasocket uses them) */
#include <errno.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
static inline int
inet_pton (int af, const char *src, void *dst)
{
  struct in_addr a;
  if (af != AF_INET) {
    errno = EAFNOSUPPORT;
    return -1;
  }
  if (!inet_aton (src, &a))
    return 0;
  memcpy (dst, &a, sizeof a);
  return 1;
}
static inline const char *
inet_ntop (int af, const void *src, char *dst, socklen_t size)
{
  struct in_addr a;
  const char *s;
  if (af != AF_INET) {
    errno = EAFNOSUPPORT;
    return NULL;
  }
  memcpy (&a, src, sizeof a);
  s = inet_ntoa (a);
  if (strlen (s) >= (size_t) size) {
    errno = ENOSPC;
    return NULL;
  }
  strcpy (dst, s);
  return dst;
}

#endif
