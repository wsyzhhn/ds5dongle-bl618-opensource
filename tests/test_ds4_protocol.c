#include "ds4_protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent bit-at-a-time reference implementation for the DS4 CRC. */
static uint32_t reference_crc32(const uint8_t *data, uint16_t len, uint32_t seed)
{
    uint32_t crc = ~seed;
    for (uint16_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

static void test_output_report(void)
{
    uint8_t payload[96];
    uint8_t report[DS4_BT_OUTPUT_REPORT_SIZE];
    for (unsigned i = 0; i < sizeof(payload); ++i)
        payload[i] = (uint8_t)(i ^ 0x5A);

    uint16_t written = ds4_build_output(report, payload, sizeof(payload),
                                        DS4_OUT_HDR2_MIC_ENABLE);
    assert(written == DS4_BT_OUTPUT_REPORT_SIZE);
    assert(report[0] == DS4_BT_OUTPUT_REPORT_ID);
    assert(report[1] == 0xC0);
    assert(report[2] == DS4_OUT_HDR2_MIC_ENABLE);
    assert(memcmp(&report[3], payload, DS4_BT_OUTPUT_PAYLOAD_SIZE) == 0);

    uint32_t expected = reference_crc32(report, DS4_BT_OUTPUT_DATA_SIZE,
                                        DS4_CRC_SEED_OUTPUT);
    uint32_t actual = (uint32_t)report[74] |
                      ((uint32_t)report[75] << 8) |
                      ((uint32_t)report[76] << 16) |
                      ((uint32_t)report[77] << 24);
    assert(actual == expected);
}

static void test_neutral_input(void)
{
    uint8_t state[DS4_BT_INPUT_PAYLOAD_SIZE] = {0};
    state[DS4_PAYLOAD_STICK_LX] = 128;
    state[DS4_PAYLOAD_STICK_LY] = 128;
    state[DS4_PAYLOAD_STICK_RX] = 128;
    state[DS4_PAYLOAD_STICK_RY] = 128;
    state[DS4_PAYLOAD_HAT] = DS4_HAT_NEUTRAL;

    assert(ds4_is_neutral_input(state, sizeof(state)));
    state[DS4_PAYLOAD_BTN_PS] = 1;
    assert(!ds4_is_neutral_input(state, sizeof(state)));
    state[DS4_PAYLOAD_BTN_PS] = 0;
    state[DS4_PAYLOAD_STICK_LX] = DS4_STICK_IDLE_MIN - 1;
    assert(!ds4_is_neutral_input(state, sizeof(state)));
    assert(!ds4_is_neutral_input(state, 8));
}

static void test_calibration_reorder(void)
{
    uint8_t bt[36];
    uint8_t usb[36];
    for (unsigned i = 0; i < sizeof(bt); ++i)
        bt[i] = (uint8_t)i;

    ds4_calib_bt_to_usb(bt, usb);
    assert(memcmp(usb, bt, 6) == 0);
    assert(usb[6] == bt[6] && usb[7] == bt[7]);
    assert(usb[8] == bt[12] && usb[9] == bt[13]);
    assert(usb[10] == bt[8] && usb[11] == bt[9]);
    assert(usb[12] == bt[14] && usb[13] == bt[15]);
    assert(usb[14] == bt[10] && usb[15] == bt[11]);
    assert(usb[16] == bt[16] && usb[17] == bt[17]);
    assert(memcmp(&usb[18], &bt[18], 18) == 0);
}

int main(void)
{
    assert(DS4_USB_OUTPUT_PAYLOAD_SIZE == 31);
    test_output_report();
    test_neutral_input();
    test_calibration_reorder();
    puts("DS4 protocol tests: PASS");
    return 0;
}
