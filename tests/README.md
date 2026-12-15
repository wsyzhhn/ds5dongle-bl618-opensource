# Host-side protocol tests

These tests exercise the isolated DS4 protocol module without the BL616 SDK.

Run locally from the repository root:

```sh
cc -std=c11 -Wall -Wextra -Werror -Isrc \
  tests/test_ds4_protocol.c src/ds4_protocol.c \
  -o /tmp/test_ds4_protocol
/tmp/test_ds4_protocol
```

The test covers output report layout and CRC, neutral-input boundaries, and BT-to-USB
calibration byte ordering. It does not validate Bluetooth transport, USB enumeration,
audio, or hardware timing.
