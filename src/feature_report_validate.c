#include "feature_report_validate.h"

#define FEATURE_REPORT_CRC_SEED 0xA3u
#define CRC32_REFLECTED_POLY    0xEDB88320u

static uint32_t crc32_le_byte(uint32_t crc, uint8_t value)
{
    crc ^= value;
    for (unsigned bit = 0; bit < 8; bit++) {
        if (crc & 1u)
            crc = (crc >> 1) ^ CRC32_REFLECTED_POLY;
        else
            crc >>= 1;
    }
    return crc;
}

static uint32_t feature_report_crc32(const uint8_t *data, uint16_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    crc = crc32_le_byte(crc, FEATURE_REPORT_CRC_SEED);
    for (uint32_t i = 0; i < (uint32_t)len; i++)
        crc = crc32_le_byte(crc, data[i]);
    return ~crc;
}

feature_report_validation_t feature_report_validate(
    const uint8_t *report, uint16_t len,
    uint8_t expected_report_id, uint16_t expected_len)
{
    if (!report)
        return FEATURE_REPORT_INVALID_ARGUMENT;

    if (len < 5 || (expected_len != 0 && len != expected_len))
        return FEATURE_REPORT_WRONG_LENGTH;

    if (report[0] != expected_report_id)
        return FEATURE_REPORT_WRONG_ID;

    uint16_t crc_offset = (uint16_t)(len - 4);
    uint32_t received_crc =
        (uint32_t)report[crc_offset] |
        ((uint32_t)report[crc_offset + 1] << 8) |
        ((uint32_t)report[crc_offset + 2] << 16) |
        ((uint32_t)report[crc_offset + 3] << 24);
    uint32_t calculated_crc = feature_report_crc32(report, crc_offset);

    return (calculated_crc == received_crc) ?
        FEATURE_REPORT_VALID : FEATURE_REPORT_BAD_CRC;
}
