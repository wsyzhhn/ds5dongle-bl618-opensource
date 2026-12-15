#include "ds4_input.h"

#include <string.h>

ds4_input_parse_status_t ds4_input_decode(const uint8_t *data, uint16_t len,
                                          ds4_input_decoded_t *decoded)
{
    uint8_t rid;
    const uint8_t *state;

    if (!data || !decoded || len < 1) {
        return DS4_INPUT_PARSE_SHORT;
    }

    memset(decoded, 0, sizeof(*decoded));
    rid = data[0];
    if (rid < DS4_BT_INPUT_REPORT_ID || rid > DS4_BT_INPUT_REPORT_ID_MAX) {
        return DS4_INPUT_PARSE_BAD_REPORT_ID;
    }

    if (len < DS4_BT_INPUT_HEADER_SIZE + DS4_BT_INPUT_PAYLOAD_SIZE) {
        return DS4_INPUT_PARSE_SHORT;
    }

    decoded->report_id = rid;
    decoded->has_mic_audio = (rid != DS4_BT_INPUT_REPORT_ID);
    state = data + DS4_BT_INPUT_HEADER_SIZE;

    /*
     * DS4's 0x12..0x19 duplex variants can contain a non-0x11-layout state
     * block (notably bogus touch counts). Keep the audio indication even
     * when rejecting that state block, matching the reference implementation.
     */
    if (rid == DS4_BT_INPUT_REPORT_ID ||
        state[DS4_PAYLOAD_TOUCH_COUNT] <= 4) {
        memcpy(decoded->state, state, DS4_BT_INPUT_PAYLOAD_SIZE);
        decoded->has_state = true;
    }

    return DS4_INPUT_PARSE_OK;
}

uint16_t ds4_input_build_usb_report(const ds4_input_decoded_t *decoded,
                                    uint8_t *dst, uint16_t capacity)
{
    if (!decoded || !dst || !decoded->has_state ||
        capacity < DS4_USB_INPUT_REPORT_SIZE)
        return 0;

    dst[0] = DS4_USB_INPUT_REPORT_ID;
    memcpy(dst + 1, decoded->state, DS4_BT_INPUT_PAYLOAD_SIZE);
    return DS4_USB_INPUT_REPORT_SIZE;
}
