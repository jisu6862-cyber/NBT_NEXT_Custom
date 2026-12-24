/* qnx_sock.h - sockets; apart from qnx_libc.h because lwIP declares its own */
#ifndef QNX_SOCK_H
#define QNX_SOCK_H
#include "qnx_libc.h"
#include "sys/uio.h"
#ifdef __cplusplus
extern "C" {
#endif
/* ---- sockets (BSD io-pkt layout; only the J29 KOMBI client uses them, not the 6WA HUD) ---- */
#define AF_UNSPEC 0
#define AF_UNIX 1
#define AF_INET 2
#define PF_INET AF_INET
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOL_SOCKET 0xffff
#define SO_REUSEADDR 0x0004
#define SO_KEEPALIVE 0x0008
#define SO_SNDBUF 0x1001
#define SO_RCVBUF 0x1002
#define SO_SNDTIMEO 0x1005
#define SO_RCVTIMEO 0x1006
#define SO_ERROR 0x1007
#define IPPROTO_IP 0
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define TCP_NODELAY 0x01
#define MSG_NOSIGNAL 0x0800
#define INADDR_ANY ((in_addr_t)0)
#define INADDR_LOOPBACK ((in_addr_t)0x7f000001)
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2
struct sockaddr { unsigned char sa_len; sa_family_t sa_family; char sa_data[14]; };
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in { unsigned char sin_len; sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; char sin_zero[8]; };
struct sockaddr_storage { unsigned char ss_len; sa_family_t ss_family; char __pad[126]; };
int socket(int, int, int) QNX_NOEXCEPT;
int connect(int, const struct sockaddr *, socklen_t);
int bind(int, const struct sockaddr *, socklen_t) QNX_NOEXCEPT;
int listen(int, int) QNX_NOEXCEPT;
int accept(int, struct sockaddr *, socklen_t *);
int setsockopt(int, int, int, const void *, socklen_t) QNX_NOEXCEPT;
int getsockopt(int, int, int, void *, socklen_t *) QNX_NOEXCEPT;
ssize_t send(int, const void *, size_t, int);
ssize_t recv(int, void *, size_t, int);
ssize_t sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
ssize_t recvfrom(int, void *, size_t, int, struct sockaddr *, socklen_t *);
int shutdown(int, int) QNX_NOEXCEPT;
int socketpair(int, int, int, int[2]) QNX_NOEXCEPT;
int inet_pton(int, const char *, void *) QNX_NOEXCEPT;
const char *inet_ntop(int, const void *, char *, socklen_t) QNX_NOEXCEPT;
in_addr_t inet_addr(const char *) QNX_NOEXCEPT;
#define htons(x) __builtin_bswap16((uint16_t)(x))
#define ntohs(x) __builtin_bswap16((uint16_t)(x))
#define htonl(x) __builtin_bswap32((uint32_t)(x))
#define ntohl(x) __builtin_bswap32((uint32_t)(x))

#define SO_TYPE 0x1008
#define MSG_PEEK 0x2
#define AF_INET6 24
#define IPPROTO_IPV6 41
#define IPV6_V6ONLY 27
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr_in6 { unsigned char sin6_len; sa_family_t sin6_family; in_port_t sin6_port; uint32_t sin6_flowinfo; struct in6_addr sin6_addr; uint32_t sin6_scope_id; };
/* name lookup: BSD layout, not checked on the car (Mbed TLS net_sockets.c compiles with it; no valinet program uses it) */
struct addrinfo { int ai_flags, ai_family, ai_socktype, ai_protocol; socklen_t ai_addrlen; char *ai_canonname; struct sockaddr *ai_addr; struct addrinfo *ai_next; };
#define AI_PASSIVE 1
int getaddrinfo(const char *, const char *, const struct addrinfo *, struct addrinfo **);
void freeaddrinfo(struct addrinfo *);
int getsockname(int, struct sockaddr *, socklen_t *) QNX_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#endif
