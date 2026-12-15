#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#define CONFIG_USB_HS 1
#include "ds4_hid_desc.h"
#include "ds4_usb_audio_desc.h"

static uint32_t fnv1a(const uint8_t *data, uint32_t len)
{
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

static bool endpoint_present(uint8_t address, uint16_t max_packet)
{
    for (uint32_t i = 0; i + 6 < DS4_AUDIO_DESC_SIZE; i++) {
        if (audio_desc[i] == 0x09 && audio_desc[i + 1] == 0x05 &&
            audio_desc[i + 2] == address &&
            audio_desc[i + 4] == (uint8_t)(max_packet & 0xff) &&
            audio_desc[i + 5] == (uint8_t)(max_packet >> 8)) {
            return true;
        }
    }
    return false;
}

int main(void)
{
    assert(sizeof(hid_report_desc_ds4) == 507);
    assert(fnv1a(hid_report_desc_ds4, sizeof(hid_report_desc_ds4)) ==
           0x9ffbef86u);
    assert(hid_report_desc_ds4[6] == 0x85);
    assert(hid_report_desc_ds4[7] == 0x01);

    assert(sizeof(audio_desc) == DS4_AUDIO_DESC_SIZE);
    assert(DS4_AUDIO_DESC_SIZE == 184);
    assert(DS4_AUDIO_EP_OUT == 0x01);
    assert(DS4_AUDIO_EP_IN == 0x82);
    assert(DS4_AUDIO_OUT_MPS == 132);
    assert(DS4_AUDIO_IN_MPS == 34);
    assert(endpoint_present(DS4_AUDIO_EP_OUT, DS4_AUDIO_OUT_MPS));
    assert(endpoint_present(DS4_AUDIO_EP_IN, DS4_AUDIO_IN_MPS));

    puts("DS4 USB descriptor tests: OK");
    return 0;
}
