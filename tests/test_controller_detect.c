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

    /* DS4 may initially emit minimal report 0x01 before Feature 0x05
     * switches it to the full 0x11 input layout. It is not enough to
     * identify the controller without a validated feature bootstrap. */
    report[0] = 0x01;
    assert(controller_detect_input_report(report, sizeof(report)) ==
           CONTROLLER_TYPE_UNKNOWN);
}

static void test_connection_latch(void)
{
    struct controller_detect_state state;
    uint8_t ds4[66] = {0};
    uint8_t ds5[78] = {0};

    ds4[0] = 0x11;
    ds4[1] = 0xC0;
    ds4[2] = 0x00;
    ds5[0] = 0x31;

    controller_detect_reset(&state);
    assert(state.type == CONTROLLER_TYPE_UNKNOWN);
    assert(controller_detect_observe(&state, ds4, sizeof(ds4)) ==
           CONTROLLER_TYPE_DS4);
    assert(state.type == CONTROLLER_TYPE_DS4);

    /* A contradictory packet cannot switch the selected persona. */
    assert(controller_detect_observe(&state, ds5, sizeof(ds5)) ==
           CONTROLLER_TYPE_UNKNOWN);
    assert(state.type == CONTROLLER_TYPE_DS4);

    controller_detect_reset(&state);
    assert(state.type == CONTROLLER_TYPE_UNKNOWN);
    assert(controller_detect_observe(&state, ds5, sizeof(ds5)) ==
           CONTROLLER_TYPE_DS5);
    assert(state.type == CONTROLLER_TYPE_DS5);
}

int main(void)
{
    test_null_and_empty();
    test_ds4_reports();
    test_ds5_reports();
    test_unknown_ids();
    test_connection_latch();
    puts("Controller detection tests: PASS");
    return 0;
}
