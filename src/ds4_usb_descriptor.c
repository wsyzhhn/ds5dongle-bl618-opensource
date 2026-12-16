#include "ds4_usb_descriptor.h"

#include <string.h>

#include "ds4_hid_desc.h"
#include "ds4_usb_audio_desc.h"

#define DS4_CONFIG_HEADER_SIZE 9u
#define DS4_GAMEPAD_INTF_SIZE  9u
#define DS4_HID_DESC_SIZE      9u
#define DS4_GAMEPAD_EP_SIZE    7u
#define DS4_CONFIG_SIZE (DS4_CONFIG_HEADER_SIZE + DS4_AUDIO_DESC_SIZE + \
                         DS4_GAMEPAD_INTF_SIZE + DS4_HID_DESC_SIZE + \
                         DS4_GAMEPAD_EP_SIZE)

size_t ds4_usb_build_config_descriptor(uint8_t *dst, size_t capacity,
                                       uint8_t gamepad_interval)
{
    if (!dst || gamepad_interval == 0 || capacity < DS4_CONFIG_SIZE)
        return 0;

    memset(dst, 0, DS4_CONFIG_SIZE);

    /* Configuration: 4 interfaces, self-powered, remote-wakeup capable. */
    dst[0] = 9;
    dst[1] = 0x02;
    dst[2] = (uint8_t)(DS4_CONFIG_SIZE & 0xff);
    dst[3] = (uint8_t)(DS4_CONFIG_SIZE >> 8);
    dst[4] = 4;
    dst[5] = 1;
    dst[6] = 0;
    dst[7] = 0xe0;
    dst[8] = 250;

    size_t offset = DS4_CONFIG_HEADER_SIZE;
    memcpy(dst + offset, audio_desc, DS4_AUDIO_DESC_SIZE);
    offset += DS4_AUDIO_DESC_SIZE;

    /* DS4 v2 gamepad interface is interface 3, interrupt IN endpoint 0x84. */
    static const uint8_t gamepad_interface[DS4_GAMEPAD_INTF_SIZE] = {
        0x09, 0x04, 0x03, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00
    };
    memcpy(dst + offset, gamepad_interface, sizeof(gamepad_interface));
    offset += sizeof(gamepad_interface);

    dst[offset++] = 0x09; /* bLength */
    dst[offset++] = 0x21; /* HID */
    dst[offset++] = 0x11; /* bcdHID 1.11 */
    dst[offset++] = 0x01;
    dst[offset++] = 0x00; /* country */
    dst[offset++] = 0x01; /* one subordinate descriptor */
    dst[offset++] = 0x22; /* report descriptor */
    dst[offset++] = (uint8_t)(DS4_HID_REPORT_DESC_SIZE & 0xff);
    dst[offset++] = (uint8_t)(DS4_HID_REPORT_DESC_SIZE >> 8);

    dst[offset++] = 0x07; /* endpoint descriptor */
    dst[offset++] = 0x05;
    dst[offset++] = 0x84; /* interrupt IN */
    dst[offset++] = 0x03;
    dst[offset++] = 0x40; /* 64-byte max packet */
    dst[offset++] = 0x00;
    dst[offset++] = gamepad_interval;

    return offset == DS4_CONFIG_SIZE ? offset : 0;
}


#define DS4_HID_ONLY_CONFIG_SIZE (DS4_CONFIG_HEADER_SIZE + \
                                  DS4_GAMEPAD_INTF_SIZE + \
                                  DS4_HID_DESC_SIZE + \
                                  DS4_GAMEPAD_EP_SIZE)

size_t ds4_usb_build_hid_only_config_descriptor(uint8_t *dst,
                                                size_t capacity,
                                                uint8_t gamepad_interval)
{
    if (!dst || gamepad_interval == 0 ||
        capacity < DS4_HID_ONLY_CONFIG_SIZE)
        return 0;

    memset(dst, 0, DS4_HID_ONLY_CONFIG_SIZE);

    /* Audio-free DS4 v2: interface 0, native HID report descriptor, EP 0x84. */
    dst[0] = 9;
    dst[1] = 0x02;
    dst[2] = (uint8_t)(DS4_HID_ONLY_CONFIG_SIZE & 0xff);
    dst[3] = (uint8_t)(DS4_HID_ONLY_CONFIG_SIZE >> 8);
    dst[4] = 1;
    dst[5] = 1;
    dst[6] = 0;
    dst[7] = 0xe0;
    dst[8] = 250;

    size_t offset = DS4_CONFIG_HEADER_SIZE;
    static const uint8_t gamepad_interface[DS4_GAMEPAD_INTF_SIZE] = {
        0x09, 0x04, 0x00, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00
    };
    memcpy(dst + offset, gamepad_interface, sizeof(gamepad_interface));
    offset += sizeof(gamepad_interface);

    dst[offset++] = 0x09;
    dst[offset++] = 0x21;
    dst[offset++] = 0x11;
    dst[offset++] = 0x01;
    dst[offset++] = 0x00;
    dst[offset++] = 0x01;
    dst[offset++] = 0x22;
    dst[offset++] = (uint8_t)(DS4_HID_REPORT_DESC_SIZE & 0xff);
    dst[offset++] = (uint8_t)(DS4_HID_REPORT_DESC_SIZE >> 8);

    dst[offset++] = 0x07;
    dst[offset++] = 0x05;
    dst[offset++] = 0x84;
    dst[offset++] = 0x03;
    dst[offset++] = 0x40;
    dst[offset++] = 0x00;
    dst[offset++] = gamepad_interval;

    return offset == DS4_HID_ONLY_CONFIG_SIZE ? offset : 0;
}
