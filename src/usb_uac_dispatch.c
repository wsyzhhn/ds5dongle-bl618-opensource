#include "usb_uac_dispatch.h"

#define BACKEND_COUNT 4

static usb_uac_backend_ops_t backends[BACKEND_COUNT];
static bool registered[BACKEND_COUNT];
static volatile usb_uac_persona_t active = USB_UAC_PERSONA_NONE;
static bool quiesce_started;

static bool valid(usb_uac_persona_t persona)
{
    return persona > USB_UAC_PERSONA_NONE && persona < BACKEND_COUNT;
}

bool usb_uac_register_backend(usb_uac_persona_t persona,
                              const usb_uac_backend_ops_t *ops)
{
    if (!valid(persona) || !ops || active == persona ||
        !ops->quiesce || !ops->is_quiesced)
        return false;
    backends[persona] = *ops;
    registered[persona] = true;
    return true;
}

bool usb_uac_begin_quiesce(void)
{
    if (active == USB_UAC_PERSONA_NONE)
        return true;
    if (quiesce_started)
        return true;
    if (!backends[active].quiesce || !backends[active].is_quiesced)
        return false;

    quiesce_started = true;
    backends[active].quiesce();
    return true;
}

bool usb_uac_is_quiesced(void)
{
    if (active == USB_UAC_PERSONA_NONE)
        return true;
    if (!quiesce_started || !backends[active].is_quiesced)
        return false;
    return backends[active].is_quiesced();
}

bool usb_uac_select_backend(usb_uac_persona_t persona)
{
    if (persona == active)
        return true;

    if (persona == USB_UAC_PERSONA_NONE) {
        if (active != USB_UAC_PERSONA_NONE && !usb_uac_is_quiesced())
            return false;
        active = USB_UAC_PERSONA_NONE;
        quiesce_started = false;
        return true;
    }

    if (active != USB_UAC_PERSONA_NONE || !valid(persona) ||
        !registered[persona])
        return false;
    active = persona;
    quiesce_started = false;
    return true;
}

usb_uac_persona_t usb_uac_active_backend(void)
{
    return active;
}

void usb_uac_dispatch_open(uint8_t busid, uint8_t intf)
{
    /* Once teardown starts, a late SET_INTERFACE/open callback must not
     * restart a stream while the lifecycle owner is waiting for detach. */
    if (!quiesce_started && active != USB_UAC_PERSONA_NONE &&
        backends[active].open)
        backends[active].open(busid, intf);
}

void usb_uac_dispatch_close(uint8_t busid, uint8_t intf)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].close)
        backends[active].close(busid, intf);
}

void usb_uac_dispatch_set_volume(uint8_t busid, uint8_t ep,
                                 uint8_t ch, int volume_db)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].set_volume)
        backends[active].set_volume(busid, ep, ch, volume_db);
}

void usb_uac_dispatch_set_mute(uint8_t busid, uint8_t ep,
                               uint8_t ch, bool mute)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].set_mute)
        backends[active].set_mute(busid, ep, ch, mute);
}

int usb_uac_dispatch_get_volume(uint8_t busid, uint8_t ep, uint8_t ch)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].get_volume)
        return backends[active].get_volume(busid, ep, ch);
    return 0;
}

bool usb_uac_dispatch_get_mute(uint8_t busid, uint8_t ep, uint8_t ch)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].get_mute)
        return backends[active].get_mute(busid, ep, ch);
    return false;
}

uint32_t usb_uac_dispatch_get_sampling_freq(uint8_t busid, uint8_t ep)
{
    if (active != USB_UAC_PERSONA_NONE &&
        backends[active].get_sampling_freq)
        return backends[active].get_sampling_freq(busid, ep);
    return 0;
}
