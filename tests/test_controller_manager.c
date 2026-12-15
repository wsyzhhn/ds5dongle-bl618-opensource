#include "controller_manager.h"

#include <assert.h>
#include <stdio.h>

static void test_ds5_and_edge_paths(void)
{
    controller_manager_t m;
    uint8_t request_id = 0;
    assert(controller_manager_start(&m, &request_id));
    assert(request_id == 0x09);
    assert(controller_manager_expected_length(&m) == 20);
    assert(controller_manager_requires_crc(&m));

    assert(controller_manager_on_data(&m, 0x09, 20, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x20);
    assert(controller_manager_expected_length(&m) == 64);
    assert(controller_manager_requires_crc(&m));
    assert(controller_manager_on_data(&m, 0x20, 64, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x22);
    assert(controller_manager_on_data(&m, 0x22, 13, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x05);
    assert(controller_manager_on_data(&m, 0x05, 41, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x70);
    assert(controller_manager_on_handshake(&m, 0x02, &request_id) ==
           CONTROLLER_MANAGER_EVENT_READY);
    assert(m.state == CONTROLLER_MANAGER_READY_DS5);
    assert(!m.outstanding);

    assert(controller_manager_start(&m, &request_id));
    assert(controller_manager_on_data(&m, 0x09, 20, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x20, 64, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x22, 13, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x05, 41, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x70, 32, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_READY);
    assert(m.state == CONTROLLER_MANAGER_READY_DS5_EDGE);
}

static void test_ds4_fallback_requires_complete_three_report_bootstrap(void)
{
    controller_manager_t m;
    uint8_t request_id = 0;
    assert(controller_manager_start(&m, &request_id));
    assert(controller_manager_on_handshake(&m, 0x02, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x05);
    assert(m.state == CONTROLLER_MANAGER_PROBE_DS4_CALIBRATION);

    assert(controller_manager_on_data(&m, 0x05, 41, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0xA3);
    assert(controller_manager_expected_length(&m) == 49);
    assert(!controller_manager_requires_crc(&m));
    assert(controller_manager_on_data(&m, 0xA3, 49, false, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x06);
    assert(m.state == CONTROLLER_MANAGER_PROBE_DS4_PERUNIT);
    assert(controller_manager_expected_length(&m) == 53);
    assert(controller_manager_requires_crc(&m));
    assert(controller_manager_on_data(&m, 0x06, 53, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_READY);
    assert(m.state == CONTROLLER_MANAGER_READY_DS4);
    assert(!m.outstanding);
}

static void test_rejects_weak_or_malformed_evidence(void)
{
    controller_manager_t m;
    uint8_t request_id = 0;
    assert(controller_manager_start(&m, &request_id));

    /* 0x09 INVALID_ID is a branch hint, not DS4 identity. */
    assert(controller_manager_on_handshake(&m, 0x02, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x05, 41, false, &request_id) ==
           CONTROLLER_MANAGER_EVENT_FAILED);
    assert(m.state == CONTROLLER_MANAGER_FAILED);

    assert(controller_manager_start(&m, &request_id));
    assert(controller_manager_on_data(&m, 0x09, 19, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_FAILED);

    assert(controller_manager_start(&m, &request_id));
    assert(controller_manager_on_data(&m, 0x08, 20, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_UNEXPECTED);
    assert(m.outstanding);
    assert(controller_manager_on_handshake(&m, 0x03, &request_id) ==
           CONTROLLER_MANAGER_EVENT_FAILED);
}

static void test_ds4_firmware_requires_exact_length_but_no_crc(void)
{
    controller_manager_t m;
    uint8_t request_id = 0;
    assert(controller_manager_start(&m, &request_id));
    assert(controller_manager_on_handshake(&m, 0x02, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0x05, 41, true, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(controller_manager_on_data(&m, 0xA3, 49, false, &request_id) ==
           CONTROLLER_MANAGER_EVENT_NEXT_REQUEST);
    assert(request_id == 0x06);
    assert(controller_manager_expected_length(&m) == 53);
    assert(controller_manager_requires_crc(&m));
    assert(controller_manager_on_data(&m, 0x06, 53, false, &request_id) ==
           CONTROLLER_MANAGER_EVENT_FAILED);
}

int main(void)
{
    test_ds5_and_edge_paths();
    test_ds4_fallback_requires_complete_three_report_bootstrap();
    test_rejects_weak_or_malformed_evidence();
    test_ds4_firmware_requires_exact_length_but_no_crc();
    puts("controller manager tests: OK");
    return 0;
}
