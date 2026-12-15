#ifndef FEATURE_REPORT_VALIDATE_H
#define FEATURE_REPORT_VALIDATE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    FEATURE_REPORT_VALID = 0,
    FEATURE_REPORT_INVALID_ARGUMENT,
    FEATURE_REPORT_WRONG_LENGTH,
    FEATURE_REPORT_WRONG_ID,
    FEATURE_REPORT_BAD_CRC
} feature_report_validation_t;

/*
 * Validate a controller-to-host HIDP DATA|FEATURE report body.
 * report points at Report ID (the HIDP header has already been removed).
 * expected_len is the total body length including Report ID and trailing CRC;
 * zero permits any length >= 5 when the report's exact size is not yet known.
 *
 * Incoming Feature DATA uses CRC seed 0xA3 (HIDP DATA|FEATURE), covers the
 * Report ID and payload, and stores the CRC32 little-endian in the last 4 bytes.
 */
feature_report_validation_t feature_report_validate(
    const uint8_t *report, uint16_t len,
    uint8_t expected_report_id, uint16_t expected_len);

#endif
