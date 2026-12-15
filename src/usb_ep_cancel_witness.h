/*
 * usb_ep_cancel_witness.h - host-testable endpoint cancellation witness.
 *
 * This is the policy layer for the BL616/BL618 USB V2 SDK port. It deliberately
 * does not infer hardware quiescence from elapsed time: only a clean hardware
 * observation may move PENDING to SETTLED. The driver supplies completion-bit
 * observations from the VDMA interrupt path.
 */
#ifndef USB_EP_CANCEL_WITNESS_H
#define USB_EP_CANCEL_WITNESS_H

#include <stdbool.h>
#include <stdint.h>

#define USB_EP_CANCEL_WITNESS_TIMEOUT_US 20000ULL

typedef enum {
    USB_EP_CANCEL_NONE = 0,
    USB_EP_CANCEL_PENDING,
    USB_EP_CANCEL_SETTLED,
} usb_ep_cancel_state_t;

typedef enum {
    USB_EP_WITNESS_IDLE = 0,
    USB_EP_WITNESS_PENDING,
    USB_EP_WITNESS_SETTLED,
} usb_ep_witness_result_t;

typedef struct {
    uint8_t state;
    uint8_t timeout_counted;
    uint64_t since_us;
} usb_ep_cancel_witness_t;

typedef struct {
    uint32_t stale_drop;
    uint32_t witness_timeout;
} usb_ep_cancel_counters_t;

static inline void usb_ep_cancel_begin(usb_ep_cancel_witness_t *w,
                                       uint64_t now_us)
{
    if (!w) {
        return;
    }
    w->state = USB_EP_CANCEL_PENDING;
    w->timeout_counted = 0;
    w->since_us = now_us;
}

static inline void usb_ep_cancel_clear(usb_ep_cancel_witness_t *w)
{
    if (!w) {
        return;
    }
    w->state = USB_EP_CANCEL_NONE;
    w->timeout_counted = 0;
    w->since_us = 0;
}

/*
 * Advance from one G3 completion-bit sample taken before the interrupt group
 * is cleared. A late completion is stale and keeps the witness pending. Only
 * a clean pass settles it.
 */
static inline usb_ep_witness_result_t
usb_ep_cancel_witness_step(usb_ep_cancel_witness_t *w,
                           usb_ep_cancel_counters_t *cnt,
                           bool completion_in_pass)
{
    if (!w || w->state != USB_EP_CANCEL_PENDING) {
        return USB_EP_WITNESS_IDLE;
    }
    if (completion_in_pass) {
        if (cnt) {
            cnt->stale_drop++;
        }
        return USB_EP_WITNESS_PENDING;
    }
    w->state = USB_EP_CANCEL_SETTLED;
    return USB_EP_WITNESS_SETTLED;
}

/*
 * Timeout is diagnostic only. It never changes PENDING to SETTLED and never
 * fabricates a completion; callers must remain fail-closed until hardware
 * supplies a clean witness.
 */
static inline bool
usb_ep_cancel_witness_timeout(usb_ep_cancel_witness_t *w,
                              usb_ep_cancel_counters_t *cnt,
                              uint64_t now_us)
{
    if (!w || w->state != USB_EP_CANCEL_PENDING) {
        return false;
    }
    if ((now_us - w->since_us) < USB_EP_CANCEL_WITNESS_TIMEOUT_US) {
        return false;
    }
    if (!w->timeout_counted) {
        w->timeout_counted = 1;
        if (cnt) {
            cnt->witness_timeout++;
        }
    }
    return true;
}

#endif /* USB_EP_CANCEL_WITNESS_H */
