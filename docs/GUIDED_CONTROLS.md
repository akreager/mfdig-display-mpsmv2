# Native motor / PID controls — milestone 9

Source revision **MPSM-UI1-0.2.8-stage9**. Implemented in the opt-in guided LTO
motion candidate and native display source; **neither candidate was deployed**.
The ordinary motion build keeps its existing features/budget, advertising mask3.
The guided LTO profile explicitly enables `MPSM_UI1_GUIDED_CONTROLS` and advertises
FEATURES schema1/mask15: FileRead1, TaggedLaunch2, MotionSettings4, PidTune8.
Unsupported peers remain disabled, never inferred from a version string.

## Typed motor configuration

MOTION_CFG (empty request) reports
`1,revision,SX,SY,SZ,SE,FX,FY,FZ,FE,AX,AY,AZ,AE`, from the actual planner's steps/mm,
maximum feedrates and maximum accelerations. Changes made outside the UI are
detected before report/apply, incrementing the motion-owned revision. Invalid or
unrepresentable settings invalidate the report rather than supplying guesses.

MOTOR_SET `fresh-token,expected-revision,field0..11,value` requires explicit
Cancel-default local **Confirm Changes**, fresh idle/nonmoving state and no
PID/extruder/queued-file/update owner. Steps use bounded actual settings; E<20 is
refused so the legacy M92/netfabb feedrate-raising behavior is never invoked.
Feedrate/acceleration edits cannot exceed the current firmware values. No M203,
acceleration limit, extrusion mode or flow factor is automatically raised/reset.

XYZ step changes clear both homed and trusted bits and refresh planner positioning.
E changes preserve XYZ trust. The setter does not move an axis or rewrite origins.
Confirmation remains bound to the reported settings revision; later reports do
not silently overwrite an open edit. A stale/change/busy rejection requires review.

The current profile reports **no persistent motion EEPROM support**. These changes
are running-firmware RAM edits, labelled accordingly. No M500, motion-flash writer,
option-byte change or false Saved notice is added. E0 calibration now has the real
settings setter/report foundation, but its complete homing/lift/measurement workflow
still needs causal motion-completion receipts and is deliberately disabled.

## Real PID tuner ownership, cooldown, abort and measured gains

The native UI has Hotend/Bed PID setup, bounded target editing, Cool Down (paired
targets0/0), explicit Start, actual cycle/result status, abort/discard and confirmed
RAM-only application. Cooldown never automatically starts tuning: **both actual
readings must be≤35°C and both targets off**, checked by UI admission, motion
admission and again immediately before invoking the real tuner. Motion uses actual
floating readings, not rounded STATE temperatures, so35.01°C cannot pass as35°C.

PID_START `fresh-token,E-or-B,target` creates one owner and acknowledges admission,
not tuning success. Invocation is deferred outside the bridge's servicing guard
and outside another native command's queue lifetime. Real `Temperature::PID_autotune`
runs eight requested cycles with **set_result=false**. Its actual cycle and computed
gain hooks populate status. The generic PID_DONE callback is not considered success:
abort/error paths also emit that callback. Only measured, finite, bounded gains
from the actual successful branch can produce a Ready result.

PID_STATUS `token` returns `token,result,heater,target,actual-cycle,P,I,D,lease`.
Results: unknown0, pending1, running2, measured-done3, cancelled4, failed5, closed6.
Queries never renew the30minute absolute lease. Uncertain/stale/foreign/reset
receipts cannot replay or resume tuning. UI admission requires matched ACK plus
token status; ACK without the measured result is not completion. Actual Marlin
cycle numbering can include its warmup iteration and is reported, not fabricated.

While owned, ordinary heater/motion/settings/file/update admission and native
mutating G-code are refused. Read-only M105/M114/M115/M119/M27/M503 remain usable;
M108/M112/M410 safety exceptions request interruption. The tuner can reenter
the bridge's idle pump for status/abort. PID_CANCEL `token` aborts pending/running
tuning or discards measured results; pending cancellation never turns heaters on.
All return paths in the API wrapper explicitly disable heaters. Failed/cancelled
runs publish no measured gains; a late cancellation cannot be counted as success.

PID_APPLY `token` requires the current measured Ready owner and local confirmation,
and uses the actual thermal PID setter/update path. It neither auto-applies partial
results nor saves firmware settings. PID_END discards/closes without applying.
The confirmation captures the PID token, so it cannot authorize a later session.
The UI holds uncertain ownership until explicit abort/close or a fresh matched
unknown receipt plus safe state; an old idle STATE alone cannot release it.

## Qualified display maintenance path retained — display not run

The user's deployment restriction is explicit: do not run new display firmware
unless the qualified software-maintenance route is retained. No ESP image upload,
display reboot, CH341 access or external flash-ROM operation occurred here.

Existing authenticated/signed update code, excluded ranges, independent recovery
gesture/maintenance rendering, guarded M995 relay and paced host transport remain
in source. PID ownership extends their busy/safety gates; it does not remove or
replace them. Twenty updater tests and the actual guarded relay/parser tests pass.
The retained physical qualification remains the0.1.2 UART transfer/explicit-reboot
evidence in `LIVE_DEPLOYMENT.md` (2026-10-08); it is **not** claimed to qualify this
new display candidate. OTA remains separately unqualified. Display deployment
is held pending recovery/preservation review and appropriate live qualification.

## Actual hardware inspection on 2026-10-11

The user authorized motion hardware testing with the attached J-Link EDU Mini.
Native USB read-only M115/M503/M105/M27 confirmed the preserved Marlin2.1.2.8 app,
steps X100/Y100/Z400/E411, E max25mm/s, existing hotend/bed PID values, zero heater
targets/output and no SD print. These are live observations, not new-firmware tests.

J-Link serial801029810 enumerated with VTref~3.29V. Two motion-only SWD attach
attempts (100/50kHz; the second without reset/connect-assert behavior) failed before
debug-port ID/memory capture. No memory backup, option read, unlock, mass erase,
programming or new-app deployment followed. Logs:
`artifacts/motion_stage9_swd_20261011/capture.log` and `attach_retry.log`.

One cold/idle M997 diagnostic reset was attempted to investigate the boot context.
USB selection failed because the helper initially encoded UID register words
instead of the qualified descriptor's memory-order UID bytes. It sent **no HELLO,
BEGIN/DATA/END, flash write or RUN**. The helper is corrected offline; its report is
preserved and not overwritten/replayed. The normal boot window returned to the
preserved app; subsequent M115/M503/M105 independently confirmed its identity,
calibration/PIDs and zero heater targets/output. Do not count this as a successful
boot-context SWD or new-firmware test. The correct retained MB1 descriptor serial
is`2C003D001051524739393920`, not the big-endian concatenation of register words.

Live reports: `artifacts/motion_stage9_preflight_20261011.json`,
`motion_stage9_settings_20261011.json`, `motion_stage9_pre_attach_retry_20261011.json`
and `motion_stage9_post_boot_probe_20261011.json`. No heater/motor command, SD
deployment, bootstrap/protection write or display operation was performed.
Those initial attach failures were not a verified wiring diagnosis. The subsequent
verified-tooling correction and successful read-only backup are recorded below.
Never auto-unprotect on an attach failure.

### Other-agent tooling reused: SWD backup now passes

At the user's direction, the other agent's actual command history was inspected
through the read-only session API (session`ses_ee8a992d8ffey866tRMolST4WY`, commands
for `debug_freeze_clock_20261010T063825Z` and `usb_paced_20261010T064030Z`). The
working launch explicitly overrides the inherited connect-assert setting with
**`reset_config none connect_deassert_srst`**, uses one continuous session during
halts, and enables F070 DBGMCU APB2 clock bit22 before IWDG halt-freeze bit12.
The previous successful backup also held the loader with exact-UID USB HELLO.

One new controlled diagnostic used those same conditions and the correct
memory-order UID serial. M997 entered the existing loader, exact-UID HELLO held
maintenance, and J-Link100kHz read DPIDR0x0BB11477 / Cortex-M0 / ID20016448.
Options were **read**, not changed: OBRFFFFFF00, RDP55AA, WRPFFFFFFFF. Two complete
independent128KiB reads match exactly, with full SHA256
`56d33b41422e95537cc57442d328385cbb8895a8eaa2d423183e0c239628273b`.
Their boot8KiB and known Marlin application match retained images byte-for-byte.

RUN of the preserved valid app was acknowledged; post-return M115/M503/M105
independently verify old Marlin/settings/PIDs and zero heater targets/output.
No BEGIN/DATA/END, new image upload, unlock/erase/protection write, heater/motor
operation or display access occurred. Evidence:
`artifacts/motion_stage9_swd_boot_verified_20261011/boot_attach_report.json`,
`boot_attach.log`, `snapshot_validation.json`, two private read-only flash files,
and `artifacts/motion_stage9_post_verified_swd_20261011.json`.
This resolves the **read-only SWD backup path in HELLO-held boot context**. It does
not establish reliable running-app attach, candidate boot, PID heating or firmware
qualification. Initial failed logs remain preserved, not rewritten as successes.

## Build/host evidence and pending work

Seven C++ suites pass ASan/UBSan. Eight actual motion-bridge variants now include
guided/no-guided/relay configurations, with actual admission/revision/limit/axis-trust,
pending abort/no-heating, measured-gain-vs-PID_DONE, explicit apply/no-replay and
exclusive ownership tests. Actual PID heating/cooling/mechanical behavior is not
physically qualified by the tuner mock. Both display and ordinary/guided-LTO motion
builds cross-compile; app/ISR/preservation/boot-slot/PID-owner audits remain intact.

The complete E0 guided workflow, PID/motor persistence on a supported configuration,
full remote controls and all other items remain in `IMPLEMENTATION_BACKLOG.md`.
No unsupported item is simulated as done.
