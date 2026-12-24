/* fakeusb.c - a pretend libusbdi.so.2 with one iPhone (CarPlay already switched on), for qnx-emu. It prints what the
   program hands over, so that the published nbt_carplay and ours can be compared call by call. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/usbdi.h>
static void L(const char *f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b - 1, f, a); va_end(a); printf("FAKE %s\n", b); }   /* one call: lines of several threads stay whole */
struct usbd_device { unsigned cfg, ifc; };
struct usbd_pipe { unsigned ep; struct usbd_urb *urb; void (*cb)(struct usbd_urb *, struct usbd_pipe *, void *); void *arg; };
struct usbd_urb { unsigned flags, len, st, act, req, val, idx; unsigned char *buf; };
struct usbd_desc_node { unsigned cfg, ifc, alt; };
static usbd_funcs_t fn; static usbd_device_ident_t want; static struct usbd_desc_node nd;
static const unsigned char dev[18] = {18, 1, 0, 2, 0, 0, 0, 64, 0xac, 5, 0xa8, 0x12, 1, 0x20, 1, 2, 3, 5}, con[9] = {9, 2, 100, 0, 4, 5, 0, 0xc0, 250};
static const unsigned char ifs[4][9] = {{9, 4, 0, 0, 3, 6, 1, 1, 0}, {9, 4, 1, 0, 2, 0xff, 0xfe, 2, 0}, {9, 4, 2, 0, 1, 2, 0x0d, 0, 0}, {9, 4, 3, 0, 0, 0x0a, 0, 1, 0}};
static const unsigned char eps[5][7] = {{7, 5, 0x04, 2, 0, 2, 0}, {7, 5, 0x85, 2, 0, 2, 0}, {7, 5, 0x86, 3, 64, 0, 10}, {7, 5, 0x05, 2, 0, 2, 0}, {7, 5, 0x87, 2, 0, 2, 0}};
static const unsigned char eth[13] = {13, 0x24, 0x0f, 9, 0, 0, 0, 0, 0xea, 5, 0, 0, 0};
static void hex(const char *t, const unsigned char *b, unsigned n) { char s[200]; unsigned i; for (i = 0; i < n && i < 64; ++i) sprintf(s + 2 * i, "%02x", b[i]); L("%s %u: %s", t, n, s); }
static void *plug(void *c) { unsigned i; usleep(200000); for (i = 0; i < 4; ++i) { usbd_device_instance_t d; memset(&d, 0, sizeof d); d.path = 1; d.devno = 7; d.generation = 3; d.ident.vendor = 0x5ac; d.ident.device = 0x12a8; d.config = 5; d.iface = i; fn.insertion((struct usbd_connection *)c, &d); } return 0; }
int usbd_connect(usbd_connect_parm_t *p, struct usbd_connection **c) { pthread_t t; fn = *p->funcs; want = *p->ident;
    L("connect path=%s vusb=%04x vusbd=%04x wait=%u n=%u ident=%x/%x/%x/%x/%x rest=%x%x%x%x%x%x%x%x", p->path ? p->path : "-", p->vusb, p->vusbd, p->connect_wait, fn.nentries, want.vendor, want.device, want.dclass, want.subclass, want.protocol, p->zero1_[0], p->zero1_[1], p->zero1_[2], p->zero1_[3], p->zero2_, p->zero3_[0], p->zero3_[1], p->zero3_[2]);
    *c = (struct usbd_connection *)&fn; pthread_create(&t, 0, plug, *c); return 0; }
int usbd_disconnect(struct usbd_connection *c) { L("disconnect"); return 0; }
int usbd_attach(struct usbd_connection *c, usbd_device_instance_t *i, size_t n, struct usbd_device **d) { L("attach path=%u dev=%u gen=%u %04x:%04x cfg=%u ifc=%u alt=%u extra=%u", i->path, i->devno, i->generation, i->ident.vendor, i->ident.device, i->config, i->iface, i->alternate, (unsigned)n); *d = (struct usbd_device *)calloc(1, sizeof **d); (*d)->ifc = i->iface; return 0; }
int usbd_detach(struct usbd_device *d) { L("detach %u", d->ifc); return 0; }
usbd_descriptors_t *usbd_parse_descriptors(struct usbd_device *d, struct usbd_desc_node *n, _Uint8t t, int k, struct usbd_desc_node **o) {
    L("parse node=%d/%d type=%02x index=%d", n ? (int)n->ifc : -1, n ? (int)n->alt : -1, t, k); *o = &nd;
    if (t == 1) return (usbd_descriptors_t *)dev;
    if (t == 0x24) return k ? 0 : (usbd_descriptors_t *)eth;
    if (t == 5 && n) { if (n->ifc == 1) return k < 2 ? (usbd_descriptors_t *)eps[k] : 0; if (n->ifc == 2) return k ? 0 : (usbd_descriptors_t *)eps[2]; if (n->ifc == 3 && n->alt == 1) return k < 2 ? (usbd_descriptors_t *)eps[3 + k] : 0; }
    return 0; }
usbd_configuration_descriptor_t *usbd_configuration_descriptor(struct usbd_device *d, _Uint8t c, struct usbd_desc_node **o) { *o = &nd; return c == 5 ? (usbd_configuration_descriptor_t *)con : 0; }
usbd_interface_descriptor_t *usbd_interface_descriptor(struct usbd_device *d, _Uint8t c, _Uint8t i, _Uint8t a, struct usbd_desc_node **o) { static struct usbd_desc_node n[8]; if (i > 3) return 0; L("interface cfg=%u ifc=%u alt=%u", c, i, a); n[i * 2 + (a & 1)].cfg = c; n[i * 2 + (a & 1)].ifc = i; n[i * 2 + (a & 1)].alt = a; *o = &n[i * 2 + (a & 1)]; return (usbd_interface_descriptor_t *)ifs[i]; }
char *usbd_string(struct usbd_device *d, _Uint8t i, int l) { L("string %u lang=%d", i, l); return (char *)"020304050607"; }
int usbd_select_config(struct usbd_device *d, _Uint8t c) { L("select_config %u", c); return 0; }
int usbd_select_interface(struct usbd_device *d, _Uint8t i, _Uint8t a) { L("select_interface %u alt %u", i, a); return 0; }
int usbd_open_pipe(struct usbd_device *d, usbd_descriptors_t *e, struct usbd_pipe **p) { *p = (struct usbd_pipe *)calloc(1, sizeof **p); (*p)->ep = e->device.bDescriptorType == 5 ? e->endpoint.bEndpointAddress : 0; L("open_pipe ep=%02x", (*p)->ep); return 0; }
int usbd_close_pipe(struct usbd_pipe *p) { L("close_pipe %02x", p->ep); return 0; }
int usbd_abort_pipe(struct usbd_pipe *p) { struct usbd_urb *u = p->urb; L("abort_pipe %02x", p->ep); if (u) { p->urb = 0; u->st = 0x08000000; u->act = 0; if (p->cb) p->cb(u, p, p->arg); } return 0; }
void *usbd_alloc(size_t n) { return calloc(1, n); }
void usbd_free(void *p) { free(p); }
struct usbd_urb *usbd_alloc_urb(struct usbd_urb *l) { return (struct usbd_urb *)calloc(1, sizeof(struct usbd_urb)); }
struct usbd_urb *usbd_free_urb(struct usbd_urb *u) { free(u); return 0; }
int usbd_setup_bulk(struct usbd_urb *u, _Uint32t f, void *b, _Uint32t n) { u->flags = f; u->buf = (unsigned char *)b; u->len = n; return 0; }
int usbd_setup_interrupt(struct usbd_urb *u, _Uint32t f, void *b, _Uint32t n) { return usbd_setup_bulk(u, f, b, n); }
int usbd_setup_vendor(struct usbd_urb *u, _Uint32t f, _Uint16t r, _Uint16t t, _Uint16t v, _Uint16t i, void *b, _Uint32t n) { L("vendor flags=%x request=%02x type=%02x value=%u index=%u length=%u", f, r, t, v, i, n); u->req = r; return usbd_setup_bulk(u, f, b, n); }
int usbd_io(struct usbd_urb *u, struct usbd_pipe *p, void (*cb)(struct usbd_urb *, struct usbd_pipe *, void *), void *a, _Uint32t to) {
    L("io ep=%02x flags=%x length=%u timeout=%u callback=%d", p->ep, u->flags, u->len, to, cb != 0);
    if (p->ep == 0) { u->st = 0x01000000; u->act = u->len; if (u->req == 0x80) { static const unsigned char n[28] = {28, 0, 3, 0, 0, 0, 1, 0, 4, 0, 0, 0, 4, 0, 0, 0, 0, 0, 1, 0, 4, 0, 0, 0, 4, 0, 16, 0}; memcpy(u->buf, n, 28); } if (cb) cb(u, p, a); return 0; }
    if (u->flags & 2) { hex("out", u->buf, u->len); u->st = 0x01000000; u->act = u->len; cb(u, p, a); return 0; }
    p->urb = u; p->cb = cb; p->arg = a; return 0; }
int usbd_urb_status(struct usbd_urb *u, _Uint32t *s, _Uint32t *n) { *s = u->st; *n = u->act; return 0; }