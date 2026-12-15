#include "usb_persona.h"

#include <assert.h>
#include <stdio.h>

static void run_step(usb_persona_manager_t *m, usb_persona_step_t expected)
{
    usb_persona_step_t step = usb_persona_next_step(m);
    assert(step == expected);
    assert(usb_persona_next_step(m) == USB_PERSONA_STEP_NONE);
    if (step == USB_PERSONA_STEP_STOP_SUBMISSIONS) {
        assert(!usb_persona_complete_step(m, step, true));
        assert(m->phase == USB_PERSONA_PHASE_QUIESCE);
        assert(usb_persona_notify_quiesced(m));
    }
    assert(usb_persona_complete_step(m, step, true));
}

static void test_full_switch_waits_for_real_bus_events(void)
{
    usb_persona_manager_t m;
    usb_persona_init(&m, USB_PERSONA_DS5);
    assert(usb_persona_is_ready(&m));
    assert(usb_persona_request(&m, USB_PERSONA_DS4));
    assert(!usb_persona_is_ready(&m));

    run_step(&m, USB_PERSONA_STEP_STOP_SUBMISSIONS);
    run_step(&m, USB_PERSONA_STEP_PHY_DISCONNECT);
    assert(m.phase == USB_PERSONA_PHASE_WAIT_DETACH);
    assert(usb_persona_next_step(&m) == USB_PERSONA_STEP_NONE);
    assert(!usb_persona_notify_configured(&m));
    assert(usb_persona_notify_detached(&m));

    run_step(&m, USB_PERSONA_STEP_USBD_DEINIT);
    run_step(&m, USB_PERSONA_STEP_RESET_APP_STATE);
    run_step(&m, USB_PERSONA_STEP_REGISTER_DESCRIPTORS);
    run_step(&m, USB_PERSONA_STEP_USBD_INIT);
    run_step(&m, USB_PERSONA_STEP_PHY_CONNECT);
    assert(m.phase == USB_PERSONA_PHASE_WAIT_CONFIGURED);
    assert(!usb_persona_is_ready(&m));
    assert(!usb_persona_notify_detached(&m));
    assert(usb_persona_notify_configured(&m));
    assert(m.active == USB_PERSONA_DS4);
    assert(usb_persona_is_ready(&m));
}

static void test_fail_closed_and_explicit_retry(void)
{
    usb_persona_manager_t m;
    usb_persona_init(&m, USB_PERSONA_DS5_EDGE);
    assert(usb_persona_request(&m, USB_PERSONA_DS5));
    run_step(&m, USB_PERSONA_STEP_STOP_SUBMISSIONS);

    usb_persona_step_t step = usb_persona_next_step(&m);
    assert(step == USB_PERSONA_STEP_PHY_DISCONNECT);
    assert(usb_persona_complete_step(&m, step, false));
    assert(m.phase == USB_PERSONA_PHASE_FAILED);
    assert(m.active == USB_PERSONA_NONE);
    assert(!usb_persona_is_ready(&m));

    assert(usb_persona_request(&m, USB_PERSONA_DS5));
    assert(!usb_persona_is_ready(&m));
    run_step(&m, USB_PERSONA_STEP_STOP_SUBMISSIONS);
}

static void test_rejects_invalid_or_overlapping_requests(void)
{
    usb_persona_manager_t m;
    usb_persona_init(&m, USB_PERSONA_NONE);
    assert(!usb_persona_request(&m, USB_PERSONA_NONE));
    assert(usb_persona_request(&m, USB_PERSONA_DS5_EDGE));
    assert(!usb_persona_request(&m, USB_PERSONA_DS4));

    usb_persona_step_t step = usb_persona_next_step(&m);
    assert(step == USB_PERSONA_STEP_STOP_SUBMISSIONS);
    assert(!usb_persona_complete_step(&m, USB_PERSONA_STEP_PHY_DISCONNECT,
                                      true));
    assert(!usb_persona_complete_step(&m, step, true));
    assert(usb_persona_notify_quiesced(&m));
    assert(usb_persona_complete_step(&m, step, true));
    assert(usb_persona_request(&m, USB_PERSONA_DS4) == false);
}

static void test_same_active_persona_is_noop(void)
{
    usb_persona_manager_t m;
    usb_persona_init(&m, USB_PERSONA_DS4);
    assert(usb_persona_request(&m, USB_PERSONA_DS4));
    assert(usb_persona_is_ready(&m));
    assert(usb_persona_next_step(&m) == USB_PERSONA_STEP_NONE);
}

int main(void)
{
    test_full_switch_waits_for_real_bus_events();
    test_fail_closed_and_explicit_retry();
    test_rejects_invalid_or_overlapping_requests();
    test_same_active_persona_is_noop();
    puts("USB persona lifecycle tests: OK");
    return 0;
}
