#ifndef USB_UAC_DISPATCH_H
#define USB_UAC_DISPATCH_H
#include <stdbool.h>
#include <stdint.h>
typedef enum {
    USB_UAC_PERSONA_NONE = 0,
    USB_UAC_PERSONA_DS4,
    USB_UAC_PERSONA_DS5,
    USB_UAC_PERSONA_DS5_EDGE
} usb_uac_persona_t;

typedef struct {
    void (*open)(uint8_t, uint8_t);
    void (*close)(uint8_t, uint8_t);
    void (*set_volume)(uint8_t, uint8_t, uint8_t, int);
    void (*set_mute)(uint8_t, uint8_t, uint8_t, bool);
    int (*get_volume)(uint8_t, uint8_t, uint8_t);
    bool (*get_mute)(uint8_t, uint8_t, uint8_t);
    uint32_t (*get_sampling_freq)(uint8_t, uint8_t);
    void (*quiesce)(void);
    bool (*is_quiesced)(void);
} usb_uac_backend_ops_t;

bool usb_uac_register_backend(usb_uac_persona_t persona, const usb_uac_backend_ops_t *ops);
bool usb_uac_select_backend(usb_uac_persona_t persona);
bool usb_uac_begin_quiesce(void);
bool usb_uac_is_quiesced(void);
usb_uac_persona_t usb_uac_active_backend(void);
void usb_uac_dispatch_open(uint8_t busid, uint8_t intf);
void usb_uac_dispatch_close(uint8_t busid, uint8_t intf);
void usb_uac_dispatch_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, int volume_db);
void usb_uac_dispatch_set_mute(uint8_t busid, uint8_t ep, uint8_t ch, bool mute);
int usb_uac_dispatch_get_volume(uint8_t busid, uint8_t ep, uint8_t ch);
bool usb_uac_dispatch_get_mute(uint8_t busid, uint8_t ep, uint8_t ch);
uint32_t usb_uac_dispatch_get_sampling_freq(uint8_t busid, uint8_t ep);
#endif
