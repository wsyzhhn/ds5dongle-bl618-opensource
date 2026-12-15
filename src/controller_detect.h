#ifndef CONTROLLER_DETECT_H
#define CONTROLLER_DETECT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum controller_type {
    CONTROLLER_TYPE_UNKNOWN = 0,
    CONTROLLER_TYPE_DS4,
    CONTROLLER_TYPE_DS5,
};

/*
 * Classify a Bluetooth HID input report by its on-wire report identity.
 *
 * DS4 reports use IDs 0x11..0x19 and carry the 0xC0 0x00 BT header before
 * the 63-byte state block. DualSense reports use ID 0x31 and are 78 bytes.
 *
 * This deliberately does not classify DualSense Edge: Edge is a DS5-family
 * refinement and must be established by a separately validated feature
 * report 0x70 response. Invalid/short/unknown reports remain UNKNOWN.
 */
enum controller_type controller_detect_input_report(const uint8_t *data,
                                                       uint16_t len);

/*
 * Per-connection latch. The first valid input report selects DS4 or DS5.
 * A conflicting later report is rejected (UNKNOWN) but never silently
 * changes the active persona. Call reset() on every new HID connection.
 */
struct controller_detect_state {
    enum controller_type type;
};

void controller_detect_reset(struct controller_detect_state *state);
enum controller_type controller_detect_observe(
    struct controller_detect_state *state,
    const uint8_t *data,
    uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* CONTROLLER_DETECT_H */
