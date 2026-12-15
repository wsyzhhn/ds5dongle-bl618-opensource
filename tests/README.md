# Host-side protocol and detection tests

These tests exercise isolated protocol/detection modules without the BL616 SDK.

Run locally from the repository root:

```sh
cc -std=c11 -Wall -Wextra -Werror -Isrc \
  tests/test_ds4_protocol.c src/ds4_protocol.c \
  -o /tmp/test_ds4_protocol
/tmp/test_ds4_protocol

cc -std=c11 -Wall -Wextra -Werror -Isrc \
  tests/test_controller_detect.c src/controller_detect.c \
  -o /tmp/test_controller_detect
/tmp/test_controller_detect
```

The DS4 protocol tests cover output report layout and CRC, neutral-input boundaries,
and BT-to-USB calibration byte ordering.

The controller detection tests cover DS4 report IDs 0x11..0x19 (including the
0xC0 0x00 BT header), DS5 report ID 0x31, minimum report lengths, and rejection
of malformed or unknown reports. This classifier does not infer a controller
from HID handshake errors and does not distinguish DualSense Edge; Edge must be
confirmed independently by validating Feature Report 0x70.

The feature transaction tests cover one-outstanding-request semantics, report-ID matching,\nHIDP HANDSHAKE correlation, send/response retry budgets, timeout handling, and\n32-bit tick wraparound. This module is a tested building block; it is not yet\nwired into the live Bluetooth host callback.\n\nThese host tests do not validate Bluetooth transport, USB enumeration, audio,\nor hardware timing.
