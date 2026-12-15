#include "usb_uac_dispatch.h"

#define BACKEND_COUNT 4

static usb_uac_backend_ops_t backends[BACKEND_COUNT];
static bool registered[BACKEND_COUNT];
static usb_uac_persona_t active = USB_UAC_PERSONA_NONE;

static bool valid(usb_uac_persona_t persona)
{
    return persona > USB_UAC_PERSONA_NONE && persona < BACKEND_COUNT;
}

bool usb_uac_register_backend(usb_uac_persona_t persona,
                              const usb_uac_backend_ops_t *ops)
{
    if (!valid(persona) || !ops || active == persona)
        return false;

    backends[persona] = *ops;
    registered[persona] = true;
    return true;
}

bool usb_uac_select_backend(usb_uac_persona_t persona)
{
    if (persona == active)
        return true;

    /* A live backend must be explicitly deselected before another persona
     * can become active. The USB lifecycle owner must quiesce the old audio
     * engine, drain its transfers, and select NONE before selecting a new
     * backend. This prevents an accidental DS4<->DS5 callback handoff while
     * the old persona still owns endpoints or DMA buffers. */
    if (persona == USB_UAC_PERSONA_NONE) {
        active = USB_UAC_PERSONA_NONE;
        return true;
    }

    if (active != USB_UAC_PERSONA_NONE)
        return false;

    if (!valid(persona) || !registered[persona])
        return false;

    active = persona;
    return true;
}

usb_uac_persona_t usb_uac_active_backend(void)
{
    return active;
}

void usb_uac_dispatch_open(uint8_t busid, uint8_t intf)
{
    if (active != USB_UAC_PERSONA_NONE && backends[active].open)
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

uint32_t usb_uac_dispatch_get_sampling_freq(uint8_t busid, uint8_t ep)
{
    if (active != USB_UAC_PERSONA_NONE &&
        backends[active].get_sampling_freq)
        return backends[active].get_sampling_freq(busid, ep);

    return 0;
}
