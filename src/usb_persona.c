#include "usb_persona.h"

static bool persona_valid(usb_persona_t persona)
{
    return persona == USB_PERSONA_DS4 ||
           persona == USB_PERSONA_DS5 ||
           persona == USB_PERSONA_DS5_EDGE;
}

void usb_persona_init(usb_persona_manager_t *manager,
                      usb_persona_t initial_persona)
{
    if (manager == 0)
        return;

    manager->active = persona_valid(initial_persona)
                          ? initial_persona : USB_PERSONA_NONE;
    manager->target = USB_PERSONA_NONE;
    manager->phase = persona_valid(initial_persona)
                         ? USB_PERSONA_PHASE_ACTIVE : USB_PERSONA_PHASE_IDLE;
    manager->submissions_allowed = persona_valid(initial_persona);
    manager->step_in_flight = false;
    manager->quiesce_confirmed = false;
}

bool usb_persona_request(usb_persona_manager_t *manager,
                         usb_persona_t target)
{
    if (manager == 0 || !persona_valid(target) ||
        manager->step_in_flight ||
        (manager->phase != USB_PERSONA_PHASE_IDLE &&
         manager->phase != USB_PERSONA_PHASE_ACTIVE &&
         manager->phase != USB_PERSONA_PHASE_FAILED))
        return false;

    if (manager->phase == USB_PERSONA_PHASE_ACTIVE &&
        manager->active == target)
        return true;

    manager->target = target;
    manager->submissions_allowed = false;
    manager->step_in_flight = false;
    manager->quiesce_confirmed = false;
    manager->phase = USB_PERSONA_PHASE_QUIESCE;
    return true;
}

usb_persona_step_t usb_persona_next_step(usb_persona_manager_t *manager)
{
    usb_persona_step_t step;

    if (manager == 0 || manager->step_in_flight)
        return USB_PERSONA_STEP_NONE;

    switch (manager->phase) {
    case USB_PERSONA_PHASE_QUIESCE:
        step = USB_PERSONA_STEP_STOP_SUBMISSIONS;
        break;
    case USB_PERSONA_PHASE_DISCONNECT:
        step = USB_PERSONA_STEP_PHY_DISCONNECT;
        break;
    case USB_PERSONA_PHASE_DEINIT:
        step = USB_PERSONA_STEP_USBD_DEINIT;
        break;
    case USB_PERSONA_PHASE_RESET_APP:
        step = USB_PERSONA_STEP_RESET_APP_STATE;
        break;
    case USB_PERSONA_PHASE_REGISTER:
        step = USB_PERSONA_STEP_REGISTER_DESCRIPTORS;
        break;
    case USB_PERSONA_PHASE_INIT:
        step = USB_PERSONA_STEP_USBD_INIT;
        break;
    case USB_PERSONA_PHASE_CONNECT:
        step = USB_PERSONA_STEP_PHY_CONNECT;
        break;
    default:
        return USB_PERSONA_STEP_NONE;
    }

    manager->step_in_flight = true;
    return step;
}

bool usb_persona_notify_quiesced(usb_persona_manager_t *manager)
{
    if (manager == 0 || manager->phase != USB_PERSONA_PHASE_QUIESCE ||
        !manager->step_in_flight)
        return false;

    manager->quiesce_confirmed = true;
    return true;
}

bool usb_persona_complete_step(usb_persona_manager_t *manager,
                               usb_persona_step_t step, bool success)
{
    usb_persona_step_t expected;

    if (manager == 0 || !manager->step_in_flight)
        return false;

    /* Map the current phase to the only operation that may complete it. */
    switch (manager->phase) {
    case USB_PERSONA_PHASE_QUIESCE:
        expected = USB_PERSONA_STEP_STOP_SUBMISSIONS;
        break;
    case USB_PERSONA_PHASE_DISCONNECT:
        expected = USB_PERSONA_STEP_PHY_DISCONNECT;
        break;
    case USB_PERSONA_PHASE_DEINIT:
        expected = USB_PERSONA_STEP_USBD_DEINIT;
        break;
    case USB_PERSONA_PHASE_RESET_APP:
        expected = USB_PERSONA_STEP_RESET_APP_STATE;
        break;
    case USB_PERSONA_PHASE_REGISTER:
        expected = USB_PERSONA_STEP_REGISTER_DESCRIPTORS;
        break;
    case USB_PERSONA_PHASE_INIT:
        expected = USB_PERSONA_STEP_USBD_INIT;
        break;
    case USB_PERSONA_PHASE_CONNECT:
        expected = USB_PERSONA_STEP_PHY_CONNECT;
        break;
    default:
        return false;
    }

    if (step != expected)
        return false;

    /* A successful STOP_SUBMISSIONS result is only valid after the runtime
     * has observed usb_gamepad_is_quiesced() == true. */
    if (step == USB_PERSONA_STEP_STOP_SUBMISSIONS && success &&
        !manager->quiesce_confirmed)
        return false;

    manager->step_in_flight = false;
    if (!success) {
        manager->phase = USB_PERSONA_PHASE_FAILED;
        manager->active = USB_PERSONA_NONE;
        manager->submissions_allowed = false;
        return true;
    }

    switch (manager->phase) {
    case USB_PERSONA_PHASE_QUIESCE:
        manager->phase = USB_PERSONA_PHASE_DISCONNECT;
        break;
    case USB_PERSONA_PHASE_DISCONNECT:
        manager->phase = USB_PERSONA_PHASE_WAIT_DETACH;
        break;
    case USB_PERSONA_PHASE_DEINIT:
        manager->phase = USB_PERSONA_PHASE_RESET_APP;
        break;
    case USB_PERSONA_PHASE_RESET_APP:
        manager->phase = USB_PERSONA_PHASE_REGISTER;
        break;
    case USB_PERSONA_PHASE_REGISTER:
        manager->phase = USB_PERSONA_PHASE_INIT;
        break;
    case USB_PERSONA_PHASE_INIT:
        manager->phase = USB_PERSONA_PHASE_CONNECT;
        break;
    case USB_PERSONA_PHASE_CONNECT:
        manager->phase = USB_PERSONA_PHASE_WAIT_CONFIGURED;
        break;
    default:
        return false;
    }
    return true;
}

bool usb_persona_notify_detached(usb_persona_manager_t *manager)
{
    if (manager == 0 || manager->phase != USB_PERSONA_PHASE_WAIT_DETACH ||
        manager->step_in_flight)
        return false;

    manager->phase = USB_PERSONA_PHASE_DEINIT;
    return true;
}

bool usb_persona_notify_configured(usb_persona_manager_t *manager)
{
    if (manager == 0 ||
        manager->phase != USB_PERSONA_PHASE_WAIT_CONFIGURED ||
        manager->step_in_flight)
        return false;

    manager->active = manager->target;
    manager->target = USB_PERSONA_NONE;
    manager->phase = USB_PERSONA_PHASE_ACTIVE;
    manager->submissions_allowed = true;
    return true;
}

bool usb_persona_is_ready(const usb_persona_manager_t *manager)
{
    return manager != 0 && manager->phase == USB_PERSONA_PHASE_ACTIVE &&
           manager->submissions_allowed && persona_valid(manager->active);
}
