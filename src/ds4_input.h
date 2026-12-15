#ifndef DS4_INPUT_H
#define DS4_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "ds4_protocol.h"

typedef enum {
    DS4_INPUT_PARSE_OK = 0,
    DS4_INPUT_PARSE_SHORT,
    DS4_INPUT_PARSE_BAD_REPORT_ID,
} ds4_input_parse_status_t;

typedef struct {
    uint8_t report_id;
    bool has_state;
    bool has_mic_audio;
    uint8_t state[DS4_BT_INPUT_PAYLOAD_SIZE];
} ds4_input_decoded_t;

/*
 * Decode a Bluetooth interrupt input report after the A1 transport byte has
 * been removed. Audio-bearing report IDs 0x12..0x19 may carry an invalid
 * state block; the mic frame must still be exposed to the audio consumer.
 */
ds4_input_parse_status_t ds4_input_decode(const uint8_t *data, uint16_t len,
                                          ds4_input_decoded_t *decoded);

#endif /* DS4_INPUT_H */
