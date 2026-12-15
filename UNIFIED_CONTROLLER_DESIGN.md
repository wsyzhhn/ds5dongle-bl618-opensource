# DS4 + DS5 Unified Firmware — Integration Notes

Status: **Integration scaffolding in progress. DS4 protocol-only module, conservative input-report classifier, Feature transaction primitive, incoming Feature CRC validator, and DS4/DS5/Edge probe manager are present. The probe manager is now wired into live Bluetooth Feature GET_REPORT/response handling, including DS4 fallback, DS5 Edge detection, response correlation, CRC/length checks, retries, and reset paths. Until a DS4 USB persona exists, DS4 input is dropped and DS5 output is rejected outside the DS5/Edge CONNECTED state. DS4 USB descriptors/persona switching, DS4 output routing, DS4 audio integration, full firmware build, and hardware validation remain incomplete.**

Working branch: `feature/ds4-ds5-unified`  
Base: DS5 `master` at `f7e36e1fb13151a7e9d376fe2f74f29cca104185`

## Repositories and source-of-truth

- Main application: [wsyzhhn/ds5dongle-bl618-opensource](https://github.com/wsyzhhn/ds5dongle-bl618-opensource)
- DS4 reference implementation: [wsyzhhn/ds4dongle-bl618](https://github.com/wsyzhhn/ds4dongle-bl618)
- DS5 application baseline remains byte-for-byte based on its upstream master at the time this branch was created.
- DS4 remains a separate reference repository. Do not merge its Git history or replace the DS5 application tree wholesale.

## DS4 audio protocol core imported — 2026-12-15

- Imported `ds4_audio_proto.c`, `ds4_audio_proto.h`, and `ds4_audio_proto_port.h` from the DS4 reference project. The core is SDK-independent; its only firmware port dependencies are the IRQ-safe lock, monotonic clock, and descriptor-defined endpoint addresses.
- Added a focused host test for speaker PCM block round-trip, mic ring publication/submission, completion handling, and session-generation rejection after mic close. The workflow builds the imported core with `P0_HOST_TEST` and `-Wall -Wextra -Werror`.
- The protocol core is imported and host-tested, but is not yet added to the firmware target or connected to the DS4 UAC1 adapter, SBC tasks, or BT audio report routing.

## DS4 USB descriptor assets imported — 2026-12-15

- Imported the reference project's 507-byte DS4 v2 HID report descriptor into `src/ds4_hid_desc.h` without modifying its bytes.
- Imported the 184-byte DS4 UAC1 function descriptor into `src/ds4_usb_audio_desc.h`. It preserves the DS4 endpoint topology: speaker ISO OUT `0x01` at 132 bytes and microphone ISO IN `0x82` at 34 bytes; the DS4 gamepad interrupt IN endpoint remains `0x84`.
- Added a host test that pins the HID descriptor's 507-byte FNV-1a fingerprint and validates the audio descriptor size, endpoint addresses, and maximum packet sizes. The latest host CI run passed.
- These are verified descriptor assets only. They are not yet selected by the runtime persona manager, and the DS4 UAC1 adapter/session core has not yet been ported into the unified runtime.

## Confirmed application-level differences

| Area | DS5 baseline | DS4 reference | Integration consequence |
|---|---|---|---|
| Bluetooth input | DS5 report 0x31 and DS5 payload/CRC | DS4 report 0x11 and DS4 payload/CRC | Keep independent protocol parsers and report sizes. |
| USB gamepad | DualSense / Edge HID descriptors and DS5 output path | 507-byte DS4 HID descriptor and DS4 output path | Persona selection must select the complete descriptor and report handling, not only VID/PID. |
| USB audio | UAC1 4-channel 48 kHz OUT + 2-channel 48 kHz IN; Opus path | DS4 UAC1 audio endpoints and SBC path | Keep independent audio class descriptors, endpoints, codecs, and task lifecycles. |
| Main orchestration | DS5 state, Edge mode, Opus tasks, USB wake | DS4 state, SBC tasks, speaker recovery and owned PHY transitions | Introduce a controller-neutral manager; do not transplant either main.c wholesale. |
| Build | External sqlCRT Bouffalo SDK fork | Vendored patched Bouffalo SDK | SDK compatibility must be audited before choosing a single base. |


### Live Bluetooth probe integration — 2026-12-15

- `l2cap_intr_connected()` now starts `controller_manager_start()` and sends the manager-selected first Feature GET_REPORT. The legacy fixed DS5-only request array and its stale index/count bookkeeping have been removed.
- Each Feature DATA response must first match the outstanding `feature_transaction`, then pass the manager-selected exact-length policy and incoming CRC validation, before it is cached or advances the probe.
- A correlated `INVALID_ID` is passed to the manager. Only the initial DS5 `0x09` request may branch into the DS4 candidate sequence; only DS5 `0x70` may finish as non-Edge DS5.
- Timeout and local-send retries now resend the current transaction's Report ID. Manager and transaction state are reset on control-channel teardown, ACL disconnect, force disconnect, controller switch, and bond clear.
- DS4 reaches a distinct `BT_HID_STATE_DS4_READY`; main application handling explicitly leaves DS5 forwarding disabled. The Bluetooth interrupt callback drops input unless the state is DS5/Edge `CONNECTED`, and the existing DS5 output API refuses sends outside that state.
- Host CI validates the pure manager/transaction/protocol modules, but does not compile the Bouffalo SDK-dependent `bt_hid_host.c` or `main.c`. A complete firmware build and hardware test are still required.

## DS5 SDK deinit implementation audit — 2026-12-15

Inspection of the pinned sqlCRT/bouffalo_sdk CherryUSB core and BL616/BL618 USB device driver adds an important constraint:

- **Correction to the earlier note:** in the pinned sqlCRT CherryUSB core, `usbd_deinitialize()` calls the application `USBD_EVENT_DEINIT` callback, then class-driver DEINIT notifications, and only then `usb_dc_deinit()`. The callbacks do run before DC shutdown. However, their generic ordering does not itself prove that every application-owned producer has stopped or that all asynchronous transfers have completed; the explicit application quiesce barrier remains required.
- The BL616/BL618 USB V2 `usb_dc_deinit()` disables the controller's global interrupt and asserts PHY UNPLUG. It does not iterate endpoints, cancel individual VDMA jobs, or emit per-transfer completion callbacks. Do not wait for ordinary completion callbacks after this function returns.
- V2 `usbd_ep_start_write()` / `usbd_ep_start_read()` set the endpoint `ep_active` flag before starting VDMA. Completion handling dispatches CherryUSB callbacks. The application quiesce barrier must therefore reach zero outstanding tracked transfers while the controller and its global interrupt are still active.
- V2 `usb_dc_init()` performs PHY/controller initialization, a controller soft reset, interrupt/FIFO setup, clears selected pending interrupt groups, and re-enables global interrupts. It does **not** explicitly clear the software `g_bl_udc` endpoint-state structure in the init function. The USB bus-reset IRQ path does clear `g_bl_udc` before calling CherryUSB's reset handler. This means reinitialization depends on the reset/reenumeration path reaching the expected bus-reset handling; the app must not assume deinit alone clears stale endpoint state.
- CherryUSB `usbd_desc_register()` zeroes the per-bus `g_usbd_core` registration state; subsequent `usbd_add_interface()` / `usbd_add_endpoint()` calls rebuild it. This is a viable core-registration reset mechanism, but it does not reset every class module's static data, app queues, audio semaphores, DMA buffers, or codec tasks. Those remain application/class responsibilities.
- The BL616 legacy USB V1 implementation is materially different: its `usbd_ep_close()` is a no-op, deinit disables USB and clears the transceiver enumeration bit, and it has no V2 VDMA `ep_active` lifecycle. The unified firmware target must select and audit the correct controller implementation for each board rather than generalize V2 conclusions to V1.

**Ordering requirement:** stop producers and drain every tracked transfer first; then soft-disconnect PHY and wait for host detach; then run `usbd_deinitialize()` (allowing its DEINIT callbacks to perform class cleanup before DC shutdown); reset application-owned class/audio state; register the new persona descriptors/interfaces/endpoints; call `usbd_initialize()` (the pinned BL616/BL618 USB V2 driver reconnects PHY inside `usb_dc_init()`); and wait for a real CONFIGURED event before enabling persona data forwarding.

## DS5 USB producer quiesce and transfer drain — 2026-12-15

- Added usb_gamepad_begin_quiesce() / usb_gamepad_is_quiesced() as a task-context shutdown barrier. Beginning quiesce rejects new gamepad, keyboard, consumer, mouse, HID GET_REPORT and SET_REPORT work; clears the pending input snapshot and deferred Feature request; and flushes queued old-persona Feature writes.
- Added explicit tracking for the DS5 UAC ISO OUT read and ISO IN microphone write. An IRQ-masked reservation claims each pending flag before submitting the endpoint transfer; the matching completion callback or a synchronous submission failure releases the flag.
- UAC quiesce closes a separate class-level stream-open gate under the same IRQ mask used by endpoint submission reservations before clearing speaker/microphone active state. `usbd_audio_open()` checks the gate before and after publishing active state, so a late SET_INTERFACE cannot restart the DS5 audio producer during persona teardown. `usb_audio_register()` reopens that gate only when the next persona's USB interfaces are being registered after teardown.
- usb_audio_quiesce() stops speaker/microphone producers while retaining in-flight flags. usb_gamepad_is_quiesced() remains false until HID IN, keyboard IN, speaker ISO OUT and microphone ISO IN submissions have all retired. HID submission reservations and the quiesce gate share the BL IRQ mask, so a producer cannot pass the gate after teardown has closed it.
- This is intentionally fail-closed: if the SDK/driver drops a completion callback or cannot prove endpoint retirement, the caller must not deinitialize USB. No forced timeout-clear is provided, because that would turn an unknown DMA/endpoint state into a false safe result.
- The generic persona state machine now refuses to complete `STOP_SUBMISSIONS` successfully until its caller explicitly reports `usb_persona_notify_quiesced()`. Runtime integration must call that only after `usb_gamepad_is_quiesced()` returns true. Host tests verify that an early successful completion is rejected.
- The barrier checks HID IN, keyboard IN, DS5 speaker ISO OUT, microphone ISO IN, and CherryUSB EP0's public state (`usbd_get_ep0_next_state() == USBD_EP0_STATE_SETUP`). EP0 is owned by CherryUSB, so this state check is an additional idle-phase guard, not a proof against a new host SETUP packet racing with the final check; a controller-level admission/cancellation mechanism is still needed for a fully atomic teardown guarantee.
- During quiesce, HID busy flags are no longer cleared by CONFIGURED/RESET/SUSPEND/RESUME notifications, and the keyboard endpoint's normal 20 ms recovery timeout is disabled. Those events are not per-transfer completion callbacks. A missing callback therefore leaves the barrier closed instead of manufacturing a false drain result.
- The DS5 audio barrier also waits for the task-owned PCM reader to finish copying; mic-ring writes are serialized against mic stop, and the ring is reset on the next interface open rather than while an old ISO transfer may still be reading it. It tracks the application-visible HID IN and DS5 audio endpoint submissions; it does not replace an SDK endpoint-cancel completion witness and does not prove CherryUSB static class state can be safely re-registered.

## USB re-enumeration findings

1. The DS5 USB layer currently calls `usbd_desc_register()`, registers audio/HID interfaces and endpoints, and calls `usbd_initialize()` from `usb_gamepad_init()`. Its current runtime soft-connect/disconnect only toggles the BL616 PHY UNPLUG bit; that does **not** rebuild descriptors or interface registrations.
2. The DS5 SDK fork exposes `usbd_deinitialize(uint8_t busid)`. Its implementation calls `usb_dc_deinit()` and then emits `USBD_EVENT_DEINIT` notifications.
3. In CherryUSB, `usbd_desc_register()` clears the per-bus `g_usbd_core` state before installing the descriptor pointer; `usbd_add_interface()` and `usbd_add_endpoint()` then rebuild the registration tables. This makes a full teardown/re-registration path plausible, but does not by itself prove that every class driver's static state and every BL616 endpoint/FIFO transfer is safely retired.
4. The DS4 vendored SDK has a different deinit notification order (class/application DEINIT notifications before `usb_dc_deinit()`) and additional USB controller / CherryUSB hardening. The two SDKs are not interchangeable without a targeted diff and lifecycle audit.
5. Therefore the planned persona switch is: stop new HID/audio submissions -> soft-disconnect PHY -> wait for host detach and outstanding transfers to retire -> deinitialize CherryUSB/DC -> reset application-owned class/audio state -> register the selected persona descriptors/interfaces/endpoints -> initialize CherryUSB/DC -> reconnect PHY -> wait for CONFIGURED before enabling data forwarding.

**Do not implement persona switching by changing PID alone.** The DS4, DS5 and Edge report descriptors, report IDs, report lengths, audio interfaces and endpoint layouts differ.

## SDK decision gate

- DS5 README requires the sqlCRT SDK fork; it contains DS5-required BT HID buffer-pool and USB Audio request handling changes.
- DS4 vendor documentation records a patched SDK based on upstream `42c20811` plus local commit `ec8c6e9d`, including USB endpoint cancel/completion hardening, CherryUSB SET_INTERFACE handling, UAC request length validation, and BT TX/L2CAP ownership fixes.
- The DS4 vendor's CherryUSB core and BL616 USB driver have material changes compared with the DS5 SDK files already inspected.
- Do not copy the entire DS4 SDK over the DS5 SDK. First compare the exact SDK base revisions and port only the required patches, preserving DS5-specific changes. The reverse choice (DS4 vendor as the base) also requires proving it contains all DS5-required SDK changes.

## USB persona lifecycle abstraction — 2026-12-15

- [x] Added SDK-free `usb_persona.c/.h` with explicit DS4, DS5 and DS5 Edge identities and a serialized switch sequence: stop submissions → PHY disconnect → wait for host detach → CherryUSB/DC deinit → reset app-owned state → register the selected descriptors → initialize USB → PHY reconnect → wait for host CONFIGURED.
- [x] The manager disables persona-specific submissions from the moment a switch is requested and only publishes the new active persona after the CONFIGURED event. Any failed synchronous step enters a fail-closed state with no active persona.
- [x] Added host tests for the complete DS5→DS4 path, asynchronous detach/configured gates, overlapping request rejection, mismatched completion rejection, same-persona no-op, and fail-closed behavior.
- [ ] This is a tested lifecycle state machine only. It is not yet called by `usb_gamepad.c` or `main.c`; actual USB teardown/re-registration, timeout handling, endpoint cancellation and class/audio cleanup remain unimplemented pending SDK lifecycle verification.

## Planned implementation sequence

### Phase 0 — audit (current)
- [x] Create isolated integration branch.
- [x] Inventory application source files and build definitions.
- [x] Confirm CherryUSB has a deinitialize API in the DS5 SDK.
- [ ] Compare DS5 SDK fork against DS4 vendored SDK at file/patch level.
- [ ] Audit class INIT/DEINIT callbacks, audio globals, endpoint cancellation, and controller USB DC init/deinit.
- [x] Confirm that DS5 handshake INVALID_ID is not a safe generic model discriminator; input report IDs provide the first reliable DS4/DS5 split.
- [ ] Verify DS5 Edge Feature Report 0x70 response length, CRC, and semantics before using it as an Edge discriminator.

### Phase 1 — USB lifecycle abstraction
- Add a single USB persona owner that serializes teardown/rebuild/reconnect.
- Make USB init return and propagate errors; do not publish a persona until enumeration is confirmed.
- Ensure a generation/token prevents stale audio/HID callbacks from the previous persona.
- Add host-visible persona diagnostics (selected type, descriptor PID, configured state, switch count).

### Phase 2 — protocol integration
- Add DS4 protocol, output, descriptor and audio modules without changing DS5 behavior.
- Add controller detection state machine with bounded retries/timeouts and explicit UNKNOWN state.
- Keep DS5 Edge detection and profile setup independent from generic DS5 detection.

### Phase 3 — orchestration and tests
- Route input/output/audio to the selected protocol backend.
- Exercise cold boot with no controller, DS4 connect, DS5 connect, Edge connect, disconnect/reconnect, and DS4<->DS5 hot switch.
- Build all supported board targets before producing a release image.

## Acceptance criteria

- Existing DS5 and DS5 Edge behavior remains unchanged when those controllers are selected.
- DS4 enumerates with the expected Sony wired DS4 identity and its original report/audio layouts.
- Switching controller models causes a real host detach/re-enumeration; the host never sees stale descriptors or stale endpoints.
- No USB/audio callback from the previous persona can access buffers or state owned by the new persona.
- No build or hardware test is described as passing until its logs/results are available.


## Bluetooth identification findings

- The DS5 BT host currently requests feature reports in this order: `0x09`, `0x20`, `0x22`, `0x05`, then `0x70`. Its current `check_dse` logic treats a HID `HANDSHAKE_INVALID_ID` as “standard DualSense” whenever the Edge probe is pending. That assumption is unsafe for a mixed DS4/DS5 host because a DS4 can reject DS5-only feature requests before the 0x05 calibration request.
- The DS4 host requests `0x05` (calibration / report-mode switch), then `0xA3`, then `0x06`. The DS4 application accepts BT input report IDs `0x11` through `0x19`; the DS5 application accepts `0x31`.
- This gives a promising discriminator from actual input reports: DS4 `0x11..0x19`, DS5 `0x31`; Edge is a DS5-family controller and is distinguished by the existing successful Feature Report `0x70` probe. The detector must correlate handshake responses with the outstanding GET_REPORT ID, rather than interpreting any INVALID_ID as a DS5 result.
- The existing DS5 `input_cb` path rejects non-DS5-sized reports, so detection must happen in the BT host before protocol-specific parsing. Detection state and the selected controller type must be reset on every disconnect and reconnect.

## Additional lifecycle caveat

- The DS5 SDK's `usbd_deinitialize()` calls `usb_dc_deinit()` before application/class DEINIT notifications. The DS4 vendored SDK calls application/class DEINIT notifications first, then `usb_dc_deinit()`. This ordering difference is material because class/application callbacks may need to retire active endpoint/audio state while the controller driver is still available.
- Both inspected `usbd_audio_init_intf()` implementations republish the UAC version/table/count on every registration. However, application-owned USB audio DMA state, endpoint busy flags, queues and codec tasks are outside CherryUSB's class-global state and must be stopped/reset explicitly before deinit.


## SDK comparison — expanded audit (2026-12-15)

The two SDK trees are not just different copies of the same small patch set:

- DS5's required `sqlCRT/bouffalo_sdk` README pins the project to that fork. Its master is 40 commits ahead of its `v2.3.28` tag (compare base `08b7d542ab7699d6a149da6877b5e009e30146a0`), with 300 changed paths in the compare response.
- Relevant DS5 SDK commits include `7c07c242f9` (register `hid_tx_pool/hid_rx_pool` for BT HID host), `04428daff4` (UAC SET_RES/SET_MIN/SET_MAX handling for Linux), and `3fc56163f6` (L2CAP BR callback send / HCI-ACK flow control). Later commits also tune BR L2CAP timeouts. These are DS5 runtime dependencies and must not be lost.
- The DS4 vendored SDK documents a different lineage: upstream base `42c20811` plus local `ec8c6e9d`, 15 files and +2028/-91. Its local patch set includes endpoint cancellation/witness semantics, a revised BL616 USB ISO/F0 guard, CherryUSB SET_INTERFACE endpoint-set handling, UAC request length validation, and BT conn/L2CAP ownership/nonblocking-send fixes.
- Direct content hashes differ between DS5 SDK master and the DS4 vendored SDK for every high-risk file checked: `bflb_usb_v2.c`, `usbd_core.c/.h`, `usbd_audio.c`, `usb_audio.h`, `conn.c`, `conn_internal.h`, `l2cap.c`, `l2cap_br.c`, and `l2cap_internal.h`. This is not proof that every differing line is a conflict; it is proof that a blind file copy is unsafe.
- Therefore the current integration keeps the DS5 SDK untouched. The DS4 SDK patches are a porting backlog, not yet applied. Each patch must be rebased semantically onto the DS5 fork and checked against DS5's extra HID pools, audio request support, L2CAP callback flow control and timeout changes.

## Code migration status

- [x] Imported the DS4 protocol-only module from the DS4 fork without importing its application orchestration: `src/ds4_protocol.h` and `src/ds4_protocol.c`.
- [x] Added `src/ds4_protocol.c` to the DS5 application's CMake source list.
- [ ] No DS4 Bluetooth callback, USB descriptor, USB audio, codec, or output-report path has been connected yet.
- [ ] No firmware compile has been run. The import is source-level only and must pass the normal BL616 build before it is treated as compile-verified.
- [x] Add host-side protocol tests for DS4 CRC, output report construction, calibration byte reordering, neutral-input boundary cases, and conservative input-report classification before enabling runtime dispatch.

The imported DS4 protocol files retain their original `ds4_*` symbols and `DS4_*` constants, so they do not collide with the existing `ds5_*` API. They are currently compiled but not called; no runtime behavior is intentionally changed by this step.


## Detection-path audit — important correction before implementation

- DS5's `sdp_discover_cb()` only checks whether HID service UUID `0x1124` exists; it does not parse the HID descriptor or Sony product identity.
- `filter_vid` / `filter_pid` are copied from `bt_hid_host_config`, but the inspected DS5 source does not use them to classify the remote controller. The application currently supplies `054C:0CE6`, but this is not a reliable DS4 exclusion mechanism.
- DS5's control-channel handshake currently sends `0x09, 0x20, 0x22, 0x05, 0x70`. Any `HANDSHAKE_INVALID_ID` received while `check_dse` is true immediately marks the controller as standard DualSense and fires CONNECTED. That is unsafe: a DS4 may reject one of the DS5-only requests, and this happens before its first interrupt input report is dispatched to the application.
- DS5's interrupt callback currently forwards all HID input reports to `on_hid_input()`, but the application handler only accepts the DS5 `0x31` layout. DS4 `0x11..0x19` reports would currently be discarded by that handler.
- DS5's main task currently starts with DS5 audio initialized and USB configured as DS5/Edge before a controller is identified. Therefore, simply changing the BT input callback is insufficient: the USB/audio start sequence must become controller-neutral and wait for a confirmed persona, or explicitly retain a safe no-controller persona until identification.

**Implementation consequence:** do not patch only the `INVALID_ID` branch and call it done. The detector needs an explicit outstanding-request ID, bounded response/timeout handling, an UNKNOWN state, and a separate controller-type result delivered before the application enables persona-specific audio/output/USB forwarding. The first DS4/DS5 feature-report discriminator must be verified against exact response lengths and CRC layouts before coding. The current protocol-only import is intentionally not wired into the runtime yet.


## Verification update

- [x] Host-side DS4 protocol unit tests added and executed by GitHub Actions.
- [x] Workflow run `49448904507` completed successfully: host C compilation passed with `-Wall -Wextra -Werror`, and all DS4 protocol assertions passed.
- [ ] Full BL616/BL618 firmware build remains unrun; this CI job does not compile the Bouffalo SDK application or exercise USB/BT hardware.


## Conservative input-report classifier — first implementation step

- [x] Added `controller_detect.c/.h` as a pure classifier that recognizes DS4 from report IDs `0x11..0x19` plus the documented `0xC0 0x00` BT header and 66-byte minimum, and DS5 from report ID `0x31` plus the 78-byte minimum.
- [x] Added host tests for valid DS4/DS5 reports, short reports, malformed DS4 headers, null/empty input, and unknown report IDs.
- [x] Added the classifier to the firmware CMake source list and expanded host CI to compile/run both protocol and detection tests.
- [ ] The classifier is deliberately not yet wired into the live BT callback. Runtime wiring must also defer the DS5 primer, USB persona, and audio startup until a controller type is established; adding a callback alone would leave an unsafe DS5 startup path.
- [ ] DS5 Edge remains a separate refinement: do not label Edge based on report ID 0x31 alone or on an uncorrelated `INVALID_ID`; validate the outstanding Feature Report 0x70 response first.

This is a pure source/test milestone only. It does not change runtime behavior and does not establish that the firmware compiles for BL616/BL618.


## Runtime callback audit — important ordering constraints

The source audit confirms the current DS5 runtime is not safe to reuse unchanged for mixed controllers:

1. `l2cap_intr_connected()` invokes the DS5 primer callback immediately, before the controller type is known. The primer is a DS5 `0x32` extended output report and must not be sent to a DS4.
2. `main.c:on_hid_state(HANDSHAKE)` sends the same DS5 primer again. Both call sites must become persona-gated, not merely the early callback.
3. The current DS5 handshake sequence requests `0x09, 0x20, 0x22, 0x05, 0x70`. It treats any `INVALID_ID` while `check_dse` is set as proof of ordinary DualSense. This is not a valid family discriminator.
4. The DS4 reference's handshake sequence is `0x05, 0xA3, 0x06`; its `0x05` request also switches the controller from minimal input reports to full `0x11` reports. This gives a concrete DS4 initialization dependency, but the two projects' request/response transport semantics still need exact correlation before combining sequences.
5. The BT interrupt callback currently forwards every input report to the DS5-only parser. The new detector must run before persona-specific callbacks, and DS4 packets must be routed to a DS4 path rather than dropped by the DS5 length/parser checks.
6. `usb_task()` initializes the DS5 USB descriptor/persona at boot, before a controller is detected. The final architecture must delay initial USB persona registration or explicitly start in a neutral/dongle persona; a runtime report switch alone is insufficient.

The per-connection detection latch is now implemented and host-tested: it selects the first valid DS4/DS5 input report, rejects contradictory packets without changing the selected type, and resets explicitly for a new connection. It is not yet wired into the Bluetooth callback. No primer, USB, audio, or runtime behavior has been changed in this milestone.

### Next runtime work

- Add request correlation (outstanding Feature Report ID, transaction type, bounded timeout/retry) before treating any feature response or handshake result as evidence.
- Confirm the exact first-input behavior for DS5 when the DS5 primer is withheld; if DS5 requires a primer to emit its identifying input report, identify a safe non-persona-specific bootstrap or use a validated feature response.
- Refactor callbacks so only the confirmed persona receives its primer/output/input/audio callbacks.
- Implement USB lifecycle only after the above bootstrap is proven; preserve the DS5 path as the regression baseline.


### Control-channel correlation audit — classification remains blocked

A focused review of `src/bt_hid_host.c` establishes the following:

- The DS5 host sends GET_REPORT(Feature) PDUs as HIDP `GET_REPORT | FEATURE` followed by the report ID. It currently sends one request at a time.
- A HIDP `HANDSHAKE` response contains only the transaction status nibble; it does **not** echo the requested report ID. Its meaning can only be associated with the sole outstanding request by strict serialization. It is not an independent controller-family signature.
- A HIDP `DATA | FEATURE` response does include a report ID. The current implementation caches it, but advances the handshake sequence for any Feature DATA packet rather than requiring the ID to match the outstanding request.
- The current DS5 sequence is `0x09, 0x20, 0x22, 0x05, 0x70`. Treating an `INVALID_ID` as evidence of ordinary DualSense without proving that the outstanding request was specifically `0x70` is plainly incorrect. Even an `INVALID_ID` associated with `0x70` only means that this report ID was rejected; it does not by itself prove the device is a DS5 rather than a DS4.
- The DS5 main loop has a 10-second overall handshake watchdog, which disconnects if the state remains HANDSHAKE. There is no per-request response deadline/retry correlation in the control-channel handler.

No runtime change was retained from this investigation: a superficially improved `INVALID_ID` check would still risk classifying a DS4 as a non-Edge DS5 or breaking ordinary DS5 connections. The original `src/bt_hid_host.c` behavior is therefore preserved until positive family evidence is defined.

**Required next step:** validate exact BT Feature Report payload lengths, CRC placement/seed, and stable identifying fields for DS4 reports `0x05/0xA3/0x06` and DS5 reports `0x09/0x20/0x22` against the two reference implementations and protocol documentation. Only a validated positive DS4 or DS5 response may select a family. Then implement a single-outstanding-request state machine with a per-request timeout, response-ID matching for DATA packets, and explicit UNKNOWN handling for rejected or malformed responses. The `0x70` probe may refine an already-confirmed DS5 into Edge/non-Edge; it must not establish the DS5 family by itself.


### Feature-report format cross-check

The protocol headers provide useful constants, but not yet enough to make a safe classifier:

- DS4 declares BT Feature Report `0x05` as 36 bytes of calibration plus a 4-byte CRC; `0xA3` is documented as a 45-byte firmware payload; `0x06` is per-unit calibration/serial data.
- DS4's feature CRC seed is `0x2060EFC3`; DS5 declares `DS5_BT_FEATURE_CRC_SEED = 0x53`. The DS4 comment explicitly describes its seed as equivalent to the `0x53` formulation, so the seed notation differs while representing the same protocol initialization.
- DS5 declares feature IDs `0x05`, `0x09`, and `0x20`, with a feature CRC seed of `0x53`. Its local USB fallback comments describe report `0x09` as 20 bytes, `0x20` as 64 bytes, and `0x05` as 41 bytes. These are USB-facing fallback lengths, not yet proven to be the exact Bluetooth response lengths after HIDP framing and CRC handling.
- DS4 starts with a minimal input mode and its `0x05` feature request is also the mode-switch trigger to the full `0x11` input report. Therefore the current input-only classifier cannot be the initial DS4 detector: a DS4 may initially emit report ID `0x01`, which the detector currently does not classify.
- Both host implementations cache Feature DATA as bytes after the HIDP header and report ID, retaining the trailing bytes. Neither cache operation itself proves the report's CRC or semantic validity.

This narrows the safe bootstrap: probe DS4 `0x05` first and validate its exact BT payload size/CRC before treating it as DS4; for DS5, validate a DS5-specific Feature DATA response (candidate IDs `0x09`/`0x20`) using its exact BT framing, length, CRC, and semantic fields. A bare HIDP `HANDSHAKE` status is not positive identity evidence. The precise response lengths and CRC coverage must be confirmed from packet construction/USB forwarding paths or trusted protocol references before implementation.


### DS4 bootstrap and feature-cache audit — 2026-12-15

A direct source-level comparison of the DS4 reference host and USB GET_REPORT path adds two constraints:

- The DS4 host requests Feature IDs `0x05`, `0xA3`, and `0x06`, but its control callback advances the sequence after any HIDP HANDSHAKE or any Feature DATA packet. It does not match a DATA response's report ID to the outstanding request. This is an existing behavior of the reference project, not a safe correlation primitive for the unified host.
- The DS4 USB GET_REPORT handler confirms the cache representation: the cached BT Feature DATA bytes (after the HIDP transaction header and report ID) include a trailing four-byte CRC. For calibration `0x05`, it snapshots the first 36 bytes and converts those bytes to USB report `0x02`; it does not validate the trailing CRC before serving the data. For other reports, it strips four bytes before exposing the payload to USB. The `0xA3` path zero-pads the post-CRC payload to 48 bytes for the USB report.
- The source comments call the DS4 calibration BT report “36B calibration + CRC”; therefore the expected cached BT DATA body is at least 40 bytes for a complete calibration response. The current reference USB path's `snap_len >= 36` check is permissive and must not be copied as an identity-validation rule.
- DS4's `0x05` request is not just metadata retrieval: the reference handshake comment explicitly states that it switches the controller from minimal input report `0x01` to full `0x11` reports. Thus the first DS4 input report may be `0x01`; the existing `0x11..0x19` classifier is only a post-switch confirmation and cannot be the initial DS4 bootstrap discriminator.
- The DS5 host has the same correlation weakness: it advances after any Feature DATA packet without checking that the returned report ID equals the outstanding GET_REPORT ID. Its current Edge branch also treats a generic INVALID_ID during the Edge probe window as proof of ordinary DualSense. That branch remains unsafe and unchanged pending a positive identity proof.

**Implementation gate:** before runtime wiring, define a per-connection single-outstanding GET_REPORT record containing requested report ID, send timestamp/deadline, retry count, and response state. A Feature DATA packet may satisfy it only when its report ID matches. A HANDSHAKE response can be associated only because there is exactly one outstanding request; its status must be interpreted as the result of that request, never as a model signature by itself. DS4 family confirmation must validate the complete `0x05` response (expected length and CRC over the exact DS4 Feature framing) before sending the next DS4 initialization request. DS5 family confirmation likewise requires a validated positive DS5-specific response. Only after family confirmation may the existing `0x70` probe refine DS5 into Edge/non-Edge.

No runtime source was changed in this audit step. In particular, the live Bluetooth callback, primer behavior, USB persona startup, and audio startup remain untouched. The classifier remains intentionally conservative: a DS4 `0x01` packet is UNKNOWN until a validated DS4 bootstrap has been completed.


### DS5 Feature fallback lengths are not BT identity evidence

The DS5 USB HID GET_REPORT fallback in `src/usb_gamepad.c` synthesizes USB-facing reports of 20 bytes for `0x09`, 64 bytes for `0x20`, and 41 bytes for `0x05`. These are descriptor/host-driver-facing fallback lengths used when the Bluetooth cache is empty. They are **not** proof of the Bluetooth HIDP DATA body lengths, CRC coverage, or stable identity fields. Do not reuse them as BT validation constants. The DS4 reference similarly distinguishes cached BT payload (including trailing CRC) from the USB-facing report after CRC removal and, for `0xA3`, zero-padding.

The host test suite now explicitly asserts that input report ID `0x01` remains UNKNOWN. This prevents a future change from silently treating the DS4's possible pre-calibration minimal report as a confirmed DS4 identity.


### DS4 live input and USB exposure audit — 2026-12-15

A further comparison of the DS4 reference's actual interrupt and application callbacks confirms the intended startup boundary:

- DS4 interrupt L2CAP accepts only HIDP `DATA | INPUT` packets and forwards the report bytes after the HIDP header. The application then accepts report IDs `0x11..0x19`, requires the full BT header plus state payload, and drops the possible minimal `0x01` report. This is consistent with treating `0x01` as pre-initialization traffic, not as a usable DS4 input layout.
- DS4's application does not expose its USB persona or mark the controller connected on receipt of the first calibration response. The reference waits until its complete three-request sequence (`0x05`, `0xA3`, `0x06`) finishes and the host state changes to CONNECTED. The state callback then requests USB PHY connect and enables the DS4 audio path.
- Consequently, a unified implementation must not treat successful `0x05` alone as permission to expose USB. It is the prerequisite for full input reports, but firmware/serial feature retrieval and the complete DS4 initialization sequence still need to finish (or be explicitly classified as non-fatal according to verified device behavior).
- The DS4 reference control callback still advances on any HIDP HANDSHAKE and any Feature DATA, without matching DATA report ID to the outstanding request. Its USB startup boundary is useful architectural evidence, but its callback sequencing is not safe to transplant unchanged.
- DS5 differs in a critical way: its current implementation sends the `0x32` primer from the interrupt-channel-connected callback before entering HANDSHAKE, then sends it again from the HANDSHAKE state callback. A unified host must gate both primer paths on a positively confirmed DS5-family controller. DS4 must never receive this DS5-only output report.

**Updated startup invariant:** keep the USB PHY disconnected and all controller-specific audio paths disabled while the type is UNKNOWN or a family handshake is incomplete. Only after the selected family's validated initialization sequence reaches its ready state may the manager request the corresponding USB persona to be exposed. For DS4, the reference's observable ready boundary is completion of all three handshake requests, not merely seeing input report `0x11`.

### Control-channel transaction and timeout audit — 2026-12-15

A focused read of both reference `bt_hid_host.c` implementations and their protocol CRC helpers establishes the following:

- Both projects have exactly one paced handshake sequence and issue the next GET_REPORT only after a control-channel callback. However, neither records the currently outstanding Feature Report ID. Both advance on any HIDP HANDSHAKE, and both advance on any Feature DATA regardless of the DATA report ID.
- Both projects already expose `bt_hid_host_handshake_tick()`, but it is **not** a response timeout. It retries only when `bt_hid_host_get_feature()` failed to submit the PDU and `handshake_send_failed` remains set. Once a GET_REPORT was successfully queued, a controller that never answers can leave the handshake stalled indefinitely. The unified implementation therefore needs a separate response deadline and bounded retry/failure policy; the existing send-failure tick can be reused only for submission retry.
- With one outstanding request, a HIDP HANDSHAKE can be associated with that request. Its status must complete or fail that transaction according to an explicit policy, but must never identify DS4 versus DS5. In particular, `INVALID_ID` for the DS5-only Edge probe is not proof of ordinary DS5 when the peer may be a DS4.
- A Feature DATA response must match the outstanding requested report ID before it is cached as a handshake result or advances the sequence. A mismatched ID must be ignored for transaction purposes and must not refresh the deadline or move the state machine.
- The DS4 protocol CRC helper (`ds4_crc32`) and DS5 helper (`ds5_crc32`) are used by the inspected protocol source to construct outbound Bluetooth reports. The inspected receive/cache paths retain trailing CRC bytes but do not validate them. The presence of a CRC helper and a trailing four-byte field is not evidence that the existing projects have a correct inbound Feature Report validator.
- The local DS4/DS5 `0x53` seed helpers are used when sending SET_REPORT(Feature) packets (the HIDP transaction header is `0x53`). They are not the receive-side CRC seed. The receive-side DATA|FEATURE transaction header is `0xA3`; the Linux PlayStation HID driver independently defines `PS_FEATURE_CRC32_SEED` as `0xA3` and validates the returned report ID plus payload, excluding the trailing four CRC bytes. See the source cross-check below.

**Implementation consequence:** model each request as a transaction with at least `requested_report_id`, `pending`, `send_retry_count`, `response_deadline`, and a terminal result. Distinguish (1) local send failure, (2) matching HIDP HANDSHAKE status, (3) matching Feature DATA, (4) mismatched Feature DATA, and (5) response timeout. Only (3), after report-specific length/CRC/semantic validation, can provide positive family evidence. The timeout must be serviced from task context or a safe periodic callback; it must not be conflated with the existing send-queue retry flag.

No firmware runtime code was changed by this audit. This is deliberate: the source confirms that the existing tick cannot serve as a response timeout, and neither reference implementation currently supplies a verified inbound Feature CRC check to reuse.

**Timeout nuance from `main.c`:** both reference applications also enforce a global 10-second timeout measured from entry into HANDSHAKE; if the whole sequence has not completed, the application disconnects the controller. This is a useful fail-closed watchdog, but it is not a per-request timer: it does not identify which Report ID is pending, does not retry a lost response, and does not distinguish a slow valid response from a dead request. The unified state machine should retain a total handshake watchdog while adding per-request deadlines and bounded retries, so stale/mismatched packets cannot extend the total initialization indefinitely.

### Pure HID Feature transaction primitive added — 2026-12-15

Added `src/feature_transaction.c/.h` as a transport-independent building block for the unified host. It tracks one outstanding Report ID, requires DATA Report ID equality, associates a HIDP HANDSHAKE only with the active request, supports bounded local-send retries and response-timeout retries, and uses wrap-safe 32-bit tick deadlines. A mismatched DATA packet leaves the pending request and its original deadline unchanged.

Host tests cover matching and mismatching DATA, HANDSHAKE correlation without identity inference, local submission retry budget, response timeout retry/failure, tick wraparound, busy-request rejection, and cancellation. The new module is included in the firmware CMake source list and the host CI workflow.

**Scope boundary:** this is currently an isolated tested primitive, not yet connected to `bt_hid_host.c`. The live DS4/DS5 handshake callbacks still have their original weak response correlation until the next integration step. The module also does not decide which HIDP HANDSHAKE status is acceptable, validate any controller-specific Feature payload/CRC, or choose the DS4/DS5 request sequence; those decisions belong in the controller manager after the wire-format evidence is complete.

### DS5 handshake transaction integration and pre-identification output gate — 2026-12-15

The pure transaction tracker is now integrated into the existing DS5 control-channel handshake path:

- The outstanding GET_REPORT Report ID remains active until a matching Feature DATA response or a correlated HIDP HANDSHAKE arrives.
- A Feature DATA packet with a different Report ID is ignored; it is not cached and does not advance the handshake.
- A HIDP `INVALID_ID` is tolerated only when the outstanding request is Report ID `0x70` (the DS5 Edge probe). The same status for `0x09`, `0x20`, `0x22`, or `0x05` aborts the handshake instead of being treated as ordinary DualSense evidence.
- Each successfully submitted GET_REPORT gets a 1-second response deadline and one bounded retry. The existing 10-second total handshake watchdog remains in place. Exhausted send or response retries fail closed by disconnecting.
- The transaction is reset at the beginning of a new handshake and cancelled when the control channel disconnects.

The early DS5 `0x32` primer callback has been removed from the L2CAP interrupt-channel-open path, and the main application no longer sends the primer or activates DS5 audio during the HANDSHAKE state. The existing CONNECTED callback is now the first place that sends the DS5 primer. The DS5 input callback also rejects input until `ds5_connected` is true and requires Report ID `0x31` with the full 78-byte report length.

**Important limitation:** the live host is still a DS5 handshake implementation. A DS4 that rejects the first DS5-specific Feature request will now be disconnected safely; it is not yet recognized or routed to the DS4 protocol. This deliberately avoids sending DS5 output or parsing DS4 input as DS5 while the family is unknown. DS4 probing, validated positive identity evidence, and USB persona selection remain the next implementation phase. The host-side CI tests exercise the transaction primitive and policy, but do not compile the BL616 SDK application or prove hardware behavior.

### Current verification — 2026-12-15

- [x] DS4 protocol, controller detection, and Feature transaction host tests pass in GitHub Actions run `49454590631`.
- [x] Live DS5 control-channel handshake now uses the tested transaction tracker for Report ID matching, a report-specific `INVALID_ID` exception on `0x70`, a 1-second response deadline, and one retry.
- [x] Removed both pre-confirmation DS5 primer sends; the primer is now sent from the CONNECTED callback only. DS5 input is ignored until CONNECTED and must match the full `0x31` report shape.
- [ ] No full BL616/BL618 firmware compile has been run. The host CI does not compile `bt_hid_host.c` or `main.c` against the Bouffalo SDK.
- [ ] DS4 is not yet supported at runtime. A DS4 rejecting the DS5 Feature probe currently fails closed and disconnects; the next step is to implement the validated DS4 bootstrap and a controller-neutral manager.

### Incoming Feature Report CRC/length validation — 2026-12-15

A cross-check against the Linux kernel PlayStation HID driver resolved the receive-side CRC ambiguity:

- `drivers/hid/hid-playstation.c` defines `PS_FEATURE_CRC32_SEED` as `0xA3`, the HIDP DATA|FEATURE transaction byte. Its `ps_check_crc32()` first feeds the seed byte into CRC32, then feeds the report bytes; `ps_get_report()` checks the final four bytes as a little-endian CRC over the preceding report bytes, including the Report ID.
- The same source defines DS4 Bluetooth calibration Feature Report `0x05` as 41 bytes total, and DualSense Feature Reports `0x05` = 41 bytes, `0x09` = 20 bytes, and `0x20` = 64 bytes. These are complete report sizes including Report ID and trailing CRC. It also defines DS4 firmware-info report `0xA3` as 49 bytes, but explicitly disables CRC checking for that report because it lacks CRC support.
- This clarifies an important direction distinction: the projects' `0x53` CRC seed is for outgoing HIDP SET_REPORT(Feature); incoming DATA|FEATURE uses `0xA3`. The two seeds are not interchangeable.
- Added `src/feature_report_validate.c/.h`. It checks Report ID, exact size where known, and incoming CRC. For reports whose exact size has not yet been established (currently DS5 `0x22` and Edge probe `0x70`), the caller can request generic minimum-length plus CRC validation without treating the length as proven.
- The live DS5 handshake now validates `0x09` at 20 bytes, `0x20` at 64 bytes, and `0x05` at 41 bytes; other requested Feature IDs must still pass the incoming CRC check before being cached or advancing the sequence.
- Host tests cover DS4 `0x05` (41 bytes), DS5 `0x09` (20 bytes), DS5 `0x20` (64 bytes), generic-length CRC validation, wrong ID/length, and corrupted payload/CRC.

Reference: [Linux kernel hid-playstation.c](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-playstation.c), especially `PS_FEATURE_CRC32_SEED`, `ps_check_crc32()`, and `ps_get_report()`.

**Verification boundary:** GitHub Actions run `49455157004` passed all four host test groups. It does not compile the live BL616/BL618 application against the Bouffalo SDK, and no controller hardware has been tested. DS4 runtime probing is still not implemented.

**DS4 probe implication:** the DS4 `0x05` calibration response is CRC-protected and has a confirmed 41-byte total size. The DS4 `0xA3` firmware-info response is 49 bytes but is explicitly *not* CRC-protected in the Linux driver. Therefore the future DS4 family probe must validate `0xA3` by exact length and conservative field sanity checks, not by applying the generic `0xA3` Feature CRC validator. The local DS4 project's `0x53` constant describes its outgoing SET_REPORT(Feature) checksum, not the incoming `0xA3` firmware-info report.


### Controller probe manager — host-tested scaffold (2026-12-15)

Added `src/controller_manager.c/.h` as a pure state machine. It is compiled into the application and exercised by a dedicated host CI test, but it is **not connected to the live Bluetooth host yet**.

- DS5 path: `0x09` (20 bytes + incoming Feature CRC) -> `0x20` (64 bytes + CRC) -> `0x22` (minimum-size + CRC; exact size still unconfirmed) -> `0x05` (41 bytes + CRC) -> `0x70` (minimum-size + CRC, or a correlated `INVALID_ID` to identify non-Edge DS5).
- DS4 fallback: only a correlated `INVALID_ID` for the initial DS5 `0x09` request opens the DS4 candidate path. The manager then requires `0x05` (exactly 41 bytes + CRC) and `0xA3` (exactly 49 bytes, no CRC) before it requests the final `0x06` report and reaches `READY_DS4`. The `0x09` rejection alone is never treated as DS4 identity.
- DS4 `0xA3` is deliberately not passed through the generic Feature CRC validator. Linux documents this report as lacking CRC support; the known version fields are at offsets 35 and 41, but no nonzero/range assumptions are currently imposed.
- The DS4 reference application also requests `0x06` after `0xA3`. The manager now requires a 53-byte `0x06` Feature body and a valid incoming CRC before reaching `READY_DS4`, based on the captured DS4-BT format described in the cross-check below. This format is not a vendor specification and still requires physical-controller confirmation. USB persona exposure remains separate and is not wired into the live host.
- The manager accepts only the expected Report ID for the outstanding step. It is deliberately separate from `feature_transaction`; the live integration must compose the two so request deadlines/retries and manager transitions cannot diverge.

Host CI run [49455665669](https://github.com/wsyzhhn/ds5dongle-bl618-opensource/actions/runs/49455665669) passed the manager test and all existing host test groups. This is not a firmware build and does not validate a physical DS4, DS5, or Edge controller.


### DS4 Feature Report 0x06 cross-check — 2026-12-15

The DS4 bootstrap manager now follows the reference three-report order rather than stopping after family identification:

- `0x05`: 41-byte Bluetooth calibration report; incoming Feature CRC required.
- `0xA3`: 49-byte firmware/date report; exact length required, no CRC (confirmed by Linux `hid-playstation.c`).
- `0x06`: PS4 Developer Wiki's DS4-BT capture documents this as the same version/date payload as `0xA3`, with a trailing CRC. Its byte-index table places CRC at frame offsets 50–53; after stripping the one-byte HIDP header, the Feature DATA body is 53 bytes total (Report ID + 48 data bytes + 4-byte CRC). The manager therefore requires exactly 53 bytes and a valid incoming `0xA3)-seed CRC before it reports `READY_DS4`.

The `0x06` wire-size/CRC rule is based on a community reverse-engineering capture, not a vendor specification or Linux kernel implementation. It is a substantially better basis than guessing, but still requires confirmation against physical DS4 hardware. The source capture says the data appears identical across two controllers; do not use its date/version payload as a unique device identity.

References: [PS4 Developer Wiki — DS4-BT, Feature Reports 0x06 and 0xA3](https://www.psdevwiki.com/ps4/DS4-BT#HID_features_reports), [Linux hid-playstation.c](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-playstation.c).

## DS4 UAC adapter integration audit — 2026-12-15

A source-level comparison of the original DS4 adapter and the current DS5 adapter found a hard symbol-ownership conflict that must be resolved before adding the DS4 audio source to CMake:

- Both adapters implement CherryUSB's global UAC class callbacks with the same externally linked names: `usbd_audio_open()`, `usbd_audio_close()`, `usbd_audio_set_volume()`, `usbd_audio_set_mute()`, and `usbd_audio_get_sampling_freq()`. Compiling both source files unchanged into one firmware would produce duplicate definitions (or, if one implementation were conditionally omitted, silently route callbacks to the wrong persona).
- Both adapters also export overlapping application APIs such as `usb_audio_early_init()`, `usb_audio_register()`, `usb_audio_read()`, `usb_audio_stop()`, and `usb_audio_mic_stop()`. The DS4 implementation has additional lifecycle, session-generation, mic gain, speaker recovery, and fault callbacks that have no DS5 equivalent.
- The descriptor layouts are materially different. DS4 uses UAC1 interfaces 0/1/2, speaker ISO OUT 0x01 (132-byte max packet), mic ISO IN 0x82 (34-byte max packet), and gamepad interface 3. DS5 uses its own three audio interfaces and endpoint topology before its gamepad/keyboard interfaces. The CherryUSB audio callback's interface/endpoint arguments therefore must be interpreted using the selected persona, not shared DS5 constants.
- The DS4 adapter depends on `ds4_audio.h` (SBC encode/decode and BT audio routing), `spk_recovery_policy.h`, `log_event.h`, and DS4-specific USB endpoint cancel/settle behavior. The hardware-independent `ds4_audio_proto.c` already in this branch is only the protocol/session core; it is not a replacement for the missing CherryUSB adapter or SBC/audio tasks.

Required integration shape:
1. Keep exactly one set of CherryUSB global UAC callbacks in the firmware.
2. Add a persona-selected UAC dispatch layer. It must route open/close, volume/mute, sampling-frequency, endpoint completion, reset/suspend/resume and fault events to exactly one backend.
3. Rename DS4 application APIs to a `ds4_usb_audio_*` namespace before compiling it alongside the existing DS5 `usb_audio_*` API. Do not rename CherryUSB's global callback symbols into duplicate callbacks; route those through the single dispatcher.
4. Keep DS4 and DS5 audio task ownership independent. DS4 SBC 32 kHz stereo speaker and 16 kHz mono microphone paths must never enter DS5 Opus queues or DS5 audio state.
5. Register only the selected persona's UAC interfaces/endpoints and matching configuration descriptor. The persona switch must not reopen the DS4 UAC admission gate until the previous backend is fully quiesced and the new descriptors are registered.

No DS4 audio adapter source has been added to the firmware target yet. This is intentional: adding the original file unchanged would be an immediate duplicate-symbol build failure, and adding it with blind renames would leave CherryUSB's global callbacks ambiguous. The next implementation unit is the single UAC callback dispatcher plus namespaced DS4 backend, followed by host tests for persona routing and interface/endpoint maps.

## Persona-aware UAC callback dispatcher — 2026-12-15

The firmware now owns one set of CherryUSB global UAC callbacks in `ds5_usb_audio.c`. Those callbacks dispatch through `usb_uac_dispatch.c` to a single selected backend (DS4, DS5, or DS5 Edge). The former DS5 callback bodies are now private `ds5_uac_*` functions and are registered as the DS5 backend by `usb_audio_register()`.

The host-testable dispatcher:
- rejects registration of NONE and invalid personas;
- refuses to select an unregistered backend;
- routes open/close, volume, mute and sampling-frequency callbacks only to the selected backend;
- becomes inert when NONE is selected, returning sampling frequency 0;
- permits backend selection changes without linking duplicate CherryUSB callback definitions.

The DS5 backend remains the only backend currently registered by firmware runtime. No DS4 UAC adapter is registered yet, and the persona manager does not yet select this dispatcher. This change establishes callback ownership and routing; it does not claim DS4 audio is operational.


### UAC backend handoff is now fail-closed — 2026-12-15

The persona dispatcher now enforces an explicit inactive boundary:

- A selected backend cannot be overwritten while active.
- A live DS4/DS5 backend cannot be switched directly to another persona.
- The lifecycle owner must select USB_UAC_PERSONA_NONE after the old backend has been quiesced and its transfers drained, then select the new registered backend.
- Calls received while NONE is selected are dropped; sampling-frequency queries return 0.
- Host tests cover direct-switch rejection, active-backend replacement rejection, NONE gating, and a legal DS4 → NONE → DS5 handoff.

This is a guardrail, not runtime persona integration. The USB lifecycle manager still does not own this handoff, and no DS4 UAC backend is registered by the firmware.


### UAC backend drain is now part of the handoff contract — 2026-12-15

The callback dispatcher now exposes task-context backend lifecycle hooks:

- begin_quiesce() closes the selected backend's producer gate.
- is_quiesced() must remain false until every submitted transfer has completed and the DMA buffers are no longer owned by the USB controller.
- Selecting NONE is rejected until the active backend has been asked to quiesce and reports the drain barrier complete.
- Selecting a different persona remains impossible until NONE has been reached.
- The existing DS5 backend is wired to usb_audio_quiesce() / usb_audio_is_quiesced(). Its current tracked ISO OUT and mic IN completions are therefore the required drain witnesses.
- Host tests model an in-flight transfer and prove that NONE cannot be selected until the backend reports the transfer retired.

The DS4 backend does not exist in the integrated firmware yet. When ported, it must implement these hooks using the DS4 core's endpoint-cancel/settled witnesses; it must not report quiesced merely because stream flags were cleared. The higher-level USB persona lifecycle manager still needs to call these dispatcher hooks in its teardown sequence.


### HID teardown now consumes the selected UAC backend barrier — 2026-12-15

The existing gamepad-level quiesce path now delegates audio shutdown and drain polling through the persona dispatcher instead of calling DS5 audio functions directly:

- usb_gamepad_begin_quiesce() still closes HID submissions and clears queued old-persona Feature SET_REPORTs, then calls usb_uac_begin_quiesce().
- usb_gamepad_is_quiesced() requires both HID/EP0 drain and usb_uac_is_quiesced().
- If the active audio backend lacks lifecycle hooks or cannot prove transfer retirement, the aggregate HID/audio barrier remains false. The caller must not proceed to CherryUSB deinitialization.
- The current DS5 backend supplies the existing tracked ISO OUT and mic IN completion witnesses. A future DS4 backend must supply its DS4 endpoint cancel/settled witnesses through the same dispatcher contract.

This is the first runtime connection between the UAC dispatcher and the existing HID quiesce barrier. It does not yet connect usb_persona_manager to main(), and it does not register or activate DS4 audio.


### UAC Feature Unit readback is now persona-dispatched — 2026-12-15

The backend contract now includes optional GET_CUR readback hooks for volume and mute, in addition to SET_CUR and sampling frequency:

- DS4's original adapter maintains authoritative host-accepted speaker and microphone volume/mute values. The dispatcher can now preserve those values per persona instead of falling back to a single global implementation.
- Missing getters return deterministic defaults (0 dB / unmuted) while no backend is selected or when a backend does not implement the optional hook.
- Host tests verify that selected-persona readback is isolated and that NONE does not leak stale values.
- This change adds dispatcher API only. CherryUSB's class-level GET_CUR callback wiring and the DS4 backend implementation are still pending; DS5 behavior remains unchanged.


### CherryUSB Feature Unit GET_CUR callbacks now use the persona dispatcher — 2026-12-15

The existing global CherryUSB callbacks now expose the dispatcher's volume/mute readback hooks. The DS5 backend implements them without changing its audio transport:

- Speaker/headphone volume is read from the current state-manager values and converted back to the UAC dB range using the inverse of the existing SET_CUR mapping.
- DS5 microphone volume/mute remains functionally ignored by the Bluetooth capture path, but the accepted host values are retained for GET_CUR readback.
- Speaker mute is read from the current DualSense audio-mute bits.
- This preserves the DS4 adapter's requirement that host SET_CUR/GET_CUR round trips reflect the accepted value, and avoids a DS5 regression when the new global GET callbacks are enabled.

The UAC dispatcher host test covers persona-specific GET routing. A full firmware build is still required to confirm the pinned SDK's exact callback linkage and target compiler behavior.


### UAC backend registration now requires a drain implementation — 2026-12-15

A backend without both quiesce() and is_quiesced() is now rejected at registration time, rather than being allowed to register and failing only when teardown begins. This makes the transfer-drain contract mandatory for DS4, DS5 and Edge backends. A host test verifies that an incomplete backend cannot be registered.


### DS4 audio adapter port gate: SDK endpoint cancellation is not present in the DS5 SDK fork — 2026-12-15

A source-level comparison was made between the DS4 project's vendored BL USB V2 driver and the sqlCRT/bouffalo_sdk master driver currently required by this project.

Observed facts:

- The DS4 adapter's P0 platform contract calls usbd_ep_cancel() and usbd_ep_cancel_settled() for both ISO endpoints. It also depends on usbd_ep_close() and the F0 speaker guard hook.
- The DS4 vendored drivers/lhal/src/bflb_usb_v2.c implements endpoint cancel, hardware-observed cancel witnesses, stale-completion suppression, submit/cancel serialization, and the F0 recovery guard. Its paired bflb_usb_v2_guard.h contains the pure witness and F0 policy.
- The current sqlCRT/bouffalo_sdk master drivers/lhal/src/bflb_usb_v2.c is materially different and does not expose the DS4 cancel/witness API. The corresponding CherryUSB audio header does expose the Feature Unit GET_CUR callbacks, which are now routed by the application dispatcher.
- Consequently, copying ds4_usb_audio.c into this application now would leave unresolved driver APIs and, more importantly, would falsely imply a safe endpoint-drain guarantee that the active SDK does not provide.

Porting rule:

1. Do not replace the DS5 SDK USB driver wholesale with the DS4 version; the DS5 fork contains independent changes.
2. Port the endpoint-cancel/witness semantics into the DS5 SDK fork as a separately reviewed SDK change, preserving its existing driver changes.
3. Add driver-level host tests for the pure cancel-witness/F0 policy and compile-time API checks.
4. Only then add the DS4 UAC adapter and register it with the mandatory quiesce hooks.

The runtime DS4 audio pipeline is also not yet present in this branch: the DS4 source uses separate SBC speaker-encode and microphone-decode tasks, DS4 Bluetooth output reports, and headset/mic state. The current main.c only creates the DS5 Opus tasks. The USB descriptor and UAC callback work must not be described as a working DS4 audio path until those task and Bluetooth routes are integrated.


### UAC dispatcher blocks late stream opens during teardown — 2026-12-15

The selected persona is now read through a volatile state field because USB class callbacks and lifecycle control run in different execution contexts. Once begin_quiesce() has closed the backend producer gate, the dispatcher also drops any late UAC open callback. This prevents a host SET_INTERFACE/open arriving during the PHY-detach window from reactivating the old persona's stream while the teardown barrier is being polled. Close and readback callbacks remain available. A host test exercises the late-open race.


### DS4 Bluetooth output bootstrap is now separated from DS5 output — 2026-12-15

The DS4 path now has a dedicated output helper using ds4_build_output(): it constructs the 78-byte BT 0x11 report and DS4 output CRC, with a separate DS4 output-header byte. On transition to DS4_READY, main sends the original DS4-style gold lightbar and default headset/speaker volume primer once. bt_hid_host_send_output() accepts DS4_READY for this already-identified DS4 output path, while DS5 input/output processing remains gated to CONNECTED. The interrupt TX FIFO now classifies DS4 0x11 and DS5 0x31 reports explicitly rather than treating any 78-byte packet as DS5 game output.

This is only the BT output bootstrap. Normal USB-originated DS4 rumble/LED/volume forwarding, DS4 input-to-USB forwarding, and DS4 audio task routing remain unimplemented. DS4_READY still does not enumerate a DS4 USB persona.


The DS4 primer is queued from usb_task rather than sent in the Bluetooth state callback. The helper returns the actual TX enqueue result; if the FIFO is full, usb_task retries after 100 ms while the state remains DS4_READY. The retry clock is a 32-bit millisecond tick to avoid a torn 64-bit cross-context timestamp, and the DS4 output header is reset to its default value on each new handshake.


## USB V2 endpoint-cancel witness policy isolated — 2026-12-15

- Added `src/usb_ep_cancel_witness.h`, a host-testable policy layer extracted from the DS4 reference driver's cancellation-witness contract. It models NONE/PENDING/SETTLED, stale-completion accounting, and the 20 ms diagnostic timeout.
- The timeout is deliberately non-authoritative: it increments a diagnostic counter once but never settles a pending cancellation. Only a clean completion-bit observation may settle it.
- Added host tests for clean settlement, repeated late completions, timeout non-settlement, one-shot timeout accounting, clear, and null handling. CI compiles with `-std=c11 -Wall -Wextra -Werror`.
- **Not yet ported into the SDK driver.** The production integration still requires IRQ-masked serialization between cancel and submit, a hardware START/completion-bit poll for idle-bus settlement, ISR suppression of stale callbacks, and API declarations in CherryUSB. This policy module alone does not make endpoint cancellation available to firmware.
- The `sqlCRT/bouffalo_sdk` repository was readable but the GitHub integration rejected branch creation with HTTP 403 (no write permission). No SDK files were changed. The next SDK step must be applied in a writable fork/branch; do not work around this by replacing the SDK wholesale or claiming the runtime barrier is complete.


## DS4 Bluetooth input decoder isolated — 2026-12-15

- Added `src/ds4_input.c/.h` as a pure decoder for the DS4 interrupt input packet after the A1 transport byte is stripped.
- It accepts report IDs `0x11..0x19`, enforces the 66-byte minimum (3-byte report header + 63-byte state block), exposes mic-audio presence for `0x12..0x19`, and applies the reference touch-count sanity check only to those audio-bearing variants.
- Important behavior preserved: an invalid state block in an audio-bearing report suppresses state forwarding but does not suppress the mic-audio indication.
- Added host tests for plain state, all audio-bearing IDs, touch-count boundary, invalid IDs, short packets, and null arguments. The decoder is not yet wired into the live USB path; DS4 USB persona/input forwarding remains gated until descriptor and runtime lifecycle integration are complete.


## DS4 USB output-to-Bluetooth route prepared — 2026-12-15

- The USB output callback now accepts DS4 report `0x05` only while the BT manager is in `DS4_READY`; DS5 report `0x02` remains accepted only while `ds5_connected`.
- Task-context output dispatch keeps the 31-byte DS4 payload separate from the DS5 SetStateData encoder and calls the DS4 output builder, which creates the 78-byte BT `0x11` report with the DS4 outgoing CRC.
- This prepares the application-side output route for the DS4 persona, but it is dormant until the DS4 USB HID interface is registered and configured. No DS4 persona enumeration or hardware output test is claimed.


## Bluetooth output persona isolation tightened — 2026-12-15

- Tightened `bt_hid_host_send_output()` at the L2CAP transport boundary: in `DS4_READY`, only DS4 report ID `0x11` is admitted; in DS5/Edge `CONNECTED`, DS4 report ID `0x11` is rejected.
- This closes a gap where the state gate admitted both DS4 and DS5 output formats during `DS4_READY`, despite the caller comments claiming only DS4 output was allowed. The USB task now has a DS4-specific `0x05` → DS4 BT `0x11` path, while DS5 SetStateData remains separate.

- The DS4-ready transport gate also requires the complete 78-byte DS4 BT output frame; malformed or truncated `0x11` packets are rejected rather than sent through the direct path.


## 2026-12-15 implementation checkpoint

This checkpoint records work performed while continuing the unified DS4/DS5 branch. It supersedes earlier statements that the DS4 USB SDK patches were still entirely pending.

### SDK integration branch

The user's SDK fork is based on Bouffalo SDK v2.3.32 and contains DS5-specific changes. Do not replace whole Bluetooth stack files with the DS4 project's older v2.3.28 copies. Work is isolated on:

- `wsyzhhn/bouffalo_sdk:feature/usb-v2-endpoint-cancel-witness`
- Current head: `5eacda0385fab1bb404ae6ee39be6d3dc88539e7`
- Relative to `master`: 19 commits ahead, 0 behind.

Selective DS4 changes now ported while retaining the newer SDK base:

- USB V2 driver: endpoint cancel/witness, FIFO reset and F0 watchdog integration; `usb_v2_reg.h` was confirmed identical between the two SDK trees.
- CherryUSB: cancel before endpoint reopen, endpoint-set-aware `SET_INTERFACE`, interface/alternate-setting validation, reset alternate settings on configuration and bus reset, and application/class init/deinit callback ordering around DC init/deinit.
- UAC: control request direction and payload-length validation; DS5 `SET_MIN`, `SET_MAX`, and `SET_RES` compatibility cases were retained.
- Bluetooth TX: bounded 20 ms TX-context allocation, no-wait ACL queue insertion, `bt_conn_send_cb_no_wait`, `bt_l2cap_send_cb_no_wait`, and CID-to-channel-validated `bt_l2cap_br_chan_send_handoff`.
- Bluetooth ownership: BR callback-send errors are propagated and the buffer is consumed on every non-NULL return; the DS5 app call site was updated to avoid a second unref. The legacy generic BR send path retains caller ownership on pre-submit errors. An LE segmentation disconnect path now releases both held buffer references.

Important compatibility constraint: the v2.3.32 fork has a newer separate BR connection-pool/ACL-ID implementation. Keep it; do not transplant the DS4 `conn.c` or `l2cap_br.c` wholesale. Only the no-wait TX and handoff pieces were selectively ported.

Deferred SDK differences: BR deinit cleanup, HCI MTU hook, and diagnostic-only FreeRTOS/stdio/syscall patches. They need separate call-site and version audits before porting.

### Validation status

- USB V2 guard host tests: GitHub Actions run `49479825656` succeeded after correcting the test's timeout-helper argument list.
- Unified project host-test runs `49481705055` and `49481711817` succeeded.
- These are host tests only. The complete BL616/BL618 firmware has **not** yet been compiled with the patched SDK, and no hardware DMA-cancel validation has been performed.
- `build_macos.sh` now honors an externally supplied `BL_SDK_BASE`. A firmware-build job is staged in the feature branch workflow, but the observed runs still contain only the host-test job; do not treat firmware build as passed.

### Remaining application integration

1. Port the DS4 R04 Bluetooth TX handoff discipline (connection/channel generation, frame token, nonblocking handoff) into the DS5-side HID host without losing DS5 report handling. The SDK API is ready; the current DS5 output queue still uses its older simpler send pipeline.
2. Wire `usb_persona.c` into the live USB lifecycle: quiesce submissions, disconnect PHY, wait for detach, deinitialize, register the selected DS4/DS5 descriptors, reinitialize, and wait for configuration.
3. Connect the DS4 UAC adapter/session path to `usb_uac_dispatch`; the dispatcher scaffold alone is not a completed audio path.
4. Run a full firmware build against the SDK feature branch, then validate on the actual BL616/BL618 board. Keep hardware claims separate from host-test results.


## 2026-12-15 R04 Bluetooth TX application integration

The DS4 R04 TX discipline has now been ported into the DS5 HID host while retaining the DS5/Edge report and audio paths.

### Application changes

- Replaced the old immediate-drain FIFO with the R04 single-worker TX service. The producer only copies a report into the ring and wakes the worker; the worker allocates the net_buf and performs the send.
- Increased each slot to one full BR/EDR L2CAP SDU (672 bytes including the HIDP header), so DS5 game output, extended initialization reports, and the 547-byte audio report all use the same serialized path. No producer-side direct send remains.
- Added monotonic frame IDs, tokenized completion callbacks, session epoch, interrupt-channel generation, CID/MTU revalidation, bounded retry/drop policy, and a 500 ms in-flight retirement watchdog.
- Output submission now uses the SDK's CID-to-channel-validated, non-blocking `bt_l2cap_br_chan_send_handoff()`. DS4 `0x11` and DS5 output formats remain isolated by the controller-persona gate.
- Control Feature GET/SET also uses the non-blocking hand-off helper. `-ENOBUFS` is mapped to `BT_HID_SEND_WOULD_BLOCK` (`-EAGAIN`), and buffer ownership is resolved inside the helper.
- Connection bind/detach, channel connected flags, controller switching, force disconnect, stale cleanup, and interrupt-channel close now invalidate the TX session under the same critical-section protocol.
- USB deferred GET_REPORT restores a request after WOULD_BLOCK; its SET_REPORT queue peeks and retains the head item until accepted or hard-rejected.
- DualSense Edge setup, profile prefetch and post-save GET/SET operations now retry transient back-pressure without advancing their transaction sequence.

### Validation

- GitHub Actions run `49491660876`: **host-tests passed** and **firmware-build passed**.
- Firmware target: LCTech BL616, Full-Speed USB, built against `wsyzhhn/bouffalo_sdk:feature/usb-v2-endpoint-cancel-witness`.
- Artifact: `ds4-ds5-unified-bl616-fs` (546,115 bytes), available from the run's Artifacts section. The artifact expires 2026-12-29.
- This is a successful compile/package result, not a hardware test. No controller pairing, DS4/DS5 output, audio streaming, reconnect race, or DMA-cancel hardware validation is claimed.

### Remaining work

1. Wire `usb_persona.c` into the live USB lifecycle: quiesce submissions, disconnect PHY, wait for detach, deinitialize, register the selected DS4/DS5 descriptors, reinitialize, and wait for configuration.
2. Connect the DS4 UAC adapter/session path to `usb_uac_dispatch`; the dispatcher scaffold alone is not a completed audio path.
3. Validate DS4 and DS5 end-to-end on the actual BL616/BL618 hardware, including output back-pressure, channel reconnect, Edge setup, and audio.
4. Build the additional BL618 board target(s) actually used by the project; the current CI firmware job covers LCTech BL616 Full-Speed only.


## 2026-12-15 USB persona lifecycle runtime

The CherryUSB lifecycle has been split into register/start/deinitialize operations and is now driven by the existing `usb_persona` state machine.

- `usb_gamepad_register()` restores an immutable descriptor template, registers interfaces and endpoints, and prepares the current DS5/Edge descriptor.
- `usb_gamepad_start()` initializes the device controller and reports initialization errors.
- `usb_gamepad_deinit()` refuses to deinitialize until HID EP0/IN and the active UAC backend report quiesced; then calls `usbd_deinitialize()` and releases the UAC backend selection.
- USB disconnect events are recorded for the manager. A 100 ms detach fallback covers controllers that do not emit a device-side DISCONNECTED event for software UNPLUG.
- The USB task now drives STOP_SUBMISSIONS -> PHY_DISCONNECT -> WAIT_DETACH -> USBD_DEINIT -> RESET_APP_STATE -> REGISTER_DESCRIPTORS -> USBD_INIT -> WAIT_CONFIGURED.
- DS5 standard/Edge switching now uses this lifecycle rather than rebooting the whole MCU. The previous DSE-detection system-reset path was removed.
- Descriptor templates are restored before every registration, preventing a previous no-keyboard configuration's shortened wTotalLength/interface count from leaking into the next enumeration.
- DS4 requests are intentionally rejected/fail-closed until a real DS4 HID descriptor/report handler and UAC backend are registered. This is not yet a DS4-capable runtime.

### Validation

GitHub Actions run `49495631555` passed all three jobs: host tests, BL616 Full-Speed firmware build, and BL616 High-Speed firmware build. Artifacts:

- `ds4-ds5-unified-bl616-fs` — 547,439 bytes, SHA-256 `cf3393a3ff134d8f8dd8734723e4a958444392672ab183b5fc21c710582dab24`.
- `ds4-ds5-unified-bl616-hs` — 547,458 bytes, SHA-256 `8df2339d7527213c083992358075b8bac3c36941d8e9e6c6aa3dbbea2b8047ea`.

Both artifacts expire 2026-12-29. These are compile/package validations, not USB host interoperability or hardware audio tests.
