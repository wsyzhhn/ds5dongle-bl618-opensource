#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ds4_usb_descriptor.h"
#include "ds4_usb_audio_desc.h"
#include "ds4_hid_desc.h"

#define CONFIG_SIZE (9u + DS4_AUDIO_DESC_SIZE + 9u + 9u + 7u)

static void validate_descriptor_tree(const uint8_t *d, size_t len)
{
    size_t off = 0;
    unsigned interfaces = 0;
    unsigned endpoints = 0;
    bool seen_intf[4][2] = {{false}};
    bool seen_ep_01 = false, seen_ep_82 = false, seen_ep_84 = false;

    while (off < len) {
        assert(len - off >= 2);
        uint8_t n = d[off];
        uint8_t type = d[off + 1];
        assert(n >= 2);
        assert(n <= len - off);

        if (type == 0x04) {
            assert(n == 9);
            uint8_t number = d[off + 2];
            uint8_t alt = d[off + 3];
            assert(number < 4 && alt < 2);
            assert(!seen_intf[number][alt]);
            seen_intf[number][alt] = true;
            if (alt == 0)
                interfaces++;
        } else if (type == 0x05) {
            uint8_t address = d[off + 2];
            /* UAC1 isochronous endpoints include bRefresh/bSynchAddress
             * (9 bytes); the HID interrupt endpoint is the 7-byte form. */
            assert((address == DS4_AUDIO_EP_OUT || address == DS4_AUDIO_EP_IN)
                       ? n == 9 : n == 7);
            uint8_t transfer = d[off + 3] & 0x03;
            uint16_t mps = (uint16_t)d[off + 4] |
                           ((uint16_t)d[off + 5] << 8);
            assert(transfer == 1 || transfer == 3);
            assert(mps != 0);
            if (address == DS4_AUDIO_EP_OUT) {
                assert(transfer == 1 && mps == DS4_AUDIO_OUT_MPS);
                seen_ep_01 = true;
            } else if (address == DS4_AUDIO_EP_IN) {
                assert(transfer == 1 && mps == DS4_AUDIO_IN_MPS);
                seen_ep_82 = true;
            } else if (address == 0x84) {
                assert(transfer == 3 && mps == 64);
                seen_ep_84 = true;
            } else {
                assert(0 && "unexpected DS4 endpoint");
            }
            endpoints++;
        } else if (type == 0x21) {
            assert(n == 9);
            assert(d[off + 1] == 0x21);
            assert(d[off + 6] == 0x22);
            uint16_t report_len = (uint16_t)d[off + 7] |
                                  ((uint16_t)d[off + 8] << 8);
            assert(report_len == DS4_HID_REPORT_DESC_SIZE);
        }

        off += n;
    }

    assert(off == len);
    assert(interfaces == 4);
    assert(seen_intf[0][0] && seen_intf[1][0] && seen_intf[1][1]);
    assert(seen_intf[2][0] && seen_intf[2][1] && seen_intf[3][0]);
    assert(seen_ep_01 && seen_ep_82 && seen_ep_84);
    /* Two audio endpoints appear in alternate setting 1, plus gamepad IN. */
    assert(endpoints == 3);
}

static void test_hid_only_configuration(void)
{
    enum { HID_ONLY_SIZE = 9 + 9 + 9 + 7 };
    uint8_t config[HID_ONLY_SIZE];

    memset(config, 0xA5, sizeof(config));
    assert(ds4_usb_build_hid_only_config_descriptor(NULL,
                                                     sizeof(config), 1) == 0);
    assert(ds4_usb_build_hid_only_config_descriptor(config,
                                                     sizeof(config) - 1, 1) == 0);
    assert(ds4_usb_build_hid_only_config_descriptor(config,
                                                     sizeof(config), 0) == 0);

    size_t len = ds4_usb_build_hid_only_config_descriptor(config,
                                                           sizeof(config), 4);
    assert(len == HID_ONLY_SIZE);
    assert(config[0] == 9 && config[1] == 0x02);
    assert((uint16_t)(config[2] | ((uint16_t)config[3] << 8)) == len);
    assert(config[4] == 1); /* exactly one HID interface */
    assert(config[7] == 0xE0 && config[8] == 250);

    assert(config[9] == 9 && config[10] == 0x04);
    assert(config[11] == 0); /* DS4 HID is interface 0 in this persona */
    assert(config[13] == 1);
    assert(config[14] == 0x03);

    assert(config[18] == 9 && config[19] == 0x21);
    assert(config[25] == 0x22);
    assert((uint16_t)(config[26] | ((uint16_t)config[27] << 8)) ==
           DS4_HID_REPORT_DESC_SIZE);

    assert(config[28] == 7 && config[29] == 0x05);
    assert(config[30] == 0x84 && config[31] == 0x03);
    assert(config[32] == 64 && config[33] == 0);
    assert(config[34 - 1] == 4);

    /* Walk the entire descriptor chain: no UAC descriptors or hidden tails. */
    size_t off = 0;
    unsigned interfaces = 0, endpoints = 0, hid = 0;
    while (off < len) {
        assert(len - off >= 2);
        uint8_t n = config[off];
        assert(n >= 2 && n <= len - off);
        if (config[off + 1] == 0x04) {
            interfaces++;
            assert(n == 9 && config[off + 2] == 0);
        } else if (config[off + 1] == 0x21) {
            hid++;
            assert(n == 9);
        } else if (config[off + 1] == 0x05) {
            endpoints++;
            assert(n == 7 && config[off + 2] == 0x84);
        } else {
            assert(config[off + 1] == 0x02);
        }
        off += n;
    }
    assert(off == len && interfaces == 1 && hid == 1 && endpoints == 1);
}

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
    assert(config[7] == 0xe0);
    assert(config[8] == 250);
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

    validate_descriptor_tree(config, len);

    test_hid_only_configuration();
    puts("DS4 USB configuration builder tests: OK");
    return 0;
}
