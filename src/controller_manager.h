#ifndef CONTROLLER_MANAGER_H
#define CONTROLLER_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CONTROLLER_MANAGER_IDLE = 0,
    CONTROLLER_MANAGER_PROBE_DS5_PAIRING,
    CONTROLLER_MANAGER_PROBE_DS5_FIRMWARE,
    CONTROLLER_MANAGER_PROBE_DS5_FEATURES,
    CONTROLLER_MANAGER_PROBE_DS5_CALIBRATION,
    CONTROLLER_MANAGER_PROBE_DS5_EDGE,
    CONTROLLER_MANAGER_PROBE_DS4_CALIBRATION,
    CONTROLLER_MANAGER_PROBE_DS4_FIRMWARE,
    CONTROLLER_MANAGER_PROBE_DS4_PERUNIT,
    CONTROLLER_MANAGER_READY_DS4,
    CONTROLLER_MANAGER_READY_DS5,
    CONTROLLER_MANAGER_READY_DS5_EDGE,
    CONTROLLER_MANAGER_FAILED
} controller_manager_state_t;

typedef enum {
    CONTROLLER_MANAGER_EVENT_REJECTED = 0,
    CONTROLLER_MANAGER_EVENT_NEXT_REQUEST,
    CONTROLLER_MANAGER_EVENT_READY,
    CONTROLLER_MANAGER_EVENT_FAILED,
    CONTROLLER_MANAGER_EVENT_UNEXPECTED
} controller_manager_event_t;

typedef struct {
    controller_manager_state_t state;
    uint8_t outstanding_report_id;
    bool outstanding;
} controller_manager_t;

/* Begin conservative DS5-first probing. The caller sends the returned ID. */
bool controller_manager_start(controller_manager_t *manager,
                              uint8_t *request_report_id);

/*
 * Deliver a matching Feature DATA body (Report ID included, HIDP header
 * removed). crc_valid must be the result of feature_report_validate() for
 * CRC-protected reports. DS4 firmware report 0xA3 is deliberately length-only:
 * Linux hid-playstation documents 49 bytes and does not CRC-check it.
 *
 * On NEXT_REQUEST, *request_report_id is the next GET_REPORT to send.
 */
controller_manager_event_t controller_manager_on_data(
    controller_manager_t *manager,
    uint8_t report_id, uint16_t report_len, bool crc_valid,
    uint8_t *request_report_id);

/* Handle a HIDP HANDSHAKE for the one outstanding GET_REPORT. */
controller_manager_event_t controller_manager_on_handshake(
    controller_manager_t *manager, uint8_t status,
    uint8_t *request_report_id);

/* Current probe's expected Feature DATA body length (includes Report ID). */
uint16_t controller_manager_expected_length(const controller_manager_t *manager);
/* DS4 firmware-info 0xA3 is the only currently known unprotected report. */
bool controller_manager_requires_crc(const controller_manager_t *manager);

void controller_manager_reset(controller_manager_t *manager);

#endif
