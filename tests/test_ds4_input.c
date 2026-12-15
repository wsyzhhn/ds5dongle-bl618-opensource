#include "ds4_input.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void make_report(uint8_t *r, uint8_t id, uint8_t touch_count)
{
    memset(r, 0, DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE);
    r[0] = id;
    r[1] = 0xC0;
    r[2] = 0x00;
    r[DS4_BT_INPUT_HEADER_SIZE + DS4_PAYLOAD_TOUCH_COUNT] = touch_count;
    r[DS4_BT_INPUT_HEADER_SIZE + DS4_PAYLOAD_STICK_LX] = 0x7A;
}

static void test_plain_state_report(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    make_report(r, 0x11, 0xFF);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
    assert(d.report_id == 0x11);
    assert(d.has_state);
    assert(!d.has_mic_audio);
    assert(d.state[DS4_PAYLOAD_STICK_LX] == 0x7A);
}

static void test_audio_variants_keep_audio_even_if_state_is_invalid(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    for (uint8_t id = 0x12; id <= 0x19; id++) {
        make_report(r, id, 5);
        assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
        assert(d.report_id == id);
        assert(d.has_mic_audio);
        assert(!d.has_state);
    }
}

static void test_audio_variant_accepts_touch_count_boundary(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    make_report(r, 0x12, 4);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
    assert(d.has_mic_audio);
    assert(d.has_state);
}

static void test_every_truncated_prefix_is_rejected(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    make_report(r, DS4_BT_INPUT_REPORT_ID, 0);
    for (uint16_t len = 0; len < sizeof(r); len++) {
        memset(&d, 0xA5, sizeof(d));
        assert(ds4_input_decode(r, len, &d) == DS4_INPUT_PARSE_SHORT);
    }

    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
    assert(d.has_state);
}

static void test_invalid_report_id_clears_decoded_result(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    make_report(r, 0x1A, 0);
    memset(&d, 0xA5, sizeof(d));
    assert(ds4_input_decode(r, sizeof(r), &d) ==
           DS4_INPUT_PARSE_BAD_REPORT_ID);
    assert(d.report_id == 0);
    assert(!d.has_state);
    assert(!d.has_mic_audio);
}

static void test_bad_id_and_short_reports(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    ds4_input_decoded_t d;

    make_report(r, 0x10, 0);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_BAD_REPORT_ID);
    make_report(r, 0x1A, 0);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_BAD_REPORT_ID);
    make_report(r, 0x11, 0);
    assert(ds4_input_decode(r, sizeof(r) - 1, &d) == DS4_INPUT_PARSE_SHORT);
    assert(ds4_input_decode(NULL, sizeof(r), &d) == DS4_INPUT_PARSE_SHORT);
    assert(ds4_input_decode(r, sizeof(r), NULL) == DS4_INPUT_PARSE_SHORT);
}

static void test_usb_report_conversion(void)
{
    uint8_t r[DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE];
    uint8_t usb[DS4_USB_INPUT_REPORT_SIZE];
    ds4_input_decoded_t d;

    make_report(r, 0x11, 0xFF);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
    memset(usb, 0xA5, sizeof(usb));
    assert(ds4_input_build_usb_report(&d, usb,
                                      DS4_USB_INPUT_REPORT_SIZE - 1) == 0);
    assert(usb[0] == 0xA5);
    assert(ds4_input_build_usb_report(&d, usb, sizeof(usb)) ==
           DS4_USB_INPUT_REPORT_SIZE);
    assert(usb[0] == DS4_USB_INPUT_REPORT_ID);
    assert(memcmp(usb + 1, d.state, DS4_BT_INPUT_PAYLOAD_SIZE) == 0);
    assert(ds4_input_build_usb_report(NULL, usb, sizeof(usb)) == 0);
    assert(ds4_input_build_usb_report(&d, NULL, sizeof(usb)) == 0);

    make_report(r, 0x12, 5);
    assert(ds4_input_decode(r, sizeof(r), &d) == DS4_INPUT_PARSE_OK);
    assert(d.has_mic_audio && !d.has_state);
    memset(usb, 0xA5, sizeof(usb));
    assert(ds4_input_build_usb_report(&d, usb, sizeof(usb)) == 0);
    assert(usb[0] == 0xA5);
}

int main(void)
{
    test_plain_state_report();
    test_audio_variants_keep_audio_even_if_state_is_invalid();
    test_audio_variant_accepts_touch_count_boundary();
    test_bad_id_and_short_reports();
    test_every_truncated_prefix_is_rejected();
    test_invalid_report_id_clears_decoded_result();
    test_usb_report_conversion();
    puts("DS4 input decode tests passed");
    return 0;
}
