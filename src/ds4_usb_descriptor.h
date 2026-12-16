#ifndef DS4_USB_DESCRIPTOR_H
#define DS4_USB_DESCRIPTOR_H

#include <stddef.h>
#include <stdint.h>

/*
 * Build the stock DS4 v2 composite configuration:
 * Audio Control + speaker stream + microphone stream + gamepad HID.
 *
 * The audio and HID class descriptors are the immutable, host-tested
 * captures in ds4_usb_audio_desc.h and ds4_hid_desc.h. This helper only
 * assembles the configuration tree; it does not register CherryUSB
 * interfaces or claim that the DS4 runtime is enabled.
 *
 * Returns the descriptor length, or 0 for invalid arguments/capacity.
 * gamepad_interval is the USB bInterval value for endpoint 0x84.
 */
size_t ds4_usb_build_config_descriptor(uint8_t *dst, size_t capacity,
                                       uint8_t gamepad_interval);

/* Audio-free DS4 HID configuration: one interface, one interrupt IN EP. */
size_t ds4_usb_build_hid_only_config_descriptor(uint8_t *dst,
                                                size_t capacity,
                                                uint8_t gamepad_interval);

#endif
