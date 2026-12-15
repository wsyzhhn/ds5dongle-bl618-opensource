#include <assert.h>
#include <stdio.h>
#include "usb_uac_dispatch.h"

static int a_open, b_open, a_vol, b_vol;
static void ao(uint8_t x, uint8_t y) { (void)x; (void)y; a_open++; }
static void bo(uint8_t x, uint8_t y) { (void)x; (void)y; b_open++; }
static void av(uint8_t x, uint8_t y, uint8_t z, int v)
{ (void)x; (void)y; (void)z; a_vol = v; }
static void bv(uint8_t x, uint8_t y, uint8_t z, int v)
{ (void)x; (void)y; (void)z; b_vol = v; }
static uint32_t ar(uint8_t x, uint8_t y) { (void)x; (void)y; return 32000; }
static uint32_t br(uint8_t x, uint8_t y) { (void)x; (void)y; return 48000; }

int main(void)
{
    const usb_uac_backend_ops_t a = {
        .open = ao, .set_volume = av, .get_sampling_freq = ar
    };
    const usb_uac_backend_ops_t b = {
        .open = bo, .set_volume = bv, .get_sampling_freq = br
    };

    assert(usb_uac_active_backend() == USB_UAC_PERSONA_NONE);
    usb_uac_dispatch_open(0, 1);
    assert(a_open == 0 && b_open == 0);
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_DS4));
    assert(usb_uac_register_backend(USB_UAC_PERSONA_DS4, &a));
    assert(usb_uac_register_backend(USB_UAC_PERSONA_DS5, &b));
    assert(!usb_uac_register_backend(USB_UAC_PERSONA_NONE, &a));

    assert(usb_uac_select_backend(USB_UAC_PERSONA_DS4));
    usb_uac_dispatch_open(0, 1);
    usb_uac_dispatch_set_volume(0, 1, 0, -10);
    assert(a_open == 1 && b_open == 0 && a_vol == -10);
    assert(usb_uac_dispatch_get_sampling_freq(0, 1) == 32000);

    /* Direct persona handoff and replacement of the live backend are unsafe. */
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_DS5));
    assert(!usb_uac_register_backend(USB_UAC_PERSONA_DS4, &b));
    assert(usb_uac_active_backend() == USB_UAC_PERSONA_DS4);
    usb_uac_dispatch_open(0, 1);
    assert(a_open == 2 && b_open == 0);

    /* The lifecycle owner must first stop callbacks at the backend boundary. */
    assert(usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    usb_uac_dispatch_open(0, 1);
    assert(a_open == 2 && usb_uac_dispatch_get_sampling_freq(0, 1) == 0);

    assert(usb_uac_select_backend(USB_UAC_PERSONA_DS5));
    usb_uac_dispatch_open(0, 1);
    usb_uac_dispatch_set_volume(0, 1, 0, -5);
    assert(a_open == 2 && b_open == 1 && b_vol == -5);
    assert(usb_uac_dispatch_get_sampling_freq(0, 1) == 48000);

    assert(usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    usb_uac_dispatch_open(0, 1);
    assert(b_open == 1 && usb_uac_dispatch_get_sampling_freq(0, 1) == 0);

    puts("USB UAC persona dispatch tests: OK");
    return 0;
}
