#include "controller_detect.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_null_and_empty(void)
{
    uint8_t report[80] = {0};
    assert(controller_detect_input_report(0, sizeof(report)) ==
           CONTROLLER_TYPE_UNKNOWN);
    assert(controller_detect_input_report(report, 0) ==
           CONTROLLER_TYPE_UNKNOWN);
}

static void test_ds4_reports(void)
{
    uint8_t report[66] = {0};

    report[0] = 0x11;
    report[1] = 0xC0;
    report[2] = 0x00;
    assert(controller_detect_input_report(report, sizeof(report)) ==
           CONTROLLER_TYPE_DS4);

    for (uint8_t id = 0x12; id <= 0x19; ++id) {
        report[0] = id;
        assert(controller_detect_input_report(report, sizeof(report)) ==
               CONTROLLER_TYPE_DS4);
    }

    assert(controller_detect_input_report(report, sizeof(report) - 1) ==
           CONTROLLER_TYPE_UNKNOWN);

    report[1] = 0x00;
    assert(controller_detect_input_report(report, sizeof(report)) ==
           CONTROLLER_TYPE_UNKNOWN);
}

static void test_ds5_reports(void)
{
    uint8_t report[78] = {0};
    report[0] = 0x31;

    assert(controller_detect_input_report(report, sizeof(report)) ==
           CONTROLLER_TYPE_DS5);
    assert(controller_detect_input_report(report, sizeof(report) - 1) ==
           CONTROLLER_TYPE_UNKNOWN);
}

static void test_unknown_ids(void)
{
    uint8_t report[80] = {0};
    report[0] = 0x70;
    assert(controller_detect_input_report(report, sizeof(report)) ==
           CONTROLLER_TYPE_UNKNOWN);
}

int main(void)
{
    test_null_and_empty();
    test_ds4_reports();
    test_ds5_reports();
    test_unknown_ids();
    puts("Controller detection tests: PASS");
    return 0;
}
