# Implementation Plan: dorn-driver — BLE-controlled DC motor driver

## Overview

`dorn-driver` is Zephyr v4.3.0 firmware for the Seeed XIAO BLE (nRF52840). It exposes a
custom BLE GATT service and drives a **single bidirectional DC motor** through an
H-bridge using two PWM signals. A BLE central writes compact **binary commands** to set
speed (duty cycle), run the motor in a direction for a duration, and stop; the device
reports state back via a response characteristic.

The current repository is a *scaffold*: the GATT service exists but its command handler
only echoes `OK (len)`, and the two PWM channels are wired in devicetree but never driven
by code. This plan turns the scaffold into a working, safe motor driver and reserves the
protocol surface for a future encoder-based closed-loop "move a fixed distance" feature.

**In scope now:** open-loop motor control over BLE, safety/robustness, persistence.
**Out of scope now (reserved):** encoder feedback and closed-loop `MOVE_DISTANCE`.

## Current State (verified)

- Builds cleanly for `xiao_ble` (Zephyr v4.3.0 workspace, build dir present).
- `src/main.c`: BLE peripheral + `dorn` GATT service — CMD char (Write+Notify), RSP char
  (Read+Notify). Command handler is a stub (echoes `OK (len)`). **No PWM API usage.**
- `boards/xiao_ble.overlay`: two PWM outputs via the `pwm-leds` binding —
  `pwm_led0` = PWM0 ch0 → D0/P0.02, `pwm_led1` = PWM0 ch1 → D1/P0.03, **period 20 ms / 50 Hz**.
- `boards/xiao_ble.conf`: `CONFIG_BT`, `CONFIG_BT_PERIPHERAL`, `CONFIG_PWM`.
- DTS confirmed: both channels resolve to `&pwm0` with period `0x1312d00` (20,000,000 ns).

## Architecture Decisions

- **A1 — Layered modules.** Split responsibilities so each layer is independently testable:
  - `motor.{c,h}` — H-bridge abstraction over the two PWM channels.
  - `protocol.{c,h}` — pure binary request/response codec (host-testable, no hardware).
  - `command.{c,h}` — maps a decoded command to motor actions, builds the response.
  - BLE/GATT glue stays in `main.c` (or a thin `ble.{c,h}`), calling into `command`.
  This keeps GATT decoupled from motor control and makes the codec unit-testable on `native_sim`.

- **A2 — H-bridge sign-magnitude drive.** PWM0 ch0 = IN1, PWM0 ch1 = IN2 (DRV8833/TB6612-class).
  - Forward: PWM(duty) on IN1, IN2 = 0%.
  - Reverse: PWM(duty) on IN2, IN1 = 0%.
  - Stop (coast): both = 0%.  (Brake = both = 100% — see Open Questions.)
  - **Never drive both inputs to PWM simultaneously** (shoot-through / undefined). All
    direction changes pass through a stop state.
  - Duty represented as **per-mille (0–1000)** internally for precision.

- **A3 — PWM frequency.** Raise the period from 20 ms (50 Hz, servo-grade) to **~50 µs
  (20 kHz)** so the motor runs above audible range with fine duty resolution. Implemented
  as a devicetree overlay change.

- **A4 — Compact binary protocol.** Little-endian. CMD write = `[opcode][payload...]`;
  RSP = `[status][echoed opcode][payload...]`. See "Protocol" below. Reserves
  `MOVE_DISTANCE` returning `NOT_SUPPORTED` until the encoder exists, so the wire API is
  stable from day one.

- **A5 — Safety first.** Motor is **stopped at boot**; **stop on BLE disconnect**; RUN
  with a duration **auto-stops** when the timer expires; a configurable **max-duty clamp**
  bounds output; invalid commands are rejected, not best-effort'd.

- **A6 — Persistence via Settings/NVS.** Configured duty and max-duty limit persist across
  reboot (`CONFIG_SETTINGS` + NVS), loaded at init with safe defaults if absent.

- **A7 — Testing posture.** Pure logic (protocol codec, duty clamp, direction mapping) is
  unit-tested with `ztest` on `native_sim`. PWM and BLE behavior require hardware and are
  verified via console logs + observed motor motion (and a scope where available). The plan
  does **not** claim host-side coverage of hardware paths.

- **A8 — BLE notify context safety.** `bt_gatt_notify` must not be called from a timer ISR.
  The RUN auto-stop timer defers any notify/stop work to the system workqueue.

## Protocol (binary, little-endian)

**Request** (CMD characteristic, Write):

| Opcode | Name           | Payload                                   | Effect |
|--------|----------------|-------------------------------------------|--------|
| `0x01` | `SET_DUTY`     | `u16 duty_permille` (0–1000)              | Set configured speed; persisted. |
| `0x02` | `RUN`          | `i8 dir` (+1 fwd / −1 rev / 0 stop), `u16 duration_ms` (0 = until STOP) | Run at configured duty. |
| `0x03` | `STOP`         | —                                         | Immediate stop. |
| `0x04` | `SET_MAX_DUTY` | `u16 max_permille` (0–1000)               | Safety clamp; persisted. |
| `0x05` | `GET_STATUS`   | —                                         | Returns status snapshot. |
| `0x10` | `MOVE_DISTANCE`| `i32 distance` (reserved)                 | Returns `NOT_SUPPORTED` (encoder future). |

**Response** (RSP characteristic, Read + Notify): `[status][opcode][payload...]`

| Status | Meaning |
|--------|---------|
| `0x00` | OK |
| `0x01` | BAD_OPCODE |
| `0x02` | BAD_PARAM (length or range) |
| `0x03` | NOT_SUPPORTED |
| `0x04` | FAULT |

`GET_STATUS` payload (snapshot): `i8 running_dir`, `u16 current_duty`, `u16 configured_duty`,
`u16 max_duty`, `u8 fault_flags`.

## Dependency Graph

```
T1 overlay/Kconfig (PWM freq, settings enable)
   └── T2 motor module (H-bridge: set signed duty, stop, run-timed)
          └── T3 protocol codec (decode/encode binary)        [host-testable]
                 └── T4 command dispatch (decoded cmd -> motor, build response)
                        └── T5 GATT wiring (cmd_write -> dispatch -> rsp notify)
                               ├── T6 failsafe (disconnect stop, boot stopped)
                               ├── T7 input/output safety limits
                               └── T8 persistence (settings: duty, max-duty)
T9 encoder closed-loop  ......................................... DEFERRED (roadmap)
```

Build foundations bottom-up; each task leaves the system building and in a safe state.

---

## Task List

### Phase 1 — Foundation: motor moves under direct control

#### Task 1: PWM frequency + Kconfig prep
**Description:** Change the two PWM outputs from 50 Hz to a motor-appropriate frequency
(~20 kHz) in the overlay, and confirm the Kconfig needed for upcoming work is present
(PWM already on; add nothing BLE-breaking yet). Verify the devicetree still resolves both
channels and the app builds.

**Acceptance criteria:**
- [ ] Overlay PWM period changed to ~50 µs (20 kHz) for both channels; polarity unchanged.
- [ ] `xiao_ble` build succeeds; generated DTS shows the new period on both `pwm_led0/1`.

**Verification:**
- [ ] `west build -b xiao_ble dorn-driver-application` succeeds (clean build).
- [ ] `grep` period in `build/zephyr/zephyr.dts` shows ~50000 ns on both channels.

**Dependencies:** None
**Files likely touched:** `boards/xiao_ble.overlay`
**Estimated scope:** S (1 file)

#### Task 2: Motor driver module (`motor.{c,h}`)
**Description:** Implement the H-bridge abstraction over the two PWM channels. Public API:
`motor_init()`, `motor_set(int duty_permille_signed)` (sign → direction, magnitude → duty,
clamped to max-duty; both-PWM-high forbidden), `motor_stop()`. Boot state = stopped.
Factor the sign/clamp/direction math into **pure functions** (e.g. `motor_resolve()`)
returning per-channel duties so they can be unit-tested without hardware. Add a temporary
boot-time self-test (forward → reverse → stop, behind a Kconfig/`#if`) for manual bring-up.

**Acceptance criteria:**
- [ ] `motor_set(+N)` drives IN1 only; `motor_set(−N)` drives IN2 only; `motor_set(0)`/`motor_stop()` drives both to 0.
- [ ] Magnitude is clamped to the max-duty limit; out-of-range is clamped, not wrapped.
- [ ] Both channels are never simultaneously > 0; direction reversal passes through stop.
- [ ] Pure resolver functions exist and are exercised by tests in Task 3's suite (or a sibling suite).

**Verification:**
- [ ] Builds for `xiao_ble` and `native_sim`.
- [ ] Unit tests for `motor_resolve()` (sign/clamp/both-zero invariant) pass on `native_sim`.
- [ ] Manual: self-test build spins motor fwd/rev/stop; observed via logs + motor/scope.

**Dependencies:** T1
**Files likely touched:** `src/motor.c`, `src/motor.h`, `CMakeLists.txt`, `prj.conf`/board conf
**Estimated scope:** M (3–4 files)

### Checkpoint A — Foundation
- [ ] Builds for `xiao_ble` **and** `native_sim`.
- [ ] Motor resolver unit tests pass.
- [ ] Manual self-test confirms forward/reverse/stop on hardware.
- [ ] **Review with human before proceeding.**

---

### Phase 2 — Core: BLE command path drives the motor end-to-end

#### Task 3: Binary protocol codec (`protocol.{c,h}`)
**Description:** Pure, hardware-free codec. `protocol_decode(const uint8_t *buf, size_t len,
struct dorn_cmd *out)` validates length + ranges and produces a typed command;
`protocol_encode_response(const struct dorn_rsp *, uint8_t *buf, size_t cap, size_t *out_len)`
serializes a response. Cover all opcodes in the table, including unknown-opcode →
`BAD_OPCODE`, wrong-length → `BAD_PARAM`, duty/dir range checks, and `MOVE_DISTANCE`
decoding (dispatch decides `NOT_SUPPORTED`). Write a `ztest` suite.

**Acceptance criteria:**
- [ ] Every opcode round-trips; malformed input maps to the correct status, never crashes.
- [ ] Duty > 1000, bad direction, and short buffers are rejected with `BAD_PARAM`.
- [ ] Unknown opcode → `BAD_OPCODE`.

**Verification:**
- [ ] `ztest` suite passes on `native_sim` (`west build -b native_sim -T <test>` or `twister`).
- [ ] Coverage includes at least one malformed case per opcode.

**Dependencies:** T2 (shares command struct / duty units)
**Files likely touched:** `src/protocol.c`, `src/protocol.h`, `tests/protocol/*`
**Estimated scope:** M (3–5 files)

#### Task 4: Command dispatch (`command.{c,h}`)
**Description:** `command_handle(const struct dorn_cmd *, struct dorn_rsp *)` maps a decoded
command to motor actions and fills the response. `RUN` with `duration_ms > 0` schedules an
auto-stop via `k_timer`/`k_work` (work deferred off the ISR per A8); `RUN dir=0` stops.
`SET_DUTY`/`SET_MAX_DUTY` update in-memory config (persistence added in T8). `GET_STATUS`
fills the snapshot. `MOVE_DISTANCE` → `NOT_SUPPORTED`.

**Acceptance criteria:**
- [ ] `SET_DUTY` then `RUN(+1, 0)` spins forward at the configured duty until `STOP`.
- [ ] `RUN(+1, 500)` auto-stops after ~500 ms with no further command.
- [ ] `GET_STATUS` returns a snapshot consistent with the last action.
- [ ] `MOVE_DISTANCE` returns `NOT_SUPPORTED`.

**Verification:**
- [ ] Builds for `xiao_ble` and `native_sim`.
- [ ] Logic tests (with a faked motor backend on `native_sim`) verify auto-stop timing and status mapping.
- [ ] Manual on hardware once T5 lands.

**Dependencies:** T2, T3
**Files likely touched:** `src/command.c`, `src/command.h`, `tests/command/*`
**Estimated scope:** M (3–5 files)

#### Task 5: Wire dispatch into the GATT service
**Description:** Replace the stub `cmd_write`/`rsp_read` in `main.c`: on CMD write, decode →
dispatch → encode response into `rsp_buf`, then `bt_gatt_notify` the RSP value. `rsp_read`
returns the latest response. Remove the echo behavior. Keep notify off ISR context.

**Acceptance criteria:**
- [ ] A BLE central writing `SET_DUTY` + `RUN` spins the motor; `STOP` halts it.
- [ ] RSP notify/read returns real status bytes, not `OK (len)`.
- [ ] Malformed writes produce an error status, not a crash or motor motion.

**Verification:**
- [ ] Builds + flashes to `xiao_ble`.
- [ ] Manual: with nRF Connect (or similar), exercise SET_DUTY/RUN/STOP/GET_STATUS and a bad write; confirm motor + RSP via app and console logs.

**Dependencies:** T4
**Files likely touched:** `src/main.c` (or new `src/ble.c/.h`)
**Estimated scope:** S–M

### Checkpoint B — End-to-end control
- [ ] Full BLE → motor path works on hardware (set duty, run, stop, status, bad-input rejected).
- [ ] All unit tests pass on `native_sim`.
- [ ] **Review with human before proceeding.**

---

### Phase 3 — Safety, robustness & persistence

#### Task 6: Failsafe — disconnect stop & boot-stopped guarantee
**Description:** In `on_disconnected`, call `motor_stop()`. Ensure `motor_init()` leaves the
motor stopped before advertising starts. Confirm RUN-duration auto-stop (T4) also fires if
the central disconnects mid-run.

**Acceptance criteria:**
- [ ] Dropping the BLE link while the motor runs stops it immediately.
- [ ] Motor is provably stopped from boot until the first `RUN`.

**Verification:**
- [ ] Manual: start a run, force-disconnect, confirm motor stops (logs + observation).
- [ ] Power-cycle: motor does not move before a command.

**Dependencies:** T5
**Files likely touched:** `src/main.c`/`src/ble.c`, `src/motor.c`
**Estimated scope:** S

#### Task 7: Input/output safety limits
**Description:** Enforce the configurable max-duty clamp inside `motor_set` (single
chokepoint), reject out-of-range params at the protocol/dispatch boundary, and document the
chosen stop semantics (coast vs brake). Ensure `SET_MAX_DUTY` below current duty
immediately re-clamps a running motor.

**Acceptance criteria:**
- [ ] No command path can drive duty above the configured max.
- [ ] Lowering max-duty during a run reduces output on the next control update.
- [ ] Out-of-range duty/direction rejected with `BAD_PARAM`.

**Verification:**
- [ ] Unit tests: clamp holds for inputs above max and for max changes.
- [ ] Manual: set low max, attempt high duty, confirm capped.

**Dependencies:** T5 (builds on T2 clamp)
**Files likely touched:** `src/motor.c`, `src/command.c`
**Estimated scope:** S

#### Task 8: Persistence (Settings / NVS)
**Description:** Persist configured duty and max-duty via Zephyr Settings over NVS. Load at
init (safe defaults if unset); save on `SET_DUTY`/`SET_MAX_DUTY`. Confirm a storage
partition exists for `xiao_ble`; add config as needed.

**Acceptance criteria:**
- [ ] Configured duty and max-duty survive a reboot.
- [ ] First boot (empty NVS) uses documented safe defaults.

**Verification:**
- [ ] Builds for `xiao_ble` (settings/NVS enabled, partition present).
- [ ] Manual: set values, power-cycle, `GET_STATUS` reflects persisted values.

**Dependencies:** T5
**Files likely touched:** `src/command.c`/new `src/storage.c`, `prj.conf`/board conf, possibly a partition overlay
**Estimated scope:** M

### Checkpoint C — Safe & persistent
- [ ] Disconnect stops the motor; boot is stopped.
- [ ] Max-duty clamp enforced everywhere; bad input rejected.
- [ ] Settings persist across reboot.
- [ ] All acceptance criteria met; **ready for review.**

---

### Phase 4 — Encoder closed-loop (DEFERRED — roadmap, not scheduled)

#### Task 9 (deferred): Encoder feedback + closed-loop `MOVE_DISTANCE`
**Description:** Add a quadrature/incremental encoder input, count edges, and implement
closed-loop `MOVE_DISTANCE` (already reserved at `0x10`) to move a fixed distance and
stop. Requires encoder hardware details (type, counts-per-rev) and a control strategy
(ramp/PID vs bang-bang). **Not implemented now** — the protocol and `motor` module are
structured so this drops in without breaking the wire API.

---

## Risks and Mitigations

| Risk | Impact | Mitigation |
|------|--------|------------|
| 50 Hz PWM unsuitable for DC motor (whine, coarse control) | Med | T1 raises to ~20 kHz; verify in DTS. |
| H-bridge shoot-through if both inputs PWM'd | High | A2: single chokepoint in `motor_set`; never both > 0; reversal via stop. |
| `bt_gatt_notify` / motor work from timer ISR | High | A8: defer to system workqueue, not ISR. |
| No flash partition for Settings on `xiao_ble` | Med | T8 confirms/creates `storage_partition`; falls back to defaults if absent. |
| `native_sim` can't exercise PWM/BLE | Med | A7: host tests cover pure logic only; hardware paths verified manually — no false coverage claims. |
| `pwm-leds` binding vs raw PWM API for signed duty | Low | T2 uses raw `PWM_DT_SPEC` per channel for precise duty; binding choice documented. |

## Open Questions

- **Stop semantics:** coast (both inputs 0) vs brake (both inputs high)? Default assumed
  **coast** for STOP and disconnect-failsafe; brake available if holding torque is wanted.
- **H-bridge part:** assumed DRV8833/TB6612-class (both-high = brake). Confirm the actual
  driver IC — it changes the brake encoding.
- **Duty units on the wire:** plan uses per-mille (0–1000). Confirm acceptable vs percent.
- **Encoder (future):** type and counts-per-rev needed before Task 9 can be scoped.

## Parallelization Notes

- T3 (protocol codec) is pure and can be developed in parallel with T2 once the shared
  command struct / duty units are agreed (define that contract first).
- T6, T7, T8 are largely independent of each other and can be parallelized after T5, with
  light coordination on `motor.c`/`command.c`.
- T1 → T2 → (T3 ∥ contract) → T4 → T5 is the critical path.
