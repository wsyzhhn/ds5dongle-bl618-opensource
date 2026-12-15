#include "controller_manager.h"

#include <string.h>

#define HID_HANDSHAKE_INVALID_ID 0x02u

#define DS5_PAIRING_REPORT_ID       0x09u
#define DS5_PAIRING_REPORT_LEN      20u
#define DS5_FIRMWARE_REPORT_ID      0x20u
#define DS5_FIRMWARE_REPORT_LEN     64u
#define DS5_FEATURE_REPORT_ID       0x22u
#define DS5_CALIBRATION_REPORT_ID   0x05u
#define DS5_CALIBRATION_REPORT_LEN  41u
#define DS5_EDGE_REPORT_ID          0x70u

#define DS4_CALIBRATION_REPORT_ID   0x05u
#define DS4_CALIBRATION_REPORT_LEN  41u
#define DS4_FIRMWARE_REPORT_ID      0xA3u
#define DS4_FIRMWARE_REPORT_LEN     49u

static controller_manager_event_t request(
    controller_manager_t *manager, controller_manager_state_t state,
    uint8_t report_id, uint8_t *next_report_id)
{
    manager->state = state;
    manager->outstanding_report_id = report_id;
    manager->outstanding = true;
    if (next_report_id)
        *next_report_id = report_id;
    return CONTROLLER_MANAGER_EVENT_NEXT_REQUEST;
}

uint16_t controller_manager_expected_length(const controller_manager_t *manager)
{
    if (!manager)
        return 0;
    switch (manager->state) {
    case CONTROLLER_MANAGER_PROBE_DS5_PAIRING: return DS5_PAIRING_REPORT_LEN;
    case CONTROLLER_MANAGER_PROBE_DS5_FIRMWARE: return DS5_FIRMWARE_REPORT_LEN;
    case CONTROLLER_MANAGER_PROBE_DS5_CALIBRATION: return DS5_CALIBRATION_REPORT_LEN;
    case CONTROLLER_MANAGER_PROBE_DS4_CALIBRATION: return DS4_CALIBRATION_REPORT_LEN;
    case CONTROLLER_MANAGER_PROBE_DS4_FIRMWARE: return DS4_FIRMWARE_REPORT_LEN;
    default: return 0; /* 0x22 and 0x70 currently have no proven exact size. */
    }
}

bool controller_manager_requires_crc(const controller_manager_t *manager)
{
    return !manager ||
           manager->state != CONTROLLER_MANAGER_PROBE_DS4_FIRMWARE;
}

void controller_manager_reset(controller_manager_t *manager)
{
    if (manager)
        memset(manager, 0, sizeof(*manager));
}

bool controller_manager_start(controller_manager_t *manager,
                              uint8_t *request_report_id)
{
    if (!manager || !request_report_id)
        return false;
    controller_manager_reset(manager);
    (void)request(manager, CONTROLLER_MANAGER_PROBE_DS5_PAIRING,
                  DS5_PAIRING_REPORT_ID, request_report_id);
    return true;
}

static controller_manager_event_t fail(controller_manager_t *manager)
{
    manager->outstanding = false;
    manager->state = CONTROLLER_MANAGER_FAILED;
    return CONTROLLER_MANAGER_EVENT_FAILED;
}

controller_manager_event_t controller_manager_on_data(
    controller_manager_t *manager,
    uint8_t report_id, uint16_t report_len, bool crc_valid,
    uint8_t *request_report_id)
{
    if (!manager || !manager->outstanding)
        return CONTROLLER_MANAGER_EVENT_UNEXPECTED;
    if (report_id != manager->outstanding_report_id)
        return CONTROLLER_MANAGER_EVENT_UNEXPECTED;

    switch (manager->state) {
    case CONTROLLER_MANAGER_PROBE_DS5_PAIRING:
        if (report_len != DS5_PAIRING_REPORT_LEN || !crc_valid)
            return fail(manager);
        return request(manager, CONTROLLER_MANAGER_PROBE_DS5_FIRMWARE,
                       DS5_FIRMWARE_REPORT_ID, request_report_id);

    case CONTROLLER_MANAGER_PROBE_DS5_FIRMWARE:
        if (report_len != DS5_FIRMWARE_REPORT_LEN || !crc_valid)
            return fail(manager);
        return request(manager, CONTROLLER_MANAGER_PROBE_DS5_FEATURES,
                       DS5_FEATURE_REPORT_ID, request_report_id);

    case CONTROLLER_MANAGER_PROBE_DS5_FEATURES:
        if (report_len < 5u || !crc_valid)
            return fail(manager);
        return request(manager, CONTROLLER_MANAGER_PROBE_DS5_CALIBRATION,
                       DS5_CALIBRATION_REPORT_ID, request_report_id);

    case CONTROLLER_MANAGER_PROBE_DS5_CALIBRATION:
        if (report_len != DS5_CALIBRATION_REPORT_LEN || !crc_valid)
            return fail(manager);
        return request(manager, CONTROLLER_MANAGER_PROBE_DS5_EDGE,
                       DS5_EDGE_REPORT_ID, request_report_id);

    case CONTROLLER_MANAGER_PROBE_DS5_EDGE:
        if (report_len < 5u || !crc_valid)
            return fail(manager);
        manager->outstanding = false;
        manager->state = CONTROLLER_MANAGER_READY_DS5_EDGE;
        return CONTROLLER_MANAGER_EVENT_READY;

    case CONTROLLER_MANAGER_PROBE_DS4_CALIBRATION:
        if (report_len != DS4_CALIBRATION_REPORT_LEN || !crc_valid)
            return fail(manager);
        return request(manager, CONTROLLER_MANAGER_PROBE_DS4_FIRMWARE,
                       DS4_FIRMWARE_REPORT_ID, request_report_id);

    case CONTROLLER_MANAGER_PROBE_DS4_FIRMWARE:
        /* DS4 0xA3 firmware info is 49 bytes and is not CRC protected. */
        if (report_len != DS4_FIRMWARE_REPORT_LEN)
            return fail(manager);
        /* Linux hid-playstation's DS4 bootstrap ends with the 49-byte,
         * unprotected 0xA3 firmware-info report. There is no standard 0x06
         * per-unit Feature report in the DS4 Bluetooth probe sequence. */
        manager->outstanding = false;
        manager->state = CONTROLLER_MANAGER_READY_DS4;
        return CONTROLLER_MANAGER_EVENT_READY;

    case CONTROLLER_MANAGER_PROBE_DS4_PERUNIT:
        /* Captured DS4 BT 0x06 report: 48 data bytes + 4-byte CRC,
         * plus Report ID = 53 bytes total. */
        if (report_len != DS4_PERUNIT_REPORT_LEN || !crc_valid)
            return fail(manager);
        manager->outstanding = false;
        manager->state = CONTROLLER_MANAGER_READY_DS4;
        return CONTROLLER_MANAGER_EVENT_READY;

    default:
        return CONTROLLER_MANAGER_EVENT_UNEXPECTED;
    }
}

controller_manager_event_t controller_manager_on_handshake(
    controller_manager_t *manager, uint8_t status,
    uint8_t *request_report_id)
{
    if (!manager || !manager->outstanding)
        return CONTROLLER_MANAGER_EVENT_UNEXPECTED;

    if (status == HID_HANDSHAKE_INVALID_ID &&
        manager->state == CONTROLLER_MANAGER_PROBE_DS5_PAIRING) {
        /* 0x09 unsupported is only a branch hint. DS4 is not confirmed until
         * both its 0x05 CRC-protected calibration and 0xA3 firmware report
         * pass their independent checks. */
        return request(manager, CONTROLLER_MANAGER_PROBE_DS4_CALIBRATION,
                       DS4_CALIBRATION_REPORT_ID, request_report_id);
    }

    if (status == HID_HANDSHAKE_INVALID_ID &&
        manager->state == CONTROLLER_MANAGER_PROBE_DS5_EDGE) {
        manager->outstanding = false;
        manager->state = CONTROLLER_MANAGER_READY_DS5;
        return CONTROLLER_MANAGER_EVENT_READY;
    }

    return fail(manager);
}
