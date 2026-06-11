# dorn-driver — Task List

BLE-controlled bidirectional DC motor driver (XIAO BLE, Zephyr v4.3.0).
See [plan.md](plan.md) for full detail, protocol, and acceptance criteria.

Critical path: **T1 → T2 → (T3 ∥ contract) → T4 → T5**, then T6/T7/T8 in parallel.

## Phase 1 — Foundation
- [x] **T1** PWM frequency + Kconfig prep — overlay 50 Hz → 20 kHz; build + DTS verified (50000 ns). *(S, deps: none)*
- [x] **T2** Motor driver `motor.{c,h}` + pure `motor_logic` resolver; boot-stopped; shoot-through-safe apply order. 6 ztests green on native_sim. *(M, deps: T1)*
- [ ] **Checkpoint A** — builds (xiao_ble + native_sim); resolver tests pass; manual fwd/rev/stop. **Human review.**

## Phase 2 — Core BLE→motor path
- [x] **T3** Binary protocol codec `protocol.{c,h}` — decode/encode all opcodes; length+range validation. 18 ztests green on native_sim. *(M, deps: T2)*
- [x] **T4** Command dispatch `command.{c,h}` — cmd → motor; RUN auto-stop (timer→workqueue); max-duty clamp; status snapshot; MOVE_DISTANCE→NOT_SUPPORTED. 10 ztests green (fake motor). *(M, deps: T2,T3)*
- [x] **T5** Wire dispatch into GATT — echo stub replaced; cmd_write → command_process → encode → notify; command_init() at boot. xiao_ble build links full path. *(S–M, deps: T4)* — on-device manual check pending.
- [ ] **Checkpoint B** — full BLE→motor works on hardware; bad input rejected; unit tests pass. **Human review.**

## Phase 3 — Safety, robustness & persistence
- [x] **T6** Failsafe — command_stop() on disconnect (cancels timer + stops); boot-stopped via command_init→motor_init. 11 ztests green. *(S, deps: T5)*
- [x] **T7** Safety limits — configurable max-duty chokepoint inside motor_set (single source of truth); SET_MAX_DUTY re-clamps running motor; coast stop documented; out-of-range rejected (T3). 12 ztests green. *(S, deps: T5)*
- [x] **T8** Persistence — Settings/NVS ("dorn" subtree) for duty + max-duty; load over safe defaults at init; persist on SET_DUTY/SET_MAX_DUTY. Guarded by CONFIG_SETTINGS (host tests unaffected, 12 green). xiao_ble links NVS backend on storage_partition. *(M, deps: T5)* — on-device reboot check pending.
- [ ] **Checkpoint C** — disconnect stops; limits enforced; settings persist. **Ready for review.**

## Phase 4 — DEFERRED (roadmap)
- [ ] **T9** Encoder feedback + closed-loop MOVE_DISTANCE — needs encoder type/CPR + control strategy. *(not scheduled)*

## Open questions blocking nothing yet (confirm before/at the relevant task)
- [ ] Stop = coast vs brake? (default: coast)
- [ ] H-bridge IC (DRV8833/TB6612-class assumed) — affects brake encoding
- [ ] Duty units on the wire: per-mille (assumed) vs percent
- [ ] Encoder type + counts-per-rev (for T9)
