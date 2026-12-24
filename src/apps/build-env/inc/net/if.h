/* stand-in for QNX 6.5's <net/if.h> (io-pkt, NetBSD values): only the interface flags, 2026-12-18 for nbt_dtc */
#ifndef _NET_IF_H_
#define _NET_IF_H_
#define IFF_UP 0x0001
#define IFF_BROADCAST 0x0002
#define IFF_DEBUG 0x0004
#define IFF_LOOPBACK 0x0008
#define IFF_POINTOPOINT 0x0010
#define IFF_RUNNING 0x0040
#define IFF_MULTICAST 0x8000
#define IFNAMSIZ 16
#endif
