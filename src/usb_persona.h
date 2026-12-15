#ifndef USB_PERSONA_H
#define USB_PERSONA_H

#include <stdbool.h>
#include <stdint.h>

/* USB identity is selected as a complete persona, not by changing PID alone. */
typedef enum {
    USB_PERSONA_NONE = 0,
    USB_PERSONA_DS4,
    USB_PERSONA_DS5,
    USB_PERSONA_DS5_EDGE
} usb_persona_t;

typedef enum {
    USB_PERSONA_PHASE_IDLE = 0,
    USB_PERSONA_PHASE_QUIESCE,
    USB_PERSONA_PHASE_DISCONNECT,
    USB_PERSONA_PHASE_WAIT_DETACH,
    USB_PERSONA_PHASE_DEINIT,
    USB_PERSONA_PHASE_RESET_APP,
    USB_PERSONA_PHASE_REGISTER,
    USB_PERSONA_PHASE_INIT,
    USB_PERSONA_PHASE_CONNECT,
    USB_PERSONA_PHASE_WAIT_CONFIGURED,
    USB_PERSONA_PHASE_ACTIVE,
    USB_PERSONA_PHASE_FAILED
} usb_persona_phase_t;

/* One operation at a time; WAIT_* phases complete only on explicit events. */
typedef enum {
    USB_PERSONA_STEP_NONE = 0,
    USB_PERSONA_STEP_STOP_SUBMISSIONS,
    USB_PERSONA_STEP_PHY_DISCONNECT,
    USB_PERSONA_STEP_USBD_DEINIT,
    USB_PERSONA_STEP_RESET_APP_STATE,
    USB_PERSONA_STEP_REGISTER_DESCRIPTORS,
    USB_PERSONA_STEP_USBD_INIT,
    USB_PERSONA_STEP_PHY_CONNECT
} usb_persona_step_t;

typedef struct {
    usb_persona_t active;
    usb_persona_t target;
    usb_persona_phase_t phase;
    bool submissions_allowed;
    bool step_in_flight;
    bool quiesce_confirmed;
} usb_persona_manager_t;

void usb_persona_init(usb_persona_manager_t *manager,
                      usb_persona_t initial_persona);

/* Starts a full detach/re-enumeration. Refuses invalid targets or busy manager. */
bool usb_persona_request(usb_persona_manager_t *manager,
                         usb_persona_t target);

/* Returns the operation for the current phase, exactly once until completed. */
usb_persona_step_t usb_persona_next_step(usb_persona_manager_t *manager);

/* Complete the operation returned by next_step. Any failure fails closed. */
bool usb_persona_complete_step(usb_persona_manager_t *manager,
                               usb_persona_step_t step, bool success);

/* STOP_SUBMISSIONS is not complete until the runtime confirms that every
 * tracked HID/audio transfer has retired. Call only while that step is in flight. */
bool usb_persona_notify_quiesced(usb_persona_manager_t *manager);

/* Host bus events advance the two asynchronous wait phases. */
bool usb_persona_notify_detached(usb_persona_manager_t *manager);
bool usb_persona_notify_configured(usb_persona_manager_t *manager);

/* Only ACTIVE permits persona-specific HID/audio submissions. */
bool usb_persona_is_ready(const usb_persona_manager_t *manager);

#endif
