#include "usb_ep_cancel_witness.h"

#include <assert.h>
#include <stdio.h>

static void test_begin_and_clean_pass_settles(void)
{
    usb_ep_cancel_witness_t w = {0};
    usb_ep_cancel_counters_t c = {0};

    usb_ep_cancel_begin(&w, 1000);
    assert(w.state == USB_EP_CANCEL_PENDING);
    assert(w.since_us == 1000);
    assert(usb_ep_cancel_witness_step(&w, &c, false) == USB_EP_WITNESS_SETTLED);
    assert(w.state == USB_EP_CANCEL_SETTLED);
    assert(c.stale_drop == 0);
}

static void test_late_completion_keeps_pending_until_clean_pass(void)
{
    usb_ep_cancel_witness_t w = {0};
    usb_ep_cancel_counters_t c = {0};

    usb_ep_cancel_begin(&w, 500);
    assert(usb_ep_cancel_witness_step(&w, &c, true) == USB_EP_WITNESS_PENDING);
    assert(w.state == USB_EP_CANCEL_PENDING);
    assert(c.stale_drop == 1);
    assert(usb_ep_cancel_witness_step(&w, &c, true) == USB_EP_WITNESS_PENDING);
    assert(c.stale_drop == 2);
    assert(usb_ep_cancel_witness_step(&w, &c, false) == USB_EP_WITNESS_SETTLED);
    assert(w.state == USB_EP_CANCEL_SETTLED);
}

static void test_timeout_is_diagnostic_not_settlement(void)
{
    usb_ep_cancel_witness_t w = {0};
    usb_ep_cancel_counters_t c = {0};

    usb_ep_cancel_begin(&w, 100);
    assert(!usb_ep_cancel_witness_timeout(&w, &c, 100 + USB_EP_CANCEL_WITNESS_TIMEOUT_US - 1));
    assert(usb_ep_cancel_witness_timeout(&w, &c, 100 + USB_EP_CANCEL_WITNESS_TIMEOUT_US));
    assert(w.state == USB_EP_CANCEL_PENDING);
    assert(c.witness_timeout == 1);
    assert(usb_ep_cancel_witness_timeout(&w, &c, 100 + 2 * USB_EP_CANCEL_WITNESS_TIMEOUT_US));
    assert(c.witness_timeout == 1);
    assert(usb_ep_cancel_witness_step(&w, &c, false) == USB_EP_WITNESS_SETTLED);
    assert(!usb_ep_cancel_witness_timeout(&w, &c, 100 + 3 * USB_EP_CANCEL_WITNESS_TIMEOUT_US));
}

static void test_clear_and_null_are_safe(void)
{
    usb_ep_cancel_witness_t w = {0};
    usb_ep_cancel_counters_t c = {0};

    usb_ep_cancel_begin(&w, 0);
    usb_ep_cancel_clear(&w);
    assert(w.state == USB_EP_CANCEL_NONE);
    assert(w.timeout_counted == 0);
    assert(w.since_us == 0);
    assert(usb_ep_cancel_witness_step(&w, &c, true) == USB_EP_WITNESS_IDLE);
    assert(!usb_ep_cancel_witness_timeout(&w, &c, UINT64_MAX));
    usb_ep_cancel_begin(NULL, 1);
    usb_ep_cancel_clear(NULL);
    assert(usb_ep_cancel_witness_step(NULL, &c, false) == USB_EP_WITNESS_IDLE);
    assert(!usb_ep_cancel_witness_timeout(NULL, &c, 1));
}

int main(void)
{
    test_begin_and_clean_pass_settles();
    test_late_completion_keeps_pending_until_clean_pass();
    test_timeout_is_diagnostic_not_settlement();
    test_clear_and_null_are_safe();
    puts("USB endpoint cancel witness tests passed");
    return 0;
}
