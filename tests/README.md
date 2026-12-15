# Host-side protocol, detection, and transaction tests

These tests exercise isolated modules without the BL616 SDK.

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

cc -std=c11 -Wall -Wextra -Werror -Isrc \
  tests/test_feature_transaction.c src/feature_transaction.c \
  -o /tmp/test_feature_transaction
/tmp/test_feature_transaction
```

The DS4 protocol tests cover output report layout and CRC, neutral-input boundaries,
and BT-to-USB calibration byte ordering.

The controller detection tests cover DS4 report IDs 0x11..0x19 (including the
0xC0 0x00 BT header), DS5 report ID 0x31, minimum report lengths, and rejection
of malformed or unknown reports. This classifier does not infer a controller
from HID handshake errors and does not distinguish DualSense Edge; Edge must be
confirmed independently by validating Feature Report 0x70.

The Feature Report validation tests cover the incoming DATA|FEATURE CRC32 rule\n(seed 0xA3, Report ID included, trailing little-endian CRC), exact DS4/DS5\nreport lengths, generic CRC validation when a report length is not yet known,\nand malformed ID/length/CRC rejection.\n\nThe feature transaction tests cover single-outstanding-request semantics,
report-ID matching, report-specific HIDP HANDSHAKE status handling (INVALID_ID
is tolerated only for the DS5 Edge probe Report ID 0x70), submission/response
retry budgets, timeout handling, and 32-bit tick wraparound. The tracker is
wired into the existing DS5 Bluetooth handshake path; DS4 family probing and
DS4 input/output routing are not yet implemented.

These host tests do not validate Bluetooth transport, USB enumeration, audio,
or hardware timing.


The DS4 USB configuration builder test checks the assembled stock DS4 v2
composite configuration tree: 184-byte UAC descriptor block, gamepad interface
3, 507-byte HID report descriptor declaration, endpoint 0x84, total length,
and invalid-capacity handling. The builder is a pure descriptor-construction
module; it is not yet wired into usb_gamepad_register(), and does not enable
the DS4 persona or implement its UAC runtime.
