#ifndef DS4_INPUT_H
#define DS4_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "ds4_protocol.h"

#define DS4_USB_INPUT_REPORT_SIZE (1u + DS4_BT_INPUT_PAYLOAD_SIZE)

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

/*
 * Build the wired DS4 USB input report (Report ID 0x01 + 63-byte state).
 * Audio-only variants with no valid state are rejected. Returns the report
 * size on success, or 0 for invalid arguments/capacity/state.
 */
uint16_t ds4_input_build_usb_report(const ds4_input_decoded_t *decoded,
                                    uint8_t *dst, uint16_t capacity);

#endif /* DS4_INPUT_H */
