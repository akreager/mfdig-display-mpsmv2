# Stage10 — causal native E0 guide

## Implemented source and verified host contract

Settings → Calibration → Guided E0 Calibration freezes the active-profile nozzle
target (editable;200°C fallback if unset). Cancel-default **Accept risk** precedes
automatic heating/homing/lift. No request is sent merely by opening the guide.

1. Reserve a fresh128-bit motion-owned `CAL_BEGIN` session. The whole workflow,
   including mark/measure waits, blocks competing native USB and web mutations.
2. Heat the nozzle and wait for actual temperature within5°C of target, never
   below the motion firmware's extrusion minimum.
3. `HOME_T` requires its actual homing-start hook, homed/trusted flags, queue/planner
   drain and token-matched terminal status **plus matched ACK**. An ACK is not home.
4. `MOVE_T` lifts Z to80mm in ≤5mm pieces. Each compares the emitted step endpoint
   after drain. No next segment before its receipt and fresh stopped STATE.
5. User marks filament120mm from one fixed inlet reference and explicitly starts
  100mm extrusion. Each≤20mm segment runs at min(5mm/s,current firmware E ceiling),
   precision-floored. Each uses the existing ordinal/token/emitted-step E receipts.
6. End extrusion and turn the guide-owned hotend target off. Enter remaining distance
   initially20.00mm in0.01mm detents. Scoped2s hold opens Calculate/Edit/Cancel.
7. `old E steps *100/(120-remaining)` uses the frozen actual E settings revision.
   Reject nonfinite measurements, <5mm measured travel, and out-of-range proposals.
   Confirm Changes applies only E steps in running RAM, with matched ACK **and actual
   settings readback**. EEPROM is disabled: no M500 or Saved claim.

Emitted pulses are not measured filament travel. A user measurement is required;
skipping, grinding, Bowden compliance and melt-flow limits still require physical
qualification. Global G90/G91/M82/M83/flow/volumetric modes are not changed.

## Exclusive ownership / cancellation

Features63 = FileRead1 + TaggedLaunch2 + MotionSettings4 + PidTune8 + MotionReceipt16
+ CalibrationOwner32. Ordinary non-guided builds still advertise3.
`CAL_CMD` has a token-bound allowlist, not arbitrary G-code: owned hotend target,
causal home/lift, bounded E sessions and motor apply. Wrong tokens, nested wrappers,
ordinary direct mutations, competing PID, raw USB G1/M104/M92 and file writes are
refused. Only the actual internally enqueued owned G28 may home during the lease.
Emergency M108/M112/M410 always remain reachable. Running receipts stay guarded
while their planner blocks drain, even after calibration lease termination.

The absolute lease is15min; a matching read-only CAL_STATUS heartbeat is required
within5s. Expiry/fault/job takeover stops the guide-owned hotend target without
changing bed targets. Cancel/Finish closes the session, drains the current bounded
segment, discards unfinished results and does not undo/replay movement. A stale
CAL_END for an already-closed session must not switch off a later owner's heating.
Unknown outcomes remain discarded even after ownership is reconciled. No new
motion resumes automatically after reconnect. Lost heater-off cannot become success.

## Validation / limits

Seven ASan/UBSan suites and eight actual-bridge variants pass, including full
simulated causal workflow, firmware E2mm/s ceiling, frozen revisions, missing ACK,
measurement rejection, RAM readback, Cancel-default native entry, heartbeat expiry,
wrong-owner/nested wrapper rejection and stale cleanup. Real firmware cross-builds
and boot/ISR audits pass. Evidence under
`artifacts/implementation-phases/20261011T051554Z-e0-guide-regression-r5/`.

Initial build/check failures remain preserved: full system /tmp, then host warning
and test assertion fixes; no failed phase is recorded as passed. Compiler tests now
use workspace `.build-tmp` without deleting unrelated files.

Candidate motion114092bytes / RAM11308 of15168,8788bytes app headroom:
SHA256 `37479a573954c73851c13a19a506ed7642c6804270fd8db795bba8ba819d5f65`.
Display447264bytes / RAM65404 of81920 after reserved-status correction:
SHA256 `cb32e0390951eec33809021c0f0a1e8aee7800f1459654ba4a59c1ac1d4f23d1`.
Deployment report under `artifacts/motion_stage10_deploy_20261011/` is authoritative;
build/host tests do not claim physical heating, homing or calibrated travel.

Motion candidate **was installed** through app-onlyMB1. A USBREAD stall after
allDATA/END ACKs stopped automaticRUN. Two subsequent matchingfullSWD reads prove
exactcandidatebytes and unchanged boot/options. A fresh controlled SYSRESETREQ
restoredUSB and separate HELLO/RUN was acknowledged; nativeM115/M503/M105 confirm
newOct11build, E411/E25, unchangedPIDs and targets/output0. Those narrower physical
boot/settings checks passed; real guided heating/homing/travel remains pending.
