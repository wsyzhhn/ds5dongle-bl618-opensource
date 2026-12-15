#include <assert.h>
#include <stdio.h>
#include "usb_uac_dispatch.h"

static int a_open, b_open, a_vol, b_vol;
static bool a_quiesced, b_quiesced;
static bool a_mute = true, b_mute = false;
static void ao(uint8_t x, uint8_t y) { (void)x; (void)y; a_open++; }
static void bo(uint8_t x, uint8_t y) { (void)x; (void)y; b_open++; }
static void av(uint8_t x, uint8_t y, uint8_t z, int v)
{ (void)x; (void)y; (void)z; a_vol = v; }
static void bv(uint8_t x, uint8_t y, uint8_t z, int v)
{ (void)x; (void)y; (void)z; b_vol = v; }
static int ag(uint8_t x, uint8_t y, uint8_t z)
{ (void)x; (void)y; (void)z; return -17; }
static int bg(uint8_t x, uint8_t y, uint8_t z)
{ (void)x; (void)y; (void)z; return -23; }
static bool am(uint8_t x, uint8_t y, uint8_t z)
{ (void)x; (void)y; (void)z; return a_mute; }
static bool bm(uint8_t x, uint8_t y, uint8_t z)
{ (void)x; (void)y; (void)z; return b_mute; }
static uint32_t ar(uint8_t x, uint8_t y) { (void)x; (void)y; return 32000; }
static uint32_t br(uint8_t x, uint8_t y) { (void)x; (void)y; return 48000; }
static void aq(void) { a_quiesced = false; }
static void bq(void) { b_quiesced = false; }
static bool aiq(void) { return a_quiesced; }
static bool biq(void) { return b_quiesced; }

int main(void)
{
    const usb_uac_backend_ops_t a = {
        .open = ao, .set_volume = av, .get_sampling_freq = ar,
        .get_volume = ag, .get_mute = am,
        .quiesce = aq, .is_quiesced = aiq
    };
    const usb_uac_backend_ops_t b = {
        .open = bo, .set_volume = bv, .get_sampling_freq = br,
        .get_volume = bg, .get_mute = bm,
        .quiesce = bq, .is_quiesced = biq
    };

    assert(usb_uac_active_backend() == USB_UAC_PERSONA_NONE);
    usb_uac_dispatch_open(0, 1);
    assert(a_open == 0 && b_open == 0);
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_DS4));
    const usb_uac_backend_ops_t incomplete = {
        .open = ao
    };

    assert(!usb_uac_register_backend(USB_UAC_PERSONA_DS4, &incomplete));
    assert(usb_uac_register_backend(USB_UAC_PERSONA_DS4, &a));
    assert(usb_uac_register_backend(USB_UAC_PERSONA_DS5, &b));

    assert(usb_uac_select_backend(USB_UAC_PERSONA_DS4));
    usb_uac_dispatch_open(0, 1);
    usb_uac_dispatch_set_volume(0, 1, 0, -10);
    assert(a_open == 1 && b_open == 0 && a_vol == -10);
    assert(usb_uac_dispatch_get_sampling_freq(0, 1) == 32000);
    assert(usb_uac_dispatch_get_volume(0, 1, 0) == -17);
    assert(usb_uac_dispatch_get_mute(0, 1, 0));

    assert(!usb_uac_select_backend(USB_UAC_PERSONA_DS5));
    assert(!usb_uac_register_backend(USB_UAC_PERSONA_DS4, &b));
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    assert(usb_uac_begin_quiesce());
    assert(!usb_uac_is_quiesced());
    usb_uac_dispatch_open(0, 1); /* late host open is blocked after quiesce */
    assert(a_open == 1);
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    a_quiesced = true;
    assert(usb_uac_is_quiesced());
    assert(usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    usb_uac_dispatch_open(0, 1);
    assert(a_open == 1 && usb_uac_dispatch_get_sampling_freq(0, 1) == 0);
    assert(usb_uac_dispatch_get_volume(0, 1, 0) == 0);
    assert(!usb_uac_dispatch_get_mute(0, 1, 0));

    assert(usb_uac_select_backend(USB_UAC_PERSONA_DS5));
    usb_uac_dispatch_open(0, 1);
    usb_uac_dispatch_set_volume(0, 1, 0, -5);
    assert(a_open == 1 && b_open == 1 && b_vol == -5);
    assert(usb_uac_dispatch_get_sampling_freq(0, 1) == 48000);
    assert(usb_uac_dispatch_get_volume(0, 1, 0) == -23);
    assert(!usb_uac_dispatch_get_mute(0, 1, 0));
    assert(usb_uac_begin_quiesce());
    assert(!usb_uac_is_quiesced());
    assert(!usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    b_quiesced = true;
    assert(usb_uac_is_quiesced());
    assert(usb_uac_select_backend(USB_UAC_PERSONA_NONE));
    usb_uac_dispatch_open(0, 1);
    assert(b_open == 1 && usb_uac_dispatch_get_sampling_freq(0, 1) == 0);

    puts("USB UAC persona dispatch tests: OK");
    return 0;
}
