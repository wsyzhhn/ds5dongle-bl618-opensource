#include "feature_report_validate.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TEST_CRC_SEED 0xA3u
#define TEST_POLY     0xEDB88320u

static uint32_t reference_crc(const uint8_t *data, uint16_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    const uint8_t seed = TEST_CRC_SEED;
    for (unsigned pass = 0; pass < (unsigned)len + 1; pass++) {
        uint8_t value = (pass == 0) ? seed : data[pass - 1];
        crc ^= value;
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (crc & 1u) ? ((crc >> 1) ^ TEST_POLY) : (crc >> 1);
    }
    return ~crc;
}

static void finish_report(uint8_t *report, uint16_t len)
{
    uint16_t offset = (uint16_t)(len - 4);
    uint32_t crc = reference_crc(report, offset);
    report[offset] = (uint8_t)crc;
    report[offset + 1] = (uint8_t)(crc >> 8);
    report[offset + 2] = (uint8_t)(crc >> 16);
    report[offset + 3] = (uint8_t)(crc >> 24);
}

static void fill_report(uint8_t *report, uint16_t len, uint8_t id)
{
    report[0] = id;
    for (uint16_t i = 1; i < len - 4; i++)
        report[i] = (uint8_t)(i * 17u + id);
    finish_report(report, len);
}

static void test_ds4_calibration_41_bytes(void)
{
    uint8_t report[41];
    fill_report(report, sizeof(report), 0x05);
    assert(feature_report_validate(report, sizeof(report), 0x05, 41) ==
           FEATURE_REPORT_VALID);
}

static void test_ds5_pairing_and_firmware_lengths(void)
{
    uint8_t pairing[20];
    uint8_t firmware[64];
    fill_report(pairing, sizeof(pairing), 0x09);
    fill_report(firmware, sizeof(firmware), 0x20);
    assert(feature_report_validate(pairing, sizeof(pairing), 0x09, 20) ==
           FEATURE_REPORT_VALID);
    assert(feature_report_validate(firmware, sizeof(firmware), 0x20, 64) ==
           FEATURE_REPORT_VALID);
}

static void test_unknown_length_still_checks_crc(void)
{
    uint8_t report[17];
    fill_report(report, sizeof(report), 0x70);
    assert(feature_report_validate(report, sizeof(report), 0x70, 0) ==
           FEATURE_REPORT_VALID);
    report[7] ^= 0x80;
    assert(feature_report_validate(report, sizeof(report), 0x70, 0) ==
           FEATURE_REPORT_BAD_CRC);
}

static void test_rejects_wrong_length_id_and_crc(void)
{
    uint8_t report[41];
    fill_report(report, sizeof(report), 0x05);
    assert(feature_report_validate(report, 40, 0x05, 41) ==
           FEATURE_REPORT_WRONG_LENGTH);
    assert(feature_report_validate(report, sizeof(report), 0x09, 41) ==
           FEATURE_REPORT_WRONG_ID);
    report[10] ^= 1;
    assert(feature_report_validate(report, sizeof(report), 0x05, 41) ==
           FEATURE_REPORT_BAD_CRC);
}

static void test_rejects_short_and_null(void)
{
    uint8_t short_report[4] = {0x05, 0, 0, 0};
    assert(feature_report_validate(NULL, 41, 0x05, 41) ==
           FEATURE_REPORT_INVALID_ARGUMENT);
    assert(feature_report_validate(short_report, sizeof(short_report), 0x05, 0) ==
           FEATURE_REPORT_WRONG_LENGTH);
}

int main(void)
{
    test_ds4_calibration_41_bytes();
    test_ds5_pairing_and_firmware_lengths();
    test_unknown_length_still_checks_crc();
    test_rejects_wrong_length_id_and_crc();
    test_rejects_short_and_null();
    puts("feature report validation tests: OK");
    return 0;
}
