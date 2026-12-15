#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ds4_usb_descriptor.h"
#include "ds4_usb_audio_desc.h"
#include "ds4_hid_desc.h"

#define CONFIG_SIZE (9u + DS4_AUDIO_DESC_SIZE + 9u + 9u + 7u)

int main(void)
{
    uint8_t config[CONFIG_SIZE];
    memset(config, 0xa5, sizeof(config));

    assert(ds4_usb_build_config_descriptor(NULL, sizeof(config), 1) == 0);
    assert(ds4_usb_build_config_descriptor(config, sizeof(config) - 1, 1) == 0);
    assert(ds4_usb_build_config_descriptor(config, sizeof(config), 0) == 0);

    size_t len = ds4_usb_build_config_descriptor(config, sizeof(config), 4);
    assert(len == CONFIG_SIZE);
    assert(config[0] == 9 && config[1] == 0x02);
    assert((uint16_t)(config[2] | ((uint16_t)config[3] << 8)) == len);
    assert(config[4] == 4);
    assert(memcmp(config + 9, audio_desc, DS4_AUDIO_DESC_SIZE) == 0);

    size_t gp = 9 + DS4_AUDIO_DESC_SIZE;
    assert(config[gp] == 9 && config[gp + 1] == 0x04);
    assert(config[gp + 2] == 3); /* gamepad interface 3 */
    assert(config[gp + 5] == 0x03); /* HID */
    assert(config[gp + 9] == 9 && config[gp + 10] == 0x21);
    assert(config[gp + 16] == (DS4_HID_REPORT_DESC_SIZE & 0xff));
    assert(config[gp + 17] == (DS4_HID_REPORT_DESC_SIZE >> 8));
    assert(config[gp + 18] == 7 && config[gp + 19] == 0x05);
    assert(config[gp + 20] == 0x84 && config[gp + 21] == 0x03);
    assert(config[gp + 22] == 64 && config[gp + 23] == 0);
    assert(config[gp + 24] == 4);

    puts("DS4 USB configuration builder tests: OK");
    return 0;
}
