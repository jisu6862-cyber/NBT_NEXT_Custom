/* sys/usbdi.h - written for this environment, not from the SDP */
#ifndef QNXINC_SYS_USBDI_H
#define QNXINC_SYS_USBDI_H
#include "qnx_libc.h"
/* The USB client library libusbdi.so.2, as the published valinet programs call it. Offsets and values were read from
   nbt_carplay (connect_stack, inserted, removed, open_bulk, usb_xfer) and oneplus_native (request) next to their
   sources, 2026-12-15. Descriptors are those of the USB specification. */
typedef unsigned char _Uint8t; typedef unsigned short _Uint16t; typedef unsigned int _Uint32t;
#define USB_VERSION 0x0110
#define USBD_VERSION 0x0101
#define USBD_CONNECT_WILDCARD 0xffffffffu
#define _USBDI_NFUNCS 3
#define USBD_TIME_INFINITY 0xffffffffu
#define URB_DIR_IN 1u
#define URB_DIR_OUT 2u
#define URB_DIR_NONE 3u
#define URB_SHORT_XFER_OK 4u
#define USBD_URB_STATUS_MASK 0xff000000u
#define USBD_STATUS_CMP 0x01000000u
#define USB_DIRECTION_HOST 0x80
#define USB_DIRECTION_DEVICE 0x00
#define USB_TYPE_VENDOR 0x40
#define USB_RECIPIENT_DEVICE 0x00
#define USB_DESC_DEVICE 1
#define USB_DESC_CONFIGURATION 2
#define USB_DESC_STRING 3
#define USB_DESC_INTERFACE 4
#define USB_DESC_ENDPOINT 5
#define USB_ATTRIB_BULK 2
#define USB_ENDPOINT_IN 0x80
typedef struct usbd_device_ident { _Uint32t vendor, device, dclass, subclass, protocol; } usbd_device_ident_t;
typedef struct usbd_device_instance {
    _Uint8t path, devno; _Uint16t generation; usbd_device_ident_t ident; _Uint32t config, iface, alternate;
} usbd_device_instance_t;                                                              /* 36 bytes */
struct usbd_connection; struct usbd_device; struct usbd_pipe; struct usbd_urb; struct usbd_desc_node;
typedef struct usbd_funcs {
    _Uint32t nentries;
    void (*insertion)(struct usbd_connection *, usbd_device_instance_t *);
    void (*removal)(struct usbd_connection *, usbd_device_instance_t *);
    void (*event)(struct usbd_connection *, usbd_device_instance_t *, _Uint16t);
} usbd_funcs_t;
typedef struct usbd_connect_parm {
    const char *path; _Uint16t vusb, vusbd; _Uint32t zero1_[4];
    usbd_device_ident_t *ident; usbd_funcs_t *funcs; _Uint16t connect_wait; _Uint16t zero2_; _Uint32t zero3_[3];
} usbd_connect_parm_t;                                                                 /* 48 bytes */
#pragma pack(push, 1)
typedef struct { _Uint8t bLength, bDescriptorType; _Uint16t bcdUSB; _Uint8t bDeviceClass, bDeviceSubClass, bDeviceProtocol,
    bMaxPacketSize0; _Uint16t idVendor, idProduct, bcdDevice; _Uint8t iManufacturer, iProduct, iSerialNumber,
    bNumConfigurations; } usbd_device_descriptor_t;
typedef struct { _Uint8t bLength, bDescriptorType; _Uint16t wTotalLength; _Uint8t bNumInterfaces, bConfigurationValue,
    iConfiguration, bmAttributes, MaxPower; } usbd_configuration_descriptor_t;
typedef struct { _Uint8t bLength, bDescriptorType, bInterfaceNumber, bAlternateSetting, bNumEndpoints, bInterfaceClass,
    bInterfaceSubClass, bInterfaceProtocol, iInterface; } usbd_interface_descriptor_t;
typedef struct { _Uint8t bLength, bDescriptorType, bEndpointAddress, bmAttributes; _Uint16t wMaxPacketSize;
    _Uint8t bInterval; } usbd_endpoint_descriptor_t;
#pragma pack(pop)
typedef union usbd_descriptors { usbd_device_descriptor_t device; usbd_configuration_descriptor_t configuration;
    usbd_interface_descriptor_t interface; usbd_endpoint_descriptor_t endpoint; } usbd_descriptors_t;
#ifdef __cplusplus
extern "C" {
#endif
int usbd_connect(usbd_connect_parm_t *, struct usbd_connection **);
int usbd_disconnect(struct usbd_connection *);
int usbd_attach(struct usbd_connection *, usbd_device_instance_t *, size_t, struct usbd_device **);
int usbd_detach(struct usbd_device *);
usbd_descriptors_t *usbd_parse_descriptors(struct usbd_device *, struct usbd_desc_node *, _Uint8t, int, struct usbd_desc_node **);
usbd_device_descriptor_t *usbd_device_descriptor(struct usbd_device *, struct usbd_desc_node **);
usbd_configuration_descriptor_t *usbd_configuration_descriptor(struct usbd_device *, _Uint8t, struct usbd_desc_node **);
usbd_interface_descriptor_t *usbd_interface_descriptor(struct usbd_device *, _Uint8t, _Uint8t, _Uint8t, struct usbd_desc_node **);
char *usbd_string(struct usbd_device *, _Uint8t, int);
int usbd_select_config(struct usbd_device *, _Uint8t);
int usbd_select_interface(struct usbd_device *, _Uint8t, _Uint8t);
int usbd_open_pipe(struct usbd_device *, usbd_descriptors_t *, struct usbd_pipe **);
int usbd_close_pipe(struct usbd_pipe *);
int usbd_abort_pipe(struct usbd_pipe *);
void *usbd_alloc(size_t); void usbd_free(void *);
struct usbd_urb *usbd_alloc_urb(struct usbd_urb *); struct usbd_urb *usbd_free_urb(struct usbd_urb *);
int usbd_setup_bulk(struct usbd_urb *, _Uint32t, void *, _Uint32t);
int usbd_setup_interrupt(struct usbd_urb *, _Uint32t, void *, _Uint32t);
int usbd_setup_vendor(struct usbd_urb *, _Uint32t, _Uint16t, _Uint16t, _Uint16t, _Uint16t, void *, _Uint32t);
int usbd_io(struct usbd_urb *, struct usbd_pipe *, void (*)(struct usbd_urb *, struct usbd_pipe *, void *), void *, _Uint32t);
int usbd_urb_status(struct usbd_urb *, _Uint32t *, _Uint32t *);
#ifdef __cplusplus
}
#endif
typedef char usbdi_instance_is_36[sizeof(usbd_device_instance_t) == 36 ? 1 : -1];
typedef char usbdi_parm_is_48[sizeof(usbd_connect_parm_t) == 48 ? 1 : -1];
#endif
