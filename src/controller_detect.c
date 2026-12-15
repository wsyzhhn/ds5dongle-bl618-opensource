#include "controller_detect.h"

#define DS4_REPORT_ID_MIN       0x11u
#define DS4_REPORT_ID_MAX       0x19u
#define DS4_BT_HEADER_SIZE      3u
#define DS4_BT_STATE_SIZE       63u
#define DS5_REPORT_ID           0x31u
#define DS5_BT_REPORT_SIZE      78u
#define DS4_BT_HEADER_BYTE_1    0xC0u
#define DS4_BT_HEADER_BYTE_2    0x00u

enum controller_type controller_detect_input_report(const uint8_t *data,
                                                       uint16_t len)
{
    uint8_t report_id;

    if (data == 0 || len == 0)
        return CONTROLLER_TYPE_UNKNOWN;

    report_id = data[0];

    if (report_id == DS5_REPORT_ID)
        return len >= DS5_BT_REPORT_SIZE
                   ? CONTROLLER_TYPE_DS5
                   : CONTROLLER_TYPE_UNKNOWN;

    if (report_id >= DS4_REPORT_ID_MIN && report_id <= DS4_REPORT_ID_MAX) {
        if (len < DS4_BT_HEADER_SIZE + DS4_BT_STATE_SIZE)
            return CONTROLLER_TYPE_UNKNOWN;

        if (data[1] != DS4_BT_HEADER_BYTE_1 ||
            data[2] != DS4_BT_HEADER_BYTE_2)
            return CONTROLLER_TYPE_UNKNOWN;

        return CONTROLLER_TYPE_DS4;
    }

    return CONTROLLER_TYPE_UNKNOWN;
}

void controller_detect_reset(struct controller_detect_state *state)
{
    if (state != 0)
        state->type = CONTROLLER_TYPE_UNKNOWN;
}

enum controller_type controller_detect_observe(
    struct controller_detect_state *state,
    const uint8_t *data,
    uint16_t len)
{
    enum controller_type observed;

    if (state == 0)
        return CONTROLLER_TYPE_UNKNOWN;

    observed = controller_detect_input_report(data, len);
    if (observed == CONTROLLER_TYPE_UNKNOWN)
        return CONTROLLER_TYPE_UNKNOWN;

    if (state->type == CONTROLLER_TYPE_UNKNOWN) {
        state->type = observed;
        return observed;
    }

    /* Never switch a live USB persona based on a contradictory packet. */
    return state->type == observed ? state->type : CONTROLLER_TYPE_UNKNOWN;
}
