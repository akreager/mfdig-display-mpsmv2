# Authoritative job guard — native milestone 6

Source-only revision **MPSM-UI1-0.2.5-stage6**, motion bridge **controls-v4**.
No printer, radio, UART, heaters, motors, mounted SD or flash were accessed.

## Motion events, not observed filenames

The new negotiated capability is **32768 (JobGuard)**. All extensions with fan
give mask65535; without fan65279. Existing protocol-v1 payloads remain unchanged.
Old peers keep native legacy controls and cannot enable guarded remote Stop/live Z.

A motion-owned uint32 epoch changes on actual start/stop/reset and media lifecycle
events, including opening/replacing even the same pathname, starting/ending SD
printing and media insertion/removal/error. Pausing/resuming a job retains its
identity. The epoch saturates and disables guarded actions instead of wrapping.
It is RAM-only; it never writes EEPROM/flash or restarts a print.

`CardReader::openFileRead` has an opt-in RAII change scope around **all** paths,
including failures/early returns. Reentrant idle/UART handling during that scope
cannot execute a ticket for either the old file or a half-open new file. Actual
SD-start/end callbacks track media ownership separately: a merely selected/open
file alongside a host timer is not authority to abort a host-streamed job.
Opt-in Stopwatch callbacks occur after start's internal reset. Reset/M78 and
resume-from-time are explicit boundaries; repeated M75 while running is not one.
The baseline timer callback order remains untouched when extensions are disabled.

Ownership here means a recognized motion-SD print lifecycle, **not** a general
exclusive lease on the native USB host or proof that no USB G-code is mixed into
an SD job. Host-streamed jobs remain the host's responsibility. Pause/Resume and
ordinary overrides retain their existing contracts; they do not gain job tickets
merely because Stop/live Z do. Richer host arbitration remains future work.

## Reboot-safe binding

Epochs alone can repeat after reboot. The ESP first queries JOB_GUARD with a fresh
SDK-random128-bit lowerhex client value. Motion replies JOB_REKEY echoing that
value and blocks the previous binding. The ESP generates **another** fresh value
and sends JOB_BIND with old-challenge,new-value. Only a matching current challenge
binds the client; identical confirmed-bind/query retries are read-only/idempotent.

A fast MCU reboot requires this challenge even if BOOT and silence notifications
are lost and the new job has the same numeric epoch. An interrupted bind times out
after two seconds and restarts the **query handshake**, never a print/motion action.
No counter, constant, or zero fallback is used by device code when entropy fails.
Motion has no physical RNG requirement because the ESP supplies fresh binding.

JOB_GUARD telemetry is `client,epoch,state,media-owner,stopping-or-changing`.
Mutations use PSTOP_G `client,epoch` and ZSTEP_G `client,epoch,signed-mm`.
Motion rechecks the binding, epoch, active lifecycle and actual owner at dispatch.
The client requires fresh STATE and guard telemetry younger than1500ms. Binding,
epoch/owner/stop changes, guard freshness lapses and ambiguous writes/replies
invalidate outstanding browser grants. Older-epoch telemetry is rejected.

These identities are **correlation guards, not authentication**. The web service
still requires private LAN login, same Origin and CSRF. An authenticated malicious
client can deliberately request and accept a new grant; no UI can prove human
intent cryptographically from an HTTP boolean. No raw G-code/update/maintenance
route was added, and no unattended action is automatically replayed.

## Stop and live Z

POST `/api/approval` (`kind=stop` or `kind=z`) returns a fresh server-issued ticket
bound to the current nonce, epoch and display-side guard revision. At most one
ticket of each kind is retained globally; a later approval request replaces it,
including from another browser. Listener shutdown invalidates both.

**Stop:** a15second, one-use ticket requires `action=stop`, ticket and
`confirmed=1`. The browser displays **Stop Print?**, with Cancel initially focused.
Cancellation sends no print command. Expired/stale/replaced/rebooted/host-owned
jobs reject. At the motion peer, matching media ownership is rechecked and stop
uses the existing `ExtUI::stopPrint()` path; abort/drain may be asynchronous.
ACK/HTTP202 remain acceptance, never proof of mechanical halt. The native print
page remains up during a reported stopping state instead of optimistically
opening idle controls. This is not an emergency stop or a host-stream cancellation.

**Live Z:** a60second ticket first requires `action=z_enable`, ticket and
`accepted=1` after the entry damage warning (Cancel initially focused). Buttons
send single signed0.01mm requests via ZSTEP_G, rechecking trusted XYZ, paused
motion, homing/operation/PID/extruder exclusivity and the same job binding. Native
approved babystepping uses this contract on capable peers too; a new job/binding
closes the old native warning/editor instead of transferring acceptance.

The existing controller caps remain: at most0.1mm per peer request, at most2mm
cumulative accepted offset since homing per axis, and bounded pending step count.
Physical pulse quantization follows the actual steps/mm. ACK is not a completion
or mechanical-distance receipt. No request raises limits or clears coordinates.

`z_end`, Done, navigation, hidden page, expiry or loss of job/freshness ends the
browser's local editing grant. Server close is best effort if a command/transport
is busy; server expiry is independently enforced. Exiting sends **no inverse
move, Apply, reset or replay**. A lost/unknown mutation drops the editing grant;
re-entry and warning acceptance must be deliberate. Page reload cannot restore it.

The display captures the authoritative nonce/epoch for Stop and warning entry.
Input press/release context protection also observes guard revisions, rejecting
an acceptance held across a replacement job. Legacy peers retain their existing
observed state/name protections, not a falsely advertised authoritative epoch.

## Offline evidence and resource budget

- Five native C++ suites pass ASan/UBSan. New tests cover binding/reboot, replacement
  without idle telemetry, unknown outcomes, continuous-telemetry15/60second expiry,
  warning/Stop acceptance, ticket reuse, host ownership, native held confirmation
  and closing live edits without movement/undo.
- Six variants compile and test the **actual** motion bridge body against offline
  mocks, including no-fan and relay builds. New tests cover exact guarded dispatch,
  duplicate ACK without another step, file-open scope, selected-file ownership,
  lost-BOOT reboot/rekey, paused movement and epoch exhaustion.
- `motion_patch/run_job_timer_tests.py` compiles the actual Stopwatch body and
  checks transition callback timing/start/pause/resume/reset/stop/repeated-start.
- Link/relay/parser regression and five motion-update contract tests pass. Both
  display and motion baseline/opt-in builds cross-compile; no boot region expanded.
- Browser host review passes warning/Stop default Cancel, Cancel retaining print,
  accepted live session/step/Done and confirmed Stop→Idle. Sixteen combinations
  of390/320px, light/dark and four pages have no horizontal overflow. These are
  host simulations using the real native API/parser, not physical evidence.

Display image: **422064bytes**, static RAM **60932/81920bytes**, SHA256
`606c2dbf6a33a530fa82867282b52441c06d1e6863e619ef6d8d124181d78d8a`.
Motion image: **120920bytes**, static RAM **10940/15168bytes**, app slot
**122880bytes** beginning0x08002000, with **1960bytes** actual remaining image
space; SHA256 `7123bbf76d94bae64c3f1f2d73e1a9dfc7218813b84ecda12daa0929b0ec189d`.
Audits: `artifacts/display_validation_606c2dbf6a33.json` and
`artifacts/motion_ui2_validation_7123bbf76d94.json`. Native HTML is7126bytes gzip.
Workspace-only SD package: `motion_patch/sd_update_e74_7123bbf76d94/UPDATE.BIN`.
It is **boot-active if copied to SD root**; it has not been copied there or deployed.
The e74 bootloader, UPDATE.CUR collision rules and exact-UID USB process are unchanged.

Physical stop latency, step quantization/mechanical travel, concurrent USB/SD
interaction, display/socket latency/heap and reboot/power-loss tests remain pending.
Preview/ETA, SD upload/delete/sorting, richer calibration/PID and update staging
remain incomplete. Do not deploy this as a fully qualified approved UI.
