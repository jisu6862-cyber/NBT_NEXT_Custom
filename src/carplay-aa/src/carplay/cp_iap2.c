/* nbt_carplay: iAP2: identification, authentication with the car's chip, CarPlay start.
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Valentin Radu
 *
 * As nbt_carplay_probe (car 2026-11-23: identification accepted, authentication succeeded with the 2.0B chip,
 * CarPlayAvailability came), then as xcertplay's wired control client: PowerSourceUpdate, the subscriptions,
 * StartHID (media playback remote), and CarPlayStartSession (4301: our IPv6 address on the NCM link, the AirPlay port,
 * our MAC, our Ed25519 key, the source version) for each CarPlayAvailability (4300). The iPhone then connects to the
 * AirPlay receiver (cp_airplay.c). NowPlayingUpdate (5001) gives the playback state for nbt_knob
 * (/fs/ram3/nbt-aa-media: 2 playing, 3 paused).
 * The instrument cluster's lists (nbt_knob, 2026-12-03): the call's number and name, the signal strength, the
 * iPhone's recent calls and favourites, the track playing go to RAM files (see "for the cluster" below), and nbt_knob's
 * commands (/fs/ram3/nbt-cp-cmd: dial a number, reject / end the call) to the iPhone.
 * Link layer: marker FF 55 02 00 EE 10 and a SYN from us; packets FF 5A, length, control (80 SYN, 40 ACK, 10 RST),
 * sequence, acknowledgement, session, header checksum, payload, payload checksum. Session 10 carries the control
 * messages: 40 40, length, id, parameters (length, id, data; groups nest).
 *
 * Three kinds of link (one iap2_run each, several may run at once):
 *   wired      the carkit service; we send marker and SYN, no acknowledgements (retransmission timeout 0)
 *   Bluetooth  RFCOMM through the bridge board (docs/WIRELESS-BRIDGE.md), as xcertplay's wireless client: our marker
 *              until the iPhone answers with its own, then our SYN; acknowledgements on (4 s retransmission, 500 ms
 *              acknowledgement timeout, 4 outstanding): we acknowledge every packet and send no more than the
 *              iPhone's window. Identification with the Bluetooth (17) and wireless CarPlay (24) transports instead of
 *              USB, no power; the iPhone asks for the Wi-Fi (5702) and gets the board's access point (5703, again
 *              after DeviceTransportIdentifierNotification 4e0e); CarPlayStartSession carries the Wi-Fi group (1)
 *   tunnel     the AirPlay stream 130 (cp_airplay.c) after the iPhone came over Wi-Fi: as wired (marker and SYN from
 *              us, no acknowledgements), with the wireless identification
 */
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "cp.h"
#include "cp_tel.h"
#include "car_pos.h"

enum { CONTROL = 10, QUEUE = 64 };

/* the route guidance display's component identifier: 1 as car-tested wired (F07, iOS 27.0.1); wireless 2, as 1 is the
 * wireless CarPlay transport there */
#define ROUTE_GUIDANCE_ID(cp) ((cp)->wireless ? 2u : 1u)

struct link {
    const struct iap2_io* io;
    const struct iap2_carplay* cp;
    int mode;
    const char* name;
    unsigned char in[140000];
    unsigned inn;
    unsigned sent_seq, last_rx, synced, peer_maxlen, peer_acks, peer_window, normal;
    unsigned wire_seq, acked, marker_seen, syn_sent;
    long long syn_at, marker_at;
    unsigned char csm[140000];
    unsigned csmn;
    unsigned char frame[70000], msg[70000];
    unsigned char* queue[QUEUE];   /* Bluetooth: whole packets waiting for the iPhone's window */
    unsigned queue_n[QUEUE], queued;
    int identified, authenticated, failed, started, carplay_sent, wifi_sent, wifi_after;
    int basic;   /* the identification without the cluster's messages (PHONE_MSGS), after the iPhone rejected them */
    long long lists_at;   /* StartListUpdates once more then (0: done) */
    int lists_seen;       /* a ListUpdate came */
    int pos_offered;      /* the car's position is in the identification sent last */
    unsigned pos_want;    /* what the iPhone asked for (StartLocationInformation), bits 1 GGA, 2 RMC, 8 vehicle speed */
    struct car_pos pos;
    struct car_sample sample[10];
    int samples;
    long long pos_log;
    unsigned pos_sent, pos_calc, speed_sent;
};

/* The car's position and wheel speed for the iPhone (user 2026-12-24, tunnels): LocationInformationComponent (22), the
 * messages fffa / fffb / fffc and NMEA sentences. Numbers from the public iAP2 catalogues of LIVI and mib2q-carplay-rgi
 * (GPL-3.0), where iPhones asked for the wheel speed and took it. Only with the switch file (car_pos.h) and on the link
 * that carries CarPlay: the iPhone subscribes on one link only. Should it reject the identification with them, it is sent
 * again without them, for this and all later links until the next start. */
#define POS_START 0xfffa
#define POS_DATA 0xfffb
#define POS_STOP 0xfffc
static int g_pos_refused;

/* The cluster's messages (2026-12-03): StartListUpdates / ListUpdate (the iPhone's recent calls and favourites),
 * InitiateCall, EndCall and StopListUpdates. In Apple's iAP2 message catalogue (also listed by ChairPlay, GPL-3.0,
 * which does not use them). InitiateCall car-tested here (2026-12-03, redial); the lists' parameters see start_lists.
 * Should the iPhone reject the identification with them, it is sent again without them (l->basic) and CarPlay starts
 * as before. */
static const unsigned short PHONE_SENT[] = {0x4170, 0x4172, 0x415a, 0x415c};
#define PHONE_TAKEN 0x4171

static pthread_mutex_t g_chip = PTHREAD_MUTEX_INITIALIZER;   /* one chip, several links */

static unsigned char csum(const unsigned char* b, unsigned n)
{
    unsigned s = 0, i;
    for (i = 0; i < n; ++i)
        s += b[i];
    return (unsigned char)(0x100 - (s & 0xff));
}

static int outstanding(const struct link* l)
{
    return (int)((l->wire_seq - l->acked) & 0xff);
}

static int wire(struct link* l, const unsigned char* f, unsigned n)
{
    return l->io->write(l->io->ctx, f, n);
}

/* the queued packets the iPhone's window has room for */
static int flush(struct link* l)
{
    unsigned k = 0;
    int r = 0;
    while (k < l->queued && outstanding(l) < (int)l->peer_window) {
        r |= wire(l, l->queue[k], l->queue_n[k]);
        l->wire_seq = l->queue[k][5];
        free(l->queue[k]);
        ++k;
    }
    memmove(l->queue, l->queue + k, (l->queued - k) * sizeof(l->queue[0]));
    memmove(l->queue_n, l->queue_n + k, (l->queued - k) * sizeof(l->queue_n[0]));
    l->queued -= k;
    return r;
}

static int link_packet(struct link* l, unsigned control, unsigned seq, unsigned session, const unsigned char* p,
                       unsigned n)
{
    unsigned char* f = l->frame;
    const unsigned len = 9 + (n ? n + 1 : 0);
    if (len > sizeof(l->frame))
        return -1;
    f[0] = 0xff;
    f[1] = 0x5a;
    put16(f + 2, len);
    f[4] = (unsigned char)control;
    f[5] = (unsigned char)seq;
    f[6] = (unsigned char)l->last_rx;
    f[7] = (unsigned char)session;
    f[8] = csum(f, 8);
    if (n) {
        memcpy(f + 9, p, n);
        f[9 + n] = csum(p, n);
    }
    if (l->mode == IAP2_BLUETOOTH && n && control == 0x40) {   /* data: within the iPhone's window */
        unsigned char* c;
        if (l->queued == QUEUE || !(c = (unsigned char*)malloc(len))) {
            say("%s: send queue full", l->name);
            return -1;
        }
        memcpy(c, f, len);
        l->queue[l->queued] = c;
        l->queue_n[l->queued++] = len;
        return flush(l);
    }
    return wire(l, f, len);
}

static int csm_send(struct link* l, unsigned id, const unsigned char* params, unsigned n)
{
    unsigned char* m = l->msg;
    unsigned off = 0;
    const unsigned chunk = l->peer_maxlen > 10 ? l->peer_maxlen - 10 : 1000;
    if (n + 6 > sizeof(l->msg))
        return -1;
    m[0] = 0x40;
    m[1] = 0x40;
    put16(m + 2, n + 6);
    put16(m + 4, id);
    memcpy(m + 6, params, n);
    if (id != POS_DATA)
        say("%s: -> %04x (%u bytes)", l->name, id, n + 6);
    while (off < n + 6) {
        const unsigned k = n + 6 - off < chunk ? n + 6 - off : chunk;
        l->sent_seq = (l->sent_seq + 1) & 0xff;
        if (link_packet(l, 0x40, l->sent_seq, CONTROL, m + off, k))
            return -1;
        off += k;
    }
    return 0;
}

/* ---- parameters ---- */

static unsigned prm(unsigned char* b, unsigned at, unsigned id, const void* data, unsigned n)
{
    put16(b + at, n + 4);
    put16(b + at + 2, id);
    if (n)
        memcpy(b + at + 4, data, n);
    return at + 4 + n;
}

static unsigned prm_str(unsigned char* b, unsigned at, unsigned id, const char* s)
{
    return prm(b, at, id, s, (unsigned)strlen(s) + 1);
}

static unsigned prm_u8(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    const unsigned char x = (unsigned char)v;
    return prm(b, at, id, &x, 1);
}

static unsigned prm_u16(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    unsigned char x[2];
    put16(x, v);
    return prm(b, at, id, x, 2);
}

static unsigned prm_u32(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    unsigned char x[4];
    put32(x, v);
    return prm(b, at, id, x, 4);
}

static unsigned prm_u16s(unsigned char* b, unsigned at, unsigned id, const unsigned short* v, unsigned count)
{
    unsigned char x[128];
    unsigned i;
    for (i = 0; i < count; ++i)
        put16(x + 2 * i, v[i]);
    return prm(b, at, id, x, 2 * count);
}

static const unsigned char* prm_find(const unsigned char* p, unsigned n, unsigned id, unsigned* len)
{
    unsigned at = 0;
    while (at + 4 <= n) {
        const unsigned l = get16(p + at), i = get16(p + at + 2);
        if (l < 4 || at + l > n)
            return 0;
        if (i == id) {
            *len = l - 4;
            return p + at + 4;
        }
        at += l;
    }
    return 0;
}

/* IdentificationInformation (1D01) as the probe's (accepted on the car): identity strings, the messages we send and
 * take, power, an external accessory protocol, English, the USB host transport (the NCM control interface) and a
 * media playback HID remote. Wireless (xcertplay's wireless identification): no PowerSourceUpdate but the Wi-Fi
 * configuration (5703) sent, the wireless messages (4e0d, 4e0e, 5702) taken, no power, the Bluetooth transport
 * (the board's address) and the wireless CarPlay transport (the access point's name) */
static int send_identification(struct link* l)
{
    static const unsigned short sent[] = {0x5000, 0x5002, 0x5200, 0x5203, 0xae00, 0xae02, 0x4157, 0x4159,
                                          0x4154, 0x4156, 0xae03, 0x4301, 0x6800, 0x6802, 0x6803};
    static const unsigned short sent_wireless[] = {0x5000, 0x5002, 0x5200, 0x5203, 0xae00, 0xae02, 0x4157, 0x4159,
                                                   0x4154, 0x4156, 0x4301, 0x6800, 0x6802, 0x6803, 0x5703};
    /* 5204 = lanes; accepted with the display's lane limits by iOS 27 on the F07, 2026-11-25 (JayJay3071).
     * Keep the 3 wireless-only messages (4e0d, 4e0e, 5702) at the end for the "!wl" slice below. */
    static const unsigned short taken[] = {0xea00, 0xea01, 0x5001, 0x5201, 0x5202, 0x5204, 0xae01, 0x4158, 0x4155,
                                           0x4300, 0x6801, 0x4e0d, 0x4e0e, 0x5702};
    const struct iap2_carplay* cp = l->cp;
    const int wl = cp->wireless;
    unsigned char b[2048], g[256];
    unsigned at = 0, gn;
    at = prm_str(b, at, 0, "BMW NBT");
    at = prm_str(b, at, 1, "NBT");
    at = prm_str(b, at, 2, "BMW");
    at = prm_str(b, at, 3, "nbt-android-auto");
    at = prm_str(b, at, 4, "1.0");
    at = prm_str(b, at, 5, "1.0");
    {
        unsigned short s[40], t[40];
        unsigned sn = 0, tn = 0, i;
        const unsigned short* base = wl ? sent_wireless : sent;
        const unsigned bn = wl ? sizeof(sent_wireless) / sizeof(sent_wireless[0]) : sizeof(sent) / sizeof(sent[0]);
        for (i = 0; i < bn; ++i)
            s[sn++] = base[i];
        for (i = 0; i < sizeof(taken) / sizeof(taken[0]) - (wl ? 0 : 3); ++i)
            t[tn++] = taken[i];
        if (!l->basic) {
            for (i = 0; i < sizeof(PHONE_SENT) / sizeof(PHONE_SENT[0]); ++i)
                s[sn++] = PHONE_SENT[i];
            t[tn++] = PHONE_TAKEN;
        }
        l->pos_offered = !g_pos_refused && l->mode == (wl ? IAP2_TUNNEL : IAP2_WIRED) && access(car_env("NBT_CAR_GPS_FLAG", CAR_POS_FLAG), F_OK) == 0;
        if (l->pos_offered) {
            s[sn++] = POS_DATA;
            t[tn++] = POS_START;
            t[tn++] = POS_STOP;
        }
        at = prm_u16s(b, at, 6, s, sn);
        at = prm_u16s(b, at, 7, t, tn);
    }
    at = prm_u8(b, at, 8, wl ? 0 : 2);
    at = prm_u16(b, at, 9, 20);
    gn = prm_u8(g, 0, 0, 1);
    gn = prm_str(g, gn, 1, "com.nbtaa.carplay");
    gn = prm_u8(g, gn, 2, 0);
    at = prm(b, at, 10, g, gn);
    at = prm_str(b, at, 12, "en");
    at = prm_str(b, at, 13, "en");
    if (!wl) {
        gn = prm_u16(g, 0, 0, 0);
        gn = prm_str(g, gn, 1, "USBHostTransport");
        gn = prm(g, gn, 2, 0, 0);
        gn = prm_u8(g, gn, 3, cp->ncm_interface);
        gn = prm(g, gn, 4, 0, 0);
        at = prm(b, at, 16, g, gn);
    } else {
        gn = prm_u16(g, 0, 0, 0);
        gn = prm_str(g, gn, 1, "blue");
        gn = prm(g, gn, 2, 0, 0);
        gn = prm(g, gn, 3, cp->bt_mac, 6);
        gn = prm_str(g, gn, 4, "blue");
        gn = prm(g, gn, 5, 0, 0);
        at = prm(b, at, 17, g, gn);
    }
    gn = prm_u16(g, 0, 0, 0);
    gn = prm_str(g, gn, 1, "Media Playback Remote");
    gn = prm_u8(g, gn, 2, 1);
    at = prm(b, at, 18, g, gn);
    if (l->pos_offered) {
        gn = prm_u16(g, 0, 0, 22);
        gn = prm_str(g, gn, 1, "Location");
        gn = prm(g, gn, 17, 0, 0);   /* GPGGA */
        gn = prm(g, gn, 18, 0, 0);   /* GPRMC */
        gn = prm(g, gn, 20, 0, 0);   /* PASCD */
        at = prm(b, at, 22, g, gn);
    }
    /* A route guidance display (iOS 27.0.1, F07, 2026-11-24): without one in the identification the iPhone accepts
     * 5200 but never sends 5201 / 5202. Group 30: 0 identifier, 1 name, 2..5 the longest road / destination /
     * road-after / description text, 6 how many manoeuvres it keeps. */
    gn = prm_u16(g, 0, 0, ROUTE_GUIDANCE_ID(cp));
    gn = prm_str(g, gn, 1, "Instrument Cluster");
    gn = prm_u16(g, gn, 2, 64);
    gn = prm_u16(g, gn, 3, 64);
    gn = prm_u16(g, gn, 4, 64);
    gn = prm_u16(g, gn, 5, 64);
    gn = prm_u16(g, gn, 6, 8);
    gn = prm_u16(g, gn, 7, 64);   /* lane guidance: description length, storage */
    gn = prm_u16(g, gn, 8, 8);
    at = prm(b, at, 30, g, gn);
    /* The car's own Bluetooth is not named here (user 2026-12-01): the iPhone keeps it as a device of its own, apart
     * from the CarPlay car (the 2026-11-27 car-bt component and "Replace Bluetooth address" helped nothing) */
    if (wl) {
        gn = prm_u16(g, 0, 0, 1);
        gn = prm_str(g, gn, 1, cp->ssid);
        gn = prm(g, gn, 2, 0, 0);
        gn = prm_u16(g, gn, 3, 1);
        gn = prm(g, gn, 4, 0, 0);
        gn = prm(g, gn, 5, 0, 0);
        at = prm(b, at, 24, g, gn);
    }
    return csm_send(l, 0x1d01, b, at);
}

static const unsigned char MEDIA_REMOTE[] = {0x05, 0x0c, 0x09, 0x01, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01,
                                             0x95, 0x04, 0x09, 0xb0, 0x09, 0xb1, 0x09, 0xb5, 0x09, 0xb6, 0x81, 0x02,
                                             0x75, 0x04, 0x95, 0x01, 0x81, 0x03, 0xc0};

/* StartListUpdates (4170), with the parameter numbers two Audi CarPlay projects use and got the iPhone's lists with,
 * Bluetooth off (luka-dev's mib2q-carplay-rgi tel_hook.c and ProManiFest2122's mhi2-k3346-carplay-vc k3346_tel.c, both
 * GPL-3.0; the numbers only, this code is ours): 1 the recent calls' properties (0..9: index, number, name, label,
 * address book id, service, type, time, duration, occurrences), 3 at most 25 (iOS gives 12 in CarPlay), 4 combine
 * (1), 6 the favourites' properties (0..5), 8 at most 0 (iOS's own limit). Car 2026-12-03: the numbering remembered
 * from Apple's specification before (properties 0 / 3) got no answer at all. Once more 10 s after the start (iap2_run)
 * unless a ListUpdate came. */
static void start_lists(struct link* l)
{
    unsigned char b[160], g[64];
    unsigned at, gn, i;
    for (gn = 0, i = 0; i <= 9; ++i)
        gn = prm(g, gn, i, 0, 0);
    at = prm(b, 0, 1, g, gn);
    at = prm_u16(b, at, 3, 25);
    at = prm_u8(b, at, 4, 1);
    for (gn = 0, i = 0; i <= 5; ++i)
        gn = prm(g, gn, i, 0, 0);
    at = prm(b, at, 6, g, gn);
    at = prm_u16(b, at, 8, 0);
    csm_send(l, 0x4170, b, at);
}

/* after authentication: power (wired), subscriptions, the HID media remote (as xcertplay's control clients) */
static void start_control(struct link* l)
{
    unsigned char b[512], g[64];
    unsigned at, gn;
    if (!l->cp->wireless) {
        at = prm_u16(b, 0, 0, 1000);   /* 1000 mA for the iPhone */
        at = prm_u8(b, at, 1, 1);      /* charging */
        csm_send(l, 0xae03, b, at);
    }
    gn = prm(g, 0, 1, 0, 0);       /* NowPlaying: title, duration, album, artist, artwork id */
    gn = prm(g, gn, 4, 0, 0);
    gn = prm(g, gn, 6, 0, 0);
    gn = prm(g, gn, 12, 0, 0);
    gn = prm(g, gn, 26, 0, 0);
    at = prm(b, 0, 0, g, gn);
    gn = prm(g, 0, 0, 0, 0);       /* playback: status, elapsed, queue index, queue count, app name */
    gn = prm(g, gn, 1, 0, 0);
    gn = prm(g, gn, 2, 0, 0);
    gn = prm(g, gn, 3, 0, 0);
    gn = prm(g, gn, 7, 0, 0);
    at = prm(b, at, 1, g, gn);
    csm_send(l, 0x5000, b, at);
    at = prm_u16(b, 0, 0, ROUTE_GUIDANCE_ID(l->cp));   /* route guidance for the display named in the identification */
    csm_send(l, 0x5200, b, at);
    at = prm(b, 0, 4, 0, 0);
    at = prm(b, at, 5, 0, 0);
    at = prm(b, at, 6, 0, 0);
    csm_send(l, 0xae00, b, at);
    at = prm(b, 0, 0, 0, 0);
    at = prm(b, at, 4, 0, 0);
    at = prm(b, at, 5, 0, 0);
    csm_send(l, 0x4157, b, at);
    at = prm(b, 0, 0, 0, 0);
    at = prm(b, at, 1, 0, 0);
    at = prm(b, at, 2, 0, 0);
    at = prm(b, at, 3, 0, 0);
    at = prm(b, at, 4, 0, 0);
    at = prm(b, at, 11, 0, 0);
    csm_send(l, 0x4154, b, at);
    if (!l->basic) {
        start_lists(l);
        l->lists_at = ms_now() + 10000;
    }
    at = prm_u16(b, 0, 0, 0);
    at = prm_u16(b, at, 1, 2);
    at = prm_u16(b, at, 2, 1);
    at = prm(b, at, 4, MEDIA_REMOTE, sizeof(MEDIA_REMOTE));
    csm_send(l, 0x6800, b, at);
    l->started = 1;
}

/* AccessoryWiFiConfigurationInformation (5703): SSID, passphrase, security, channel (no BSSID) */
static void wifi_configuration(struct link* l)
{
    const struct iap2_carplay* cp = l->cp;
    unsigned char b[256];
    unsigned at = prm_str(b, 0, 1, cp->ssid);
    at = prm_str(b, at, 2, cp->passphrase);
    at = prm_u8(b, at, 3, cp->security);
    at = prm_u8(b, at, 4, cp->channel);
    say("%s: Wi-Fi \"%s\", channel %u, security %u", l->name, cp->ssid, cp->channel, cp->security);
    csm_send(l, 0x5703, b, at);
}

static void carplay_start(struct link* l)
{
    unsigned char b[512], g[256];
    unsigned at, gn;
    const struct iap2_carplay* cp = l->cp;
    if (cp->wireless) {
        gn = prm_str(g, 0, 0, cp->ssid);
        gn = prm_str(g, gn, 1, cp->passphrase);
        gn = prm_u8(g, gn, 2, cp->channel);
        gn = prm_str(g, gn, 3, cp->address);
        gn = prm_u8(g, gn, 4, cp->security);
        at = prm(b, 0, 1, g, gn);
    } else {
        gn = prm_str(g, 0, 0, cp->address);
        at = prm(b, 0, 0, g, gn);
    }
    at = prm_u32(b, at, 2, cp->port);
    at = prm_str(b, at, 3, cp->mac);
    at = prm_str(b, at, 4, cp->public_key);
    at = prm_str(b, at, 5, cp->source_version);
    say("%s: CarPlayStartSession: [%s]:%u, %s%s", l->name, cp->address, cp->port, cp->mac,
        cp->wireless ? ", over Wi-Fi" : "");
    csm_send(l, 0x4301, b, at);
    l->carplay_sent++;
    cp_reached(STOP_IAP2);
    cp_step(STEP_WIFI, cp->wireless ? "Wireless: iPhone joining the Wi-Fi" : "CarPlay: waiting for the iPhone to connect");
}

/* NowPlayingUpdate: the media item (0: title 1, ...) and the playback (1: status 0, elapsed ms 1, queue index 2).
 * A new track (another title or queue index, or an elapsed time near 0) ends the quiet after next / previous */
/* ---- for the cluster (nbt_knob's lists, 2026-12-03) ----
 * RAM files, each written whole (name.tmp + rename), one line each:
 *   /fs/ram3/nbt-cp-nowplaying   title, artist, "queue index (0-based) queue count"
 *   /fs/ram3/nbt-cp-call         "status direction" (as CallStateUpdate), number, name
 *   /fs/ram3/nbt-cp-signal       the signal strength (CommunicationsUpdate, 0..5)
 *   /fs/ram3/nbt-cp-recents      one line per call: type (i incoming, o outgoing, m missed, ? not known) TAB number
 *                                TAB name; /fs/ram3/nbt-cp-favourites: "f" TAB number TAB name
 * Texts: tabs and line breaks become spaces. */
static void text_of(char* out, unsigned size, const unsigned char* v, unsigned n)
{
    unsigned i, k = 0;
    for (i = 0; v && i < n && v[i] && k + 1 < size; ++i)
        out[k++] = v[i] == '\t' || v[i] == '\n' || v[i] == '\r' ? ' ' : (char)v[i];
    out[k] = 0;
}

static void cluster_write(const char* path, const char* text)
{
    file_write(path, text, (unsigned)strlen(text));
    chmod(path, 0644);
}

static struct {
    char title[128], artist[128];
    unsigned index, count;
    char written[300];
} g_np = {"", "", ~0u, 0, ""};

static void now_playing_file(void)
{
    char b[300];
    snprintf(b, sizeof(b), "%s\n%s\n%d %u\n", g_np.title, g_np.artist, g_np.index == ~0u ? -1 : (int)g_np.index,
             g_np.count);
    if (!strcmp(b, g_np.written))
        return;
    strcpy(g_np.written, b);
    cluster_write("/fs/ram3/nbt-cp-nowplaying", b);
}

static void now_playing(struct link* l, const unsigned char* p, unsigned n)
{
    static char title[128];
    static unsigned index = ~0u;
    unsigned len, l2, ln;
    const unsigned char* g = prm_find(p, n, 1, &len);
    const unsigned char* item = prm_find(p, n, 0, &ln);
    const unsigned char *st, *v;
    int track = 0;
    if (item && (v = prm_find(item, ln, 1, &l2)) != 0 && l2 && strncmp(title, (const char*)v, sizeof(title) - 1)) {
        snprintf(title, sizeof(title), "%.*s", (int)l2, (const char*)v);
        track = 1;
    }
    if (item && (v = prm_find(item, ln, 1, &l2)) != 0)
        text_of(g_np.title, sizeof(g_np.title), v, l2);
    if (item && (v = prm_find(item, ln, 12, &l2)) != 0)
        text_of(g_np.artist, sizeof(g_np.artist), v, l2);
    if (g && (v = prm_find(g, len, 3, &l2)) != 0 && l2 == 4)
        g_np.count = get32(v);
    if (g && (v = prm_find(g, len, 2, &l2)) != 0 && l2 == 4)
        g_np.index = get32(v);
    now_playing_file();
    if (g && (v = prm_find(g, len, 2, &l2)) != 0 && l2 == 4 && get32(v) != index) {
        index = get32(v);
        track = 1;
    }
    if (g && (v = prm_find(g, len, 1, &l2)) != 0 && l2 == 4 && get32(v) < 1500)
        track = 1;
    if (track)
        audio_track_changed();
    if (!g || !(st = prm_find(g, len, 0, &l2)) || l2 < 1)
        return;
    say("%s: playback state %u", l->name, st[0]);
    audio_set_playing(st[0] == 1);
    flag_set("/fs/ram3/nbt-aa-media", st[0] == 1 ? "2\n" : "3\n");
}

/* CallStateUpdate (4155): Status 2 = 0 disconnected, 1 sending, 2 ringing, 3 connecting, 4 active, 5 held,
 * 6 disconnecting; Direction 3 = 1 incoming, 2 outgoing. The steering wheel's phone button answers or ends over the
 * telephony HID (cp_input.c).
 * Each parameter's length is checked (2026-12-03): an update with an empty Status read the byte after it, which can
 * look like 0 = disconnected and ended a ringing call here; Status and Direction also shared one length. An update
 * whose Status is empty, missing or not one of the seven is ignored: the state stays as it was. An empty Direction is
 * "not known". The GPL fork of this code ("Modified by OrpheeGT") fixed the same. */
volatile int g_call_status;

/* the call's number, name and UUID for the cluster and EndCall (cp_cmd) */
static struct {
    char number[64], name[96];
    unsigned char uuid[64];
    unsigned uuid_n;
} g_call;

static void call_file(int st, int dir)
{
    char b[256];
    snprintf(b, sizeof(b), "%d %d\n%s\n%s\n", st, dir, g_call.number, g_call.name);
    cluster_write("/fs/ram3/nbt-cp-call", b);
}

static void call_state(struct link* l, const unsigned char* p, unsigned n)
{
    static const char* const names[] = {"disconnected", "sending", "ringing", "connecting", "active", "held",
                                        "disconnecting"};
    unsigned vn = 0, dn = 0, un = 0;
    const unsigned char* v = prm_find(p, n, 2, &vn);
    const unsigned char* d = prm_find(p, n, 3, &dn);
    const unsigned char* u = prm_find(p, n, 4, &un);   /* CallUUID: one call from another (cp_tel.c) */
    const int dir = d && dn >= 1 ? d[0] : 0;
    int st;
    if (!v || vn < 1 || v[0] > 6) {
        say("%s: call update with %s: ignored (the state stays %d)", l->name,
            !v ? "no status" : vn < 1 ? "an empty status" : "an unknown status", g_call_status);
        return;
    }
    st = v[0];
    if (!g_call_status && st) {   /* a new call, also without a UUID */
        g_call.number[0] = g_call.name[0] = 0;
        g_call.uuid_n = 0;
    }
    g_call_status = st;
    {   /* number (RemoteID 0) and name (DisplayName 1): a new UUID is a new call */
        unsigned rn = 0, nn = 0;
        const unsigned char* r = prm_find(p, n, 0, &rn);
        const unsigned char* nm = prm_find(p, n, 1, &nn);
        if (u && un && un <= sizeof(g_call.uuid) && (un != g_call.uuid_n || memcmp(u, g_call.uuid, un))) {
            memcpy(g_call.uuid, u, un);
            g_call.uuid_n = un;
            g_call.number[0] = g_call.name[0] = 0;
        }
        if (r && rn && r[0])
            text_of(g_call.number, sizeof(g_call.number), r, rn);
        if (nm && nn && nm[0])
            text_of(g_call.name, sizeof(g_call.name), nm, nn);
        call_file(st, dir);
    }
    say("%s: call %s%s", l->name, names[st], dir == 1 ? " (incoming)" : dir == 2 ? " (outgoing)" : "");
    if (st >= 1 && st <= 5)   /* nbt_knob: the iPhone has a call (over CarPlay or Bluetooth) */
        flag_set("/fs/ram3/nbt-aa-phonecall", 0);
    else
        flag_clear("/fs/ram3/nbt-aa-phonecall");
    if (st >= 1 && st <= 5)   /* cp_audio.c: Play after the call if the iPhone does not resume the music */
        audio_call_state(1);
    else if (st == 0)
        audio_call_state(0);
    tel_call_state(st, dir, u, u ? un : 0);   /* the CarPlay-only call mode's call plan */
}

/* CommunicationsUpdate (4158): the signal strength (0, a u8, 0..5 bars) */
static void communications(struct link* l, const unsigned char* p, unsigned n)
{
    static int last = -1;
    unsigned len;
    const unsigned char* v = prm_find(p, n, 0, &len);
    char b[16];
    if (!v || len < 1 || v[0] == last)
        return;
    last = v[0];
    say("%s: signal strength %u", l->name, v[0]);
    snprintf(b, sizeof(b), "%u\n", v[0]);
    cluster_write("/fs/ram3/nbt-cp-signal", b);
}

/* ListUpdate (4171), numbered as the projects named at start_lists: 0 the recent calls available, 1 one recent call
 * (group: 0 index u16, 1 number, 2 name, 6 type 1 received / 2 dialled / 3 missed), 2 their count (u16); 5 the
 * favourites available, 6 one favourite (0 index, 1 number, 2 name), 7 their count. A list may come in several
 * updates: the count sets its length, each entry goes to its index (as those projects merge it). Each list is
 * written whole after every update that touched it; the first entry of each list is logged with its parameters. */
enum { LIST_MAX = 30 };
struct list_entry {
    char number[64], name[96];
    int type;
};
static struct phone_list {
    struct list_entry e[LIST_MAX];
    unsigned n;
    int logged;
} g_rec, g_fav;

static void list_entry(struct link* l, struct phone_list* pl, const unsigned char* e, unsigned en, int fav)
{
    unsigned len, a = 0, index = pl->n;
    const unsigned char* v;
    struct list_entry x;
    memset(&x, 0, sizeof(x));
    x.type = -1;
    if ((v = prm_find(e, en, 0, &len)) != 0 && len == 2)
        index = get16(v);
    if ((v = prm_find(e, en, 1, &len)) != 0)
        text_of(x.number, sizeof(x.number), v, len);
    if ((v = prm_find(e, en, 2, &len)) != 0)
        text_of(x.name, sizeof(x.name), v, len);
    if (!fav && (v = prm_find(e, en, 6, &len)) != 0 && len >= 1)
        x.type = v[0];
    if (!pl->logged++) {
        char ids[96] = "";
        unsigned k = 0;
        while (a + 4 <= en && k + 12 < sizeof(ids)) {
            const unsigned p = get16(e + a);
            k += (unsigned)snprintf(ids + k, sizeof(ids) - k, " %u(%u)", get16(e + a + 2), p >= 4 ? p - 4 : 0);
            if (p < 4)
                break;
            a += p;
        }
        say("%s: %s, first entry: parameters%s; index %u, type %d", l->name, fav ? "favourites" : "recent calls", ids,
            index, x.type);
    }
    if (index >= LIST_MAX)
        return;
    pl->e[index] = x;
    if (pl->n <= index)
        pl->n = index + 1;
}

static void list_file(struct phone_list* pl, int fav, const char* path)
{
    static char b[8192];
    unsigned i, at = 0;
    b[0] = 0;
    for (i = 0; i < pl->n && at < sizeof(b) - 1; ++i) {
        const struct list_entry* x = &pl->e[i];
        if (!x->number[0] && !x->name[0])
            continue;
        at += (unsigned)snprintf(b + at, sizeof(b) - at, "%c\t%s\t%s\n",
                                 fav ? 'f' : x->type == 1 ? 'i' : x->type == 2 ? 'o' : x->type == 3 ? 'm' : '?',
                                 x->number, x->name);
    }
    if (at >= sizeof(b))
        b[sizeof(b) - 1] = 0;
    cluster_write(path, b);
}

static void lists(struct link* l, const unsigned char* p, unsigned n)
{
    unsigned a = 0;
    int rec = 0, fav = 0;
    l->lists_seen = 1;
    while (a + 4 <= n) {
        const unsigned pl = get16(p + a), id = get16(p + a + 2);
        const unsigned char* v = p + a + 4;
        if (pl < 4 || a + pl > n)
            break;
        if (id == 1 || id == 6)
            list_entry(l, id == 1 ? &g_rec : &g_fav, v, pl - 4, id == 6);
        else if ((id == 2 || id == 7) && pl - 4 == 2) {
            struct phone_list* t = id == 2 ? &g_rec : &g_fav;
            t->n = get16(v) < LIST_MAX ? get16(v) : LIST_MAX;
            say("%s: %s count %u", l->name, id == 2 ? "recent calls" : "favourites", get16(v));
        } else if ((id == 0 || id == 5) && pl > 4)
            say("%s: %s %savailable", l->name, id == 0 ? "recent calls" : "favourites", v[0] ? "" : "not ");
        if (id <= 2)
            rec = 1;
        else if (id >= 5 && id <= 7)
            fav = 1;
        a += pl;
    }
    if (rec) {
        say("%s: recent calls: %u", l->name, g_rec.n);
        list_file(&g_rec, 0, "/fs/ram3/nbt-cp-recents");
    }
    if (fav) {
        say("%s: favourites: %u", l->name, g_fav.n);
        list_file(&g_fav, 1, "/fs/ram3/nbt-cp-favourites");
    }
}

/* nbt_knob's commands for the iPhone (/fs/ram3/nbt-cp-cmd, one line; taken by the first link that reads it):
 *   dial <number>   InitiateCall (415a): 0 type 0 (a destination), 1 the number, 2 service 1 (telephony)
 *   end             EndCall (415c): 0 the call's UUID, 1 action 0 (end / decline)
 *   redial          InitiateCall (415a): 0 type 2 (redial)
 * Checked every loop round (at most 300 ms) on a link that has started, never with the basic identification. */
static void commands(struct link* l)
{
    char tmp[64], line[128] = "";
    unsigned char b[256];
    unsigned at;
    FILE* f;
    if (!l->started || l->basic || access("/fs/ram3/nbt-cp-cmd", F_OK) != 0)
        return;
    snprintf(tmp, sizeof(tmp), "/fs/ram3/nbt-cp-cmd.%s", l->name);
    if (rename("/fs/ram3/nbt-cp-cmd", tmp) != 0)
        return;
    if ((f = fopen(tmp, "r")) != 0) {
        if (!fgets(line, sizeof(line), f))
            line[0] = 0;
        fclose(f);
    }
    unlink(tmp);
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "dial ", 5) && line[5]) {
        at = prm_u8(b, 0, 0, 0);
        at = prm_str(b, at, 1, line + 5);
        at = prm_u8(b, at, 2, 1);
        say("%s: InitiateCall (nbt_knob, the cluster's list)", l->name);   /* not the number: testers post the log */
        csm_send(l, 0x415a, b, at);
    } else if (!strcmp(line, "redial")) {
        at = prm_u8(b, 0, 0, 2);
        say("%s: InitiateCall redial (nbt_knob, the cluster's list)", l->name);
        csm_send(l, 0x415a, b, at);
    } else if (!strcmp(line, "end")) {
        if (!g_call.uuid_n) {
            say("%s: EndCall asked, but no call known", l->name);
            return;
        }
        at = prm(b, 0, 0, g_call.uuid, g_call.uuid_n);
        at = prm_u8(b, at, 1, 0);
        say("%s: EndCall (nbt_knob, the cluster's list)", l->name);
        csm_send(l, 0x415c, b, at);
    } else
        say("%s: command \"%s\" not known", l->name, line);
}

static void pos_sentence(struct link* l, const char* s)
{
    unsigned char b[300];
    csm_send(l, POS_DATA, b, prm_str(b, 0, 0, s));
}

/* every loop round while the iPhone wants it: a position about once a second, the wheel speed in one sentence a second */
static void position(struct link* l)
{
    struct car_pos* c = &l->pos;
    const long long now = ms_now();
    const int calc = c->calc, had = c->ok;
    char s[256];
    if (!l->pos_want)
        return;
    if (car_pos_poll(c, now)) {
        const time_t utc = time(0);
        if (l->pos_want & 1) {
            car_gga(s, c, utc);
            pos_sentence(l, s);
        }
        if (l->pos_want & 2) {
            car_rmc(s, c, utc);
            pos_sentence(l, s);
        }
        if (!had)
            say("%s: the car's position goes to the iPhone (%d satellites)", l->name, c->sats);
        ++l->pos_sent;
        l->pos_calc += c->calc;
    }
    if (c->calc != calc) {   /* no place in the log, only how far */
        if (c->calc)
            say("%s: no position from the navigation at %.0f km/h: worked out from the wheels", l->name, c->speed * 3.6);
        else if (c->gap >= 0)
            say("%s: the navigation's position is back after %.0f m worked out: %.0f m off", l->name, c->calc_m, c->gap);
    }
    if (had && !c->ok)
        say("%s: no position any more", l->name);
    if (l->pos_want & 8) {
        if (c->wheel < 0)
            l->samples = 0;
        else if (!l->samples || now - l->sample[l->samples - 1].ms >= 190) {
            if (l->samples && now - l->sample[l->samples - 1].ms > 2000)
                l->samples = 0;   /* a gap: not late, but dropped */
            l->sample[l->samples].ms = now;
            l->sample[l->samples].mms = (long)(c->wheel * 1000 + 0.5);
            l->sample[l->samples++].gear = c->gear;
            if (l->samples == 10 || now - l->sample[0].ms >= 780) {
                car_pascd(s, l->sample, l->samples);
                l->samples = 0;
                pos_sentence(l, s);
                if (!l->speed_sent++)
                    say("%s: the wheel speed goes to the iPhone", l->name);
            }
        }
    }
    if (now - l->pos_log >= 60000) {
        if (l->pos_log)
            say("%s: car position: %u sent (%u worked out), %u wheel speed sentences in 60 s", l->name, l->pos_sent, l->pos_calc, l->speed_sent);
        l->pos_log = now;
        l->pos_sent = l->pos_calc = 0;
        l->speed_sent = l->speed_sent ? 1 : 0;
    }
}

/* a text parameter into out (one line); 1 if it changed */
static int np_text(const unsigned char* g, unsigned len, unsigned id, char* out, unsigned size)
{
    char t[204];
    unsigned l, i;
    const unsigned char* v = prm_find(g, len, id, &l);
    if (!v)
        return 0;
    if (l >= size)
        l = size - 1;
    if (l >= sizeof(t))
        l = sizeof(t) - 1;
    for (i = 0; i < l && v[i]; ++i)
        t[i] = v[i] == '\n' || v[i] == '\r' ? ' ' : (char)v[i];
    t[i] = 0;
    if (!strcmp(t, out))
        return 0;
    strcpy(out, t);
    return 1;
}

/* The iPhone's route guidance for the instrument cluster: the same nav.state as oneplus_native writes for Android Auto
 * (read by nbt_cluster). 5202 = one manoeuvre of the route (1 index, 3 type, 4 road after it, 10 other roads' angles,
 * 11 exit angle clockwise from straight on: 90 = right, -90 = left); 5201 = the state (1: 1 = guiding, 6 = proceed to
 * route), the distance to the next manoeuvre (10 metres, 11 text, 12 unit: 0 km, 1 mi, 2 m, 3 yd, 4 ft) and the coming
 * manoeuvres' indices (13). 5204 = one lane picture (1 index, 2 per lane: 1 status, 0 = not to take, 2 angles, 3 the
 * angle to drive); 5201 names which one to show (16 index, 18 showing). nav.state's roundabout angle is Android Auto's
 * (90 right, 180 straight on, 270 left), so 180 - the iPhone's. */
#ifndef NAV_STATE
#define NAV_STATE "/fs/ram3/nbt-aa-native/nav.state"
#endif
/* 2026-12-15, our own additions for cphud (after ext=1 in nav.state; nbt_cluster leaves them out): the iPhone's state
 * as it is (5 = rerouting), every direction of each lane, a roundabout's exit number, the arrival (5201: 5 = seconds
 * since 1970, 6 = seconds left, 7 = metres left; numbers as st1ng's rghook.c and the MIB2 projects read them).
 * The iPhone numbers a route's manoeuvres and lane pictures upwards. They are kept by that number in slots: with the
 * number as the place, a route's guidance ended at manoeuvre 64 and its lanes at picture 16. */
struct man {
    unsigned used, idx;   /* these two first: slot_find / slot_for */
    int type, angle;
    char road[124];
    char exits[36];   /* the junction's other roads, as nav.state's exits= */
};
struct lane_pic {
    unsigned used, idx;
    char text[40];    /* "4h,1o,1o" as nbt_cluster reads it: one direction per lane */
    char all[160];    /* "1o+4h,1o": every direction, as cphud reads it */
};
static struct man g_man[128];
static struct lane_pic g_lanes[48];
static struct {
    unsigned seq, state, unit, cur, next, has_next, lane, lanes_on, arrival_said;
    long long dist, written, eta, left_s, dest_m;   /* the last three: 0 = not known */
    char dist_text[16], cur_road[124];   /* cur_road: the road the car is on (5201: 3), also without a route */
} g_rg;

static void* slot_find(void* base, unsigned count, unsigned size, unsigned idx)
{
    unsigned i;
    for (i = 0; i < count; ++i) {
        unsigned* s = (unsigned*)((char*)base + i * size);
        if (s[0] && s[1] == idx)
            return s;
    }
    return 0;
}

/* the slot of number idx, or one for it: a free one, else the lowest number already passed (below cur), else the
 * farthest ahead if that is farther than idx; 0 = none, idx is farther away than everything kept */
static void* slot_for(void* base, unsigned count, unsigned size, unsigned idx, unsigned cur)
{
    unsigned i, *s, *free_one = 0, *low = 0, *high = 0;
    if ((s = (unsigned*)slot_find(base, count, size, idx)) != 0)
        return s;
    for (i = 0; i < count; ++i) {
        s = (unsigned*)((char*)base + i * size);
        if (!s[0]) {
            free_one = s;
            break;
        }
        if (s[1] < cur && (!low || s[1] < low[1]))
            low = s;
        if (s[1] > cur && (!high || s[1] > high[1]))
            high = s;
    }
    s = free_one ? free_one : low ? low : high && high[1] > idx ? high : 0;
    if (s) {
        memset(s, 0, size);
        s[0] = 1;
        s[1] = idx;
    }
    return s;
}
#define MAN_FIND(i) ((struct man*)slot_find(g_man, 128, sizeof(g_man[0]), (i)))
#define LANES_FIND(i) ((struct lane_pic*)slot_find(g_lanes, 48, sizeof(g_lanes[0]), (i)))

/* a number parameter of 1 to 8 bytes; 1 if it is there */
static int prm_num(const unsigned char* p, unsigned n, unsigned id, long long* out)
{
    unsigned l, i;
    unsigned long long x = 0;
    const unsigned char* v = prm_find(p, n, id, &l);
    if (!v || l < 1 || l > 8)
        return 0;
    for (i = 0; i < l; ++i)
        x = x << 8 | v[i];
    *out = (long long)x;
    return 1;
}

/* 1 = on the route, 6 = "proceed to the route" (parked beside the road: the first manoeuvre is already given; car
 * 2026-11-25) */
#define GUIDING (g_rg.state == 1 || g_rg.state == 6)

/* iAP2 manoeuvre type -> Android Auto's (as nbt_cluster draws it) */
static int nav_type(unsigned t)
{
    switch (t) {
    case 1: case 20: return 7;                 /* left */
    case 2: case 21: return 8;                 /* right */
    case 47: return 9;                         /* sharp left */
    case 48: return 10;                        /* sharp right */
    case 49: return 5;                         /* slight left */
    case 50: return 6;                         /* slight right */
    case 13: return 3;                         /* keep left */
    case 14: return 4;                         /* keep right */
    case 4: case 18: case 26: return 11;       /* U-turn */
    case 22: case 52: return 13;               /* ramp / change of motorway to the left */
    case 8: case 23: case 53: return 14;       /* ... to the right */
    case 10: case 12: case 24: case 25: case 27: return 39;   /* arrival */
    case 6: case 7: case 19: return 34;        /* roundabout */
    default: return t >= 28 && t <= 46 ? 34 : 0;   /* roundabout exit 1..19; else straight */
    }
}

static void nav_write(void)
{
    static const struct man none;   /* a manoeuvre not received (yet): straight on without a road, as before */
    char buf[1400];
    const int on = GUIDING, two = on && g_rg.has_next;
    const struct man* c = on ? MAN_FIND(g_rg.cur) : 0;
    const struct man* x = two ? MAN_FIND(g_rg.next) : 0;
    const struct lane_pic* lp = on && g_rg.lanes_on ? LANES_FIND(g_rg.lane) : 0;
    const int type = c ? nav_type((unsigned)c->type) : 0;
    int m;
    if (!c)
        c = &none;
    if (!x)
        x = &none;
    m = snprintf(buf, sizeof(buf),
                           "seq=%u\nstatus=%d\ntype=%d\nangle=%d\nhas_angle=%d\ndist_m=%lld\ndist_text=%s\nunit=%u\nroad=%s\n"
                           "type2=%d\nroad2=%s\nlanes=%s\nexits=%s\n"
                           "ext=1\nroute_state=%u\nlanes_all=%s\nexit_no=%d\neta_utc=%lld\nleft_s=%lld\ndest_m=%lld\ncur_road=%s\n",
                           ++g_rg.seq, on, type, on ? 180 - c->angle : 0, type == 34, g_rg.dist, g_rg.dist_text,
                           g_rg.unit, c->road, two ? nav_type((unsigned)x->type) : -1, x->road, lp ? lp->text : "",
                           type == 34 ? c->exits : "",
                           g_rg.state, lp ? lp->all : "", c->type >= 28 && c->type <= 46 ? c->type - 27 : 0,
                           g_rg.eta, g_rg.left_s, g_rg.dest_m, g_rg.cur_road);
    int fd;
    if (m <= 0 || m >= (int)sizeof(buf) || (fd = open(NAV_STATE ".tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0)
        return;
    if (write(fd, buf, (size_t)m) == m)
        rename(NAV_STATE ".tmp", NAV_STATE);
    close(fd);
    g_rg.written = ms_now();
}

static void manoeuvre(const unsigned char* p, unsigned n)
{
    unsigned l, i, at = 0, len = 0;
    struct man* g;
    const unsigned char* v = prm_find(p, n, 1, &l);
    if (!v || l < 2 || (g = (struct man*)slot_for(g_man, 128, sizeof(g_man[0]), i = get16(v), g_rg.cur)) == 0)
        return;
    while (at + 4 <= n) {   /* every parameter 10 is another road of the junction; the one we came from is left out */
        const unsigned pl = get16(p + at);
        if (pl < 4 || at + pl > n)
            break;
        if (get16(p + at + 2) == 10 && pl >= 6 && len + 6 < sizeof(g->exits)) {
            const int a = (short)get16(p + at + 4);
            if (a > -160 && a < 160)
                len += (unsigned)snprintf(g->exits + len, sizeof(g->exits) - len, "%s%d", len ? "," : "", 180 - a);
        }
        at += pl;
    }
    g->exits[len] = 0;
    if ((v = prm_find(p, n, 3, &l)) != 0 && l >= 1)
        g->type = v[0];
    if ((v = prm_find(p, n, 11, &l)) != 0 && l >= 2)
        g->angle = (short)get16(v);
    np_text(p, n, 4, g->road, sizeof(g->road));
    if (nav_type((unsigned)g->type) == 34)
        say("iap2: manoeuvre %u: roundabout type %d, exit at %d degrees, others %s", i, g->type, g->angle, g->exits);
}

/* an angle (clockwise from straight on) -> the lane arrow's shape in nav.state */
static int lane_shape(int a)
{
    const int right = a > 0, m = a < 0 ? -a : a;
    return m < 20 ? 1 : m < 68 ? 2 + right : m < 113 ? 4 + right : m < 170 ? 6 + right : 8 + right;
}

/* every direction of one lane (its parameters 2, one angle or a list each): "1o+4h"; hl = the angle to drive, 1000 =
 * the iPhone named none (then all of a lane to take are) */
static unsigned lane_dirs(const unsigned char* g, unsigned n, int take, int hl, char* out, unsigned size)
{
    unsigned at = 0, len = 0, seen = 0, k;
    const int want = hl == 1000 ? 0 : lane_shape(hl);
    while (at + 4 <= n) {
        const unsigned sl = get16(g + at);
        if (sl < 4 || at + sl > n)
            break;
        for (k = 4; get16(g + at + 2) == 2 && k + 2 <= sl; k += 2) {
            const int sh = lane_shape((short)get16(g + at + k));
            if (seen & 1u << sh || len + 4 > size)
                continue;
            seen |= 1u << sh;
            len += (unsigned)snprintf(out + len, size - len, "%s%d%c", len ? "+" : "", sh,
                                      take && (!want || sh == want) ? 'h' : 'o');
        }
        at += sl;
    }
    if (take && want && !(seen & 1u << want) && len + 4 <= size)
        len += (unsigned)snprintf(out + len, size - len, "%s%dh", len ? "+" : "", want);
    if (!len)
        len = (unsigned)snprintf(out, size, "1%c", take ? 'h' : 'o');
    return len;
}

static void lane_guidance(const unsigned char* p, unsigned n)
{
    static unsigned shown;
    unsigned l, i, at = 0, len = 0, alen = 0;
    struct lane_pic* lp;
    const unsigned char* v = prm_find(p, n, 1, &l);
    if (shown < 8) {   /* the first ones whole: the layout is unconfirmed */
        shown++;
        hexdump("iap2: lanes", p, n < 400 ? n : 400);
    }
    if (!v || l < 2 ||
        (lp = (struct lane_pic*)slot_for(g_lanes, 48, sizeof(g_lanes[0]), i = get16(v), g_rg.lane)) == 0)
        return;
    lp->all[0] = 0;
    while (at + 4 <= n) {   /* every parameter 2 is one lane, left to right */
        const unsigned gl = get16(p + at), id = get16(p + at + 2);
        unsigned sl, al;
        const unsigned char *s, *a;
        if (gl < 4 || at + gl > n)
            break;
        if (id == 2 && len + 6 < sizeof(lp->text)) {
            const unsigned char* g = p + at + 4;
            const int take = (s = prm_find(g, gl - 4, 1, &sl)) != 0 && sl >= 1 && s[0] != 0;
            char d[24];
            a = take ? prm_find(g, gl - 4, 3, &al) : 0;
            if (a && (al < 2 || get16(a) == 1000))   /* 1000 = no angle named (it was drawn as a U-turn) */
                a = 0;
            lane_dirs(g, gl - 4, take, a ? (short)get16(a) : 1000, d, sizeof(d));
            if (alen + strlen(d) + 2 <= sizeof(lp->all))
                alen += (unsigned)snprintf(lp->all + alen, sizeof(lp->all) - alen, "%s%s", alen ? "," : "", d);
            if (!a)
                a = prm_find(g, gl - 4, 2, &al);
            len += (unsigned)snprintf(lp->text + len, sizeof(lp->text) - len, "%s%d%c", len ? "," : "",
                                      a && al >= 2 ? lane_shape((short)get16(a)) : 1, take ? 'h' : 'o');
        }
        at += gl;
    }
    lp->text[len] = 0;
    if (g_rg.lanes_on && g_rg.lane == i)
        nav_write();
}

static void route_guidance(const unsigned char* p, unsigned n)
{
    static const unsigned char units[5] = {3, 5, 1, 7, 6};   /* -> nav.state: km, mi, m, yd, ft */
    unsigned l;
    const unsigned char* v;
    if ((v = prm_find(p, n, 1, &l)) != 0 && l >= 1) {
        if (v[0] != g_rg.state)
            say("iap2: route guidance state %u", v[0]);
        g_rg.state = v[0];
    }
    if ((v = prm_find(p, n, 10, &l)) != 0 && l >= 4)
        g_rg.dist = get32(v);
    if ((v = prm_find(p, n, 12, &l)) != 0 && l >= 1)
        g_rg.unit = v[0] < 5 ? units[v[0]] : 0;
    np_text(p, n, 11, g_rg.dist_text, sizeof(g_rg.dist_text));
    if ((v = prm_find(p, n, 13, &l)) != 0 && l >= 2) {
        g_rg.cur = get16(v);
        g_rg.has_next = l >= 4;
        if (g_rg.has_next)
            g_rg.next = get16(v + 2);
    }
    if ((v = prm_find(p, n, 16, &l)) != 0 && l >= 2)
        g_rg.lane = get16(v);
    if ((v = prm_find(p, n, 18, &l)) != 0 && l >= 1)
        g_rg.lanes_on = v[0];
    if (g_rg.state == 0)   /* no route: no arrival either (what this message brings is taken below) */
        g_rg.eta = g_rg.left_s = g_rg.dest_m = 0, g_rg.arrival_said = 0, g_rg.cur_road[0] = 0;
    np_text(p, n, 3, g_rg.cur_road, sizeof(g_rg.cur_road));
    prm_num(p, n, 5, &g_rg.eta);
    prm_num(p, n, 6, &g_rg.left_s);
    prm_num(p, n, 7, &g_rg.dest_m);
    if (g_rg.eta && !g_rg.arrival_said) {   /* once per route: shows in the log whether the clock is UTC */
        g_rg.arrival_said = 1;
        say("iap2: arrival %lld, %lld s and %lld m left (this clock %lld)", g_rg.eta, g_rg.left_s, g_rg.dest_m,
            (long long)time(0));
    }
    nav_write();
}

/* Everything the iPhone tells over iAP2, one line a message (2026-12-15, for finding out what there is): only while the
 * file cp-trace is in the package's folder. "ms id param=value ...": up to 8 bytes as a number, text as text, else hex.
 * Of the phone's messages (calls, lists: 41xx) only the lengths; nothing of the authentication (aaxx). The reader moves
 * the file away (it is opened for every line); without one it starts again at 4 MB. */
#define TRACE "/fs/ram3/nbt-aa-native/iap2-trace.txt"
static void trace(const struct link* l, unsigned id, const unsigned char* p, unsigned n)
{
    static int on = -1;
    unsigned at = 0, i, j;
    struct stat st;
    FILE* f;
    if (on < 0)
        on = access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/cp-trace", F_OK) == 0;
    if (!on || (id >> 8) == 0xaa)
        return;
    if (stat(TRACE, &st) == 0 && st.st_size > 4 * 1024 * 1024)
        unlink(TRACE);
    if ((f = fopen(TRACE, "a")) == 0)
        return;
    fprintf(f, "%lld %s %04x", ms_now(), l->name, id);
    while (at + 4 <= n) {
        const unsigned pl = get16(p + at), k = pl - 4;
        const unsigned char* v = p + at + 4;
        if (pl < 4 || at + pl > n)
            break;
        fprintf(f, " %u", get16(p + at + 2));
        for (j = k, i = 0; i < k; ++i)
            if (v[i] < 0x20 || v[i] == 0x7f) {
                j = i;
                break;
            }
        if ((id >> 8) == 0x41)
            fprintf(f, "(%u)", k);
        else if (k > 1 && (j == k || (j == k - 1 && !v[j] && j > 0)))
            fprintf(f, "=\"%.*s\"", (int)j, (const char*)v);
        else if (k >= 1 && k <= 8) {
            unsigned long long x = 0;
            for (i = 0; i < k; ++i)
                x = x << 8 | v[i];
            fprintf(f, "=%llu", x);
        } else {
            fprintf(f, "=x");
            for (i = 0; i < k && i < 400; ++i)
                fprintf(f, "%02x", v[i]);
        }
        at += pl;
    }
    fputc('\n', f);
    fclose(f);
}

static void on_message(struct link* l, unsigned id, const unsigned char* p, unsigned n)
{
    unsigned char out[1400], sig[128];
    unsigned at, len, sl;
    const unsigned char* v;
    trace(l, id, p, n);
    if (id != 0x5001 && id != 0xae01 && id != 0x5201 && id != 0x5202 && id != 0x5204)
        say("%s: <- %04x (%u bytes)", l->name, id, n + 6);
    switch (id) {
    case 0x5201:   /* route guidance for the instrument cluster (JayJay3071): nav.state for nbt_cluster */
        route_guidance(p, n);
        break;
    case 0x5202:
        manoeuvre(p, n);
        break;
    case 0xae01: {   /* the iPhone's power update, logged when it changes: some iPhones leave USB 0.1 s after our ae03
                      * (1000 mA, charging) and whether the charging has a part in that is not known (JayJay #157) */
        static unsigned char last[64];
        static unsigned last_n = ~0u;
        const unsigned k = n < sizeof(last) ? n : sizeof(last);
        if (k != last_n || memcmp(p, last, k)) {
            say("%s: <- ae01 power update", l->name);
            hexdump("power", p, k);
            memcpy(last, p, k);
            last_n = k;
        }
        break;
    }
    case 0x5204:
        lane_guidance(p, n);
        break;
    case 0x1d00:
        send_identification(l);
        break;
    case 0x1d02:
        say("%s: identification accepted", l->name);
        l->identified = 1;
        break;
    case 0x1d03: {
        unsigned a = 0;
        say("%s: identification REJECTED", l->name);
        while (a + 4 <= n) {
            const unsigned k = get16(p + a);
            say("%s:   parameter %u", l->name, get16(p + a + 2));
            if (k < 4)
                break;
            a += k;
        }
        if (l->pos_offered) {   /* once more without the car's position; everything else as before */
            g_pos_refused = 1;
            say("%s: identification again without the car's position", l->name);
            send_identification(l);
            break;
        }
        if (!l->basic) {   /* once more without the cluster's messages: CarPlay as before, no cluster phone lists */
            l->basic = 1;
            say("%s: identification again without the recent calls / call control messages", l->name);
            send_identification(l);
            break;
        }
        l->failed = 1;
        break;
    }
    case POS_START: {
        unsigned i;
        l->pos_want = 0;
        for (i = 1; i <= 4; ++i)
            if (prm_find(p, n, i, &len))
                l->pos_want |= 1u << (i - 1);
        say("%s: the iPhone asks for the car's%s%s%s%s", l->name, l->pos_want & 1 ? " position (GGA)" : "", l->pos_want & 2 ? " course (RMC)" : "",
            l->pos_want & 4 ? " satellites (not sent)" : "", l->pos_want & 8 ? " wheel speed (PASCD)" : "");
        l->samples = 0;
        {   /* what was known when it asked before is old */
            const unsigned char* ring = l->pos.ring;
            car_pos_init(&l->pos);
            l->pos.ring = ring;
        }
        break;
    }
    case POS_STOP:
        say("%s: the iPhone wants no car position any more", l->name);
        l->pos_want = 0;
        break;
    case 0xaa00: {
        const unsigned char* cert;
        unsigned cn;
        int r;
        pthread_mutex_lock(&g_chip);
        r = acp_cert(&cert, &cn);
        pthread_mutex_unlock(&g_chip);
        if (r) {
            l->failed = 1;
            break;
        }
        at = prm(out, 0, 0, cert, cn);
        csm_send(l, 0xaa01, out, at);
        break;
    }
    case 0xaa02: {
        int r = -1;
        v = prm_find(p, n, 0, &len);
        if (v) {
            pthread_mutex_lock(&g_chip);
            r = acp_sign(v, len, sig, &sl);
            pthread_mutex_unlock(&g_chip);
        }
        if (r) {
            l->failed = 1;
            break;
        }
        at = prm(out, 0, 0, sig, sl);
        csm_send(l, 0xaa03, out, at);
        break;
    }
    case 0xaa04:
        say("%s: authentication FAILED", l->name);
        l->failed = 1;
        break;
    case 0xaa05:
        say("%s: authentication succeeded", l->name);
        l->authenticated = 1;
        if (!l->started)
            start_control(l);
        break;
    case 0x4300: {
        unsigned l2;
        const unsigned char* a;
        if ((v = prm_find(p, n, 0, &len)) != 0 && (a = prm_find(v, len, 0, &l2)) != 0 && l2)
            say("%s: CarPlay available over USB: %s", l->name, a[0] ? "yes" : "no");
        if ((v = prm_find(p, n, 1, &len)) != 0 && (a = prm_find(v, len, 0, &l2)) != 0 && l2)
            say("%s: CarPlay available over Wi-Fi: %s", l->name, a[0] ? "yes" : "no");
        carplay_start(l);
        break;
    }
    case 0x5702:   /* RequestAccessoryWiFiConfigurationInformation */
        if (!l->cp->wireless || l->wifi_sent >= 5)
            break;
        ++l->wifi_sent;
        wifi_configuration(l);
        break;
    case 0x4e0d:
        v = prm_find(p, n, 0, &len);
        say("%s: wireless CarPlay %savailable", l->name, v && len && v[0] ? "" : "not ");
        break;
    case 0x4e0e:   /* DeviceTransportIdentifierNotification: the Wi-Fi once more, as xcertplay */
        if (!l->cp->wireless || l->wifi_after >= 2)
            break;
        ++l->wifi_after;
        wifi_configuration(l);
        break;
    case 0x5001:
        now_playing(l, p, n);
        break;
    case 0x4155:
        call_state(l, p, n);
        break;
    case 0x4158:
        communications(l, p, n);
        break;
    case 0x4171:
        lists(l, p, n);
        break;
    default:
        break;
    }
}

static void csm_in(struct link* l, const unsigned char* b, unsigned n)
{
    if (n > sizeof(l->csm) - l->csmn)
        l->csmn = 0;
    memcpy(l->csm + l->csmn, b, n);
    l->csmn += n;
    for (;;) {
        unsigned skip = 0, len;
        while (skip + 1 < l->csmn && !(l->csm[skip] == 0x40 && l->csm[skip + 1] == 0x40))
            ++skip;
        if (skip) {
            memmove(l->csm, l->csm + skip, l->csmn - skip);
            l->csmn -= skip;
        }
        if (l->csmn < 6)
            return;
        len = get16(l->csm + 2);
        if (len < 6) {
            memmove(l->csm, l->csm + 1, --l->csmn);
            continue;
        }
        if (l->csmn < len)
            return;
        on_message(l, get16(l->csm + 4), l->csm + 6, len - 6);
        memmove(l->csm, l->csm + len, l->csmn - len);
        l->csmn -= len;
    }
}

/* our SYN: version 1, 4 outstanding, 65535 bytes, retransmission and acknowledgement timeouts, retransmissions,
 * cumulative acknowledgements, then the sessions: control (10, v2), external accessory (11), file transfer (12, v2).
 * Wired and tunnel: no acknowledgements; Bluetooth: 4000 ms, 500 ms, 4, 3 (xcertplay) */
static int send_syn(struct link* l)
{
    static const unsigned char wired[19] = {1, 4, 0xff, 0xff, 0, 0, 0, 0, 0, 0, 10, 0, 2, 11, 2, 1, 12, 1, 2};
    static const unsigned char bt[19] = {1, 4, 0xff, 0xff, 0x0f, 0xa0, 0x01, 0xf4, 4, 3, 10, 0, 2, 11, 2, 1, 12, 1, 2};
    l->syn_sent++;
    l->syn_at = ms_now();
    return link_packet(l, 0x80, l->sent_seq, 0, l->mode == IAP2_BLUETOOTH ? bt : wired, 19);
}

static void link_in(struct link* l)
{
    for (;;) {
        unsigned skip = 0, len, control, seq, session, pn;
        const unsigned char* pl;
        while (skip + 1 < l->inn && !(l->in[skip] == 0xff && l->in[skip + 1] == 0x5a)) {
            if (l->in[skip] == 0xff && skip + 6 <= l->inn && l->in[skip + 1] == 0x55) {
                skip += 6;   /* the iPhone's marker */
                if (!l->marker_seen) {
                    l->marker_seen = 1;
                    say("%s: the iPhone's marker", l->name);
                    if (l->mode == IAP2_BLUETOOTH && !l->syn_sent)
                        send_syn(l);
                }
                continue;
            }
            ++skip;
        }
        if (skip) {
            memmove(l->in, l->in + skip, l->inn - skip);
            l->inn -= skip;
        }
        if (l->inn < 9)
            return;
        if (csum(l->in, 8) != l->in[8]) {
            memmove(l->in, l->in + 1, --l->inn);
            continue;
        }
        len = get16(l->in + 2);
        control = l->in[4];
        seq = l->in[5];
        session = l->in[7];
        if (len < 9) {
            memmove(l->in, l->in + 1, --l->inn);
            continue;
        }
        if (l->inn < len)
            return;
        pl = l->in + 9;
        pn = len > 9 ? len - 10 : 0;
        if (len > 9 && csum(pl, pn) != pl[pn])
            say("%s: packet %u with a bad payload checksum (ignored)", l->name, seq);
        else if (control & 0x10) {
            say("%s: the iPhone reset the link", l->name);
            l->failed = 1;
        } else {
            if (control & 0x80) {
                if (pn >= 10) {
                    l->peer_window = pl[1] ? pl[1] : 1;
                    l->peer_maxlen = get16(pl + 2);
                    l->peer_acks = pl[9];
                    say("%s: the iPhone's link: %u outstanding, %u bytes, retransmission %u ms, acknowledgement %u ms, "
                        "%u cumulative", l->name, pl[1], l->peer_maxlen, get16(pl + 4), get16(pl + 6), pl[9]);
                }
                l->last_rx = seq;
                l->synced = 1;
                link_packet(l, 0x40, l->sent_seq, 0, 0, 0);
            }
            if (control & 0x40) {
                l->acked = l->in[6];
                if (l->queued)
                    flush(l);
            }
            if ((control & 0x40) && !l->normal && l->synced) {
                l->normal = 1;
                say("%s: link up", l->name);
                cp_step(STEP_IDENTIFY, l->mode == IAP2_WIRED ? "CarPlay: the iPhone is checking the car"
                                                             : "CarPlay: identification and authentication");
            }
            if (control == 0x40 && pn) {
                if (seq == ((l->last_rx + 1) & 0xff)) {
                    l->last_rx = seq;
                    if (session == CONTROL)
                        csm_in(l, pl, pn);
                }
                if (l->peer_acks)
                    link_packet(l, 0x40, l->sent_seq, 0, 0, 0);
            }
        }
        memmove(l->in, l->in + len, l->inn - len);
        l->inn -= len;
    }
}

int iap2_run(const struct iap2_io* io, const struct iap2_carplay* cp, int mode)
{
    static const unsigned char marker[6] = {0xff, 0x55, 0x02, 0x00, 0xee, 0x10};
    struct link* l = (struct link*)calloc(1, sizeof(struct link));
    const long long t0 = ms_now();
    int r;
    if (!l)
        return -1;
    l->io = io;
    l->cp = cp;
    l->mode = mode;
    l->name = mode == IAP2_BLUETOOTH ? "iap2-bt" : mode == IAP2_TUNNEL ? "iap2-tunnel" : "iap2";
    /* the tunnel's comes after the screen: not shown (cp_step). Wired: the text of the stage before it again, which
     * also takes the "Trust" question off the page once it was answered */
    cp_step(STEP_LINK, mode == IAP2_WIRED ? "CarPlay: connecting to the iPhone" : "CarPlay: iAP2 link");
    car_pos_init(&l->pos);
    l->sent_seq = l->wire_seq = l->acked = 99;
    l->peer_window = 1;
    l->marker_at = t0;
    if (wire(l, marker, sizeof(marker)) || (mode != IAP2_BLUETOOTH && send_syn(l))) {
        free(l);
        return -1;
    }
    while (!g_stop && !l->failed && !usb_gone()) {
        unsigned char b[16384];
        const int n = io->read(io->ctx, b, sizeof(b), 300);
        const long long now = ms_now();
        if (n < 0) {
            say("%s: the connection ended", l->name);
            break;
        }
        if (n > 0) {
            if ((unsigned)n > sizeof(l->in) - l->inn)
                l->inn = 0;
            memcpy(l->in + l->inn, b, (unsigned)n);
            l->inn += (unsigned)n;
            link_in(l);
        }
        commands(l);
        position(l);
        /* nbt_cluster shows the guidance only while nav.state is younger than 15 s; the iPhone sends nothing while
         * nothing changes (standing at a light), so the file is written again every 5 s (car 2026-11-24: the arrow
         * went on and off) */
        if (g_rg.seq && ms_now() - g_rg.written > 5000)   /* in every state: cphud shows more than the guidance */
            nav_write();
        if (l->lists_at && now >= l->lists_at) {
            l->lists_at = 0;
            if (!l->lists_seen) {
                say("%s: no ListUpdate yet: StartListUpdates again", l->name);
                start_lists(l);
            }
        }
        if (mode == IAP2_BLUETOOTH && !l->marker_seen && now - l->marker_at >= 1000) {
            l->marker_at = now;
            wire(l, marker, sizeof(marker));
        }
        if (!l->synced && l->syn_sent && l->syn_sent < 10 &&
            now - l->syn_at > (mode == IAP2_BLUETOOTH ? 1000 : 5000)) {
            send_syn(l);
            say("%s: SYN again", l->name);
        }
        if (!l->identified && now - t0 > 60000) {
            say("%s: no identification within 60 s", l->name);
            break;
        }
    }
    say("%s: over (identification %s, authentication %s, %d CarPlay start(s))", l->name,
        l->identified ? "accepted" : "not accepted", l->authenticated ? "succeeded" : "not succeeded",
        l->carplay_sent);
    if (mode != IAP2_BLUETOOTH) {
        flag_clear("/fs/ram3/nbt-aa-media");
        unlink(NAV_STATE);
        flag_clear("/fs/ram3/nbt-cp-nowplaying");
        flag_clear("/fs/ram3/nbt-cp-signal");
        flag_clear("/fs/ram3/nbt-cp-call");
        flag_clear("/fs/ram3/nbt-cp-recents");
        flag_clear("/fs/ram3/nbt-cp-favourites");
        memset(&g_rec, 0, sizeof(g_rec));
        memset(&g_fav, 0, sizeof(g_fav));
        g_np.written[0] = 0;
    }
    r = l->authenticated ? 0 : -1;
    if (l->pos.ring)
        munmap((void*)l->pos.ring, l->pos.ring_size);
    while (l->queued)
        free(l->queue[--l->queued]);
    free(l);
    return r;
}
