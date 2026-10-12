# Approved UI — native implementation ledger

## Physical acceptance overrides the source-only ledger

Stage10display transferred/committed and rebooted, but user rejected its visual
design, reversedencoder and slowupdates. Source-only tests were insufficient to
claimparity. Higher file-owner work paused/preserved. Currentcorrection restores
approvedcoordinates/cards/header/footer, flash-resident sansglyphs/numeric controls,
physicalCWpositive mapping, retained-color transferoptimization/time-bounded paint,
andwheel Show/Hide Password. See DISPLAY_CORRECTION.md for exactchanges/evidence.
Final488400byte image (RAM65928) passesunchanged480KiBrepeatableguard andIRAMaudit;
hash e306204459eba13bf45c61adc1b38f3f948d80dbce469a981e66f93470ee4119.
Correction firstliveadmission refusedRELAY_UNSAFE with0imagebytes/noBEGIN; user
localUART confirmation retained. Onefreshcold/M400drainedattempt pending. No
correctiondeployment/physicalspeed/encoder/password successclaimeduntilcommit,
explicitreboot andon-deviceacceptance. Do notbypassguardtofinishamile stone.

## Current continuation: stage10 guide / stage11 shared preflight

Source stage10 adds token/ACK/status-correlated homing and ≤5mm XYZ moves,
whole-workflow motion-owned E0 calibration, native120mm mark/100mm capped extrusion,
0.01mm measurement/editor controls and confirmed actual RAM-setting readback.
CAL owner excludes competing native/web mutations across user waits, requires
matching5s heartbeat, turns guide-owned hotend target off on expiry and never
replays unknown movement. See `E0_CALIBRATION.md` for exact contract and limits.

Stage10 guidedLTO motion **installed** app-only overMB1:114092bytes, RAM11308/15168,
8788bytes app headroom, SHA256
`37479a573954c73851c13a19a506ed7642c6804270fd8db795bba8ba819d5f65`.
AllDATA/commit ACKs passed, post-commit USBREAD stalled; no automaticRUN/re-upload.
Two fullmatchingSWD reads prove exactcandidate and unchangede74boot/options.
Controlled SYSRESETREQ restoresUSB, separatefreshHELLO/RUN acknowledged and live
nativeM115/M503/M105 confirm newOct11build, E411/E25, unchangedPIDs and heaters off.
This qualifies only installation/cold boot/settings, **not** heating/homing/Etravel.

Stage10display447264bytes / RAM65404, SHA256
`cb32e0390951eec33809021c0f0a1e8aee7800f1459654ba4a59c1ac1d4f23d1` is frozen privately
for signedUART deployment. User localentry→realBEGIN/ABORT passed; first actual
transfer was interrupted by harness120s timeout at observed65664bytes, nocommit.
Relayclosed explicitly. Durableprogress/SIGTERM cleanup added and10relay tests
pass; a separately local-rearmed fresh transfer runs withoutshelltimeout. Its
authoritative report is `artifacts/display_stage10_transfer_r2_20261011.json`.
Do not claim candidate displayboot before commit and explicit operatorreboot.

Source stage11 adds native/web shared PrintCache preflight. Browser Prepare obtains
bounded real parser/cache metadata, then explicitly launches with a fresh selection
ticket bound to index/generation/cachetoken/jobbinding revision, expiring180s.
No raw non-directory file launch without cache ticket, no automaticprint or SD
reread during printing. LCD-owned selection/networkinvalidate/replacement/stale
binding refuse oldtickets. A realbrowser exercised actualC++API/cache/parser with
**simulated** SD/motion, passing metadata/preview/explicittaggedlaunch and noerrors.
Evidence `artifacts/native_shared_preflight_browser_20261011.*`.

Currentstage11display **449648bytes**, RAM **65576/81920**, SHA256
`f2b27909090d3d739ef2f6fc010c2250eec4d2d9810af5b4ab298ac075c5f70c`, audit
`artifacts/display_validation_f2b27909090d.json`; notdeployed. StaticRAM leaves
16344bytes before runtime heap/stack/SDK allocations; physical peak budget unproven.
Seven sanitizer suites +eightactual bridge variants passed stage11preflight phase
`artifacts/implementation-phases/20261011T053258Z-remote-shared-preflight-r2/`.

OwnedSD read/review lease, upload/delete/write receipts, globaldates/sorting and
inertmotion staging/localactivation remain unimplemented; see
`FILE_OWNER_CONTRACT.md` (proposal only) and `IMPLEMENTATION_BACKLOG.md`. EEPROM
disabled, no probe installed, no hardware measuredtravel or fullsystemcompletion.

2026-10-10: user approved the display + minimal web designs and requested source
implementation, noting the newly installed motion bootloader. This authorizes
implementation/build work, not an inferred new hardware flashing operation.

## Milestone 1 implemented (not deployment-ready)

Build **`display_approved`** is an opt-in native integration; **`display_v2`** and
`maintenance` retain the established recovery frontend. No installed image,
bootloader, option bytes, device, SD card or private credentials were changed.

- `app/approved_scene.*`: fixed-size semantic scene, two RGB565 scanline buffers,
  seven retained band descriptions, exact changed-pixel runs, one scanline per
  cooperative loop. No full framebuffer, erase-before-text, external fonts or heap
  allocation. A failed partial span is repaired by repainting that immutable line,
  never by replaying a printer action. GRAM ownership is invalidated after legacy
  maintenance/recovery painters run.
- Three 100px menu bands, 35px bitmap text and 64px icons within the physical
  `(26,15,802,450)` safe rectangle. Light/dark themes share the **3003-byte** flash
  PackBits icon payload generated from the approved demo. Disabled choices remain
  highlighted/navigable but cannot submit an action. Initial pixels are composed
  directly rather than clearing and subsequently drawing text.
- Each in-flight band has one immutable descriptor until finished; newer input
  replaces desired bands rather than queueing frames. At most one 100-scanline
  menu transaction finishes before its replacement. Physical latency is **not yet
  measured**, and host correctness tests do not establish target frame rate.
- `app/approved_ui.*`: Start Print → Prepare → Settings; nested rotary Back,
  All/X/Y/Z homing, signed relative XYZ/E control, per-entry relative E display,
  separate two-second step editing, bounded temperature/fan/print-rate controls,
  paged generation-bound SD navigation, firmware info and locally confirmed
  display maintenance. Active/paused jobs select a print-only root with three
  pages and no Back. Pause/Resume is direct; Stop defaults to Cancel and remains
  in print until observed idle. Live Z warns once, applies each accepted request
  immediately, and finishing does not undo/replay it.
- The **same `UiController` / `BridgeClient` / `Application::submit` owner** checks
  freshness, homing, limits, job state, pending requests and exclusive maintenance.
  New `requestApprovedAction` removes generic routine warnings without bypassing
  those checks. Stop and local update operations require explicit acceptance.
- Legacy 1.5-second driver holds are not used for the new step gesture. The native
  frontend uses debounced press/release timing at 2 seconds; parent 8/12-second
  physical recovery gestures stay intact.

The original complete browser designs remain the acceptance specification.
This is a **partial first source milestone**, not a claim of full UI parity.

## Milestone 2 implemented (supersedes the corresponding milestone-1 gaps)

The native frontend is now **MPSM-UI1-0.2.1-stage2**. New source-only companion
environment **`STM32F070CB_malyan_ui2`** enables negotiated controls without
changing the original application/boot address or enabling EEPROM/probes.

- Validation-atomic preset preheat and both-heaters-off use one `TEMP_PAIR` request,
  never a queued pair of independent mutations. Controls stay disabled on an
  older bridge. Actual target/temperature feedback still comes from STATE.
- Selectable PLA/PETG/ABS presets are **RAM-only**, explicitly labeled as such.
  Selecting one does not heat or generate a false Saved notice. Active Filament
  is inside Filament Settings; pending preheat-record/loading/Linear Advance
  settings remain disabled. Linear Advance has only that entry.
- Print/flow controls use fresh reported RATES. Editing a target does not overwrite
  those reports; neither ACK nor a poll silently changes an unsaved draft.
- Native Home/Screw Tramming pages are enabled. All four corners use the existing
  asynchronous lift/XY/paper-height routine; another corner cannot be dispatched
  on ACK alone. ABL stays disabled for this actual no-probe profile.
- Ordinary XYZ motion uses axis-specific trust only when negotiated; older peers
  keep the all-axes gate. Printing, tramming and babystepping still need XYZ trust.
  Axis entry accepts either legal direction, including at a soft limit.
- Independent X/Y/Z/E increments, correct 1.8s short-release behavior despite the
  legacy1.5s driver event, and editor hold ownership that cannot escalate into
  parent8/12s recovery until release. Click-finish works with a lost link. A press
  cannot migrate to a different job/page/paused action or file generation while
  held; disabled-at-press rows stay inert. Both display and Marlin revisions show.
- M303 scope ownership is tracked in the opt-in motion application. Zero targets
  cannot disguise PID PWM or permit mutations/relay entry. Ownership does not
  clear on a premature PID_DONE callback. No PID start/cancel/results API is added.
- Manual E in the new peer bypasses flow/volumetric factor for exactly the owned
  planner block, then restores it. It does not change modes or reset E. A200%
  print-flow setting cannot double the requested nominal manual displacement.
  Mechanical extrusion has not been measured or qualified.

The legacy display/recovery frontend still builds. This source extension is opt-in,
not an installed motion upgrade. None of these tests authorize deployment.

## Milestone 3 implemented — completion-aware filament operations

Native revision **MPSM-UI1-0.2.2-stage3** adds `app/filament_sequence.hpp` and the
negotiated E session contract in `common/extruder_session.hpp` / the motion bridge.

- Load runs fast first (requested100mm/s), then slow5mm/s; unload runs slow10mm/s,
  then fast requested100mm/s. Segments are at most20mm and execute at the actual
  controller feed limit (currently25mm/s), with requested/reported effective speed
  shown separately. The limit is read, never silently raised or guessed.
- Source-only load/unload now has a native menu and progress/cancel view. Cold
  extrusion is gated and requires the operator's ordinary preheat first; this
  sequence does not own or automatically change heater targets.
- Per-preset fast/slow lengths are independently editable **RAM settings**, with
  defaults20mm and scoped two-second increment adjustment. No Saved notice,
  filesystem mount, formatting or persistent save is fabricated.
- A fresh token owns the sequence and matching ordered segment receipts. The MCU
  locks other mutations between segments, checks planner drain and the emitted
  step count, and preserves safety stop/quickstop behavior. A mere idle snapshot
  or ACK is insufficient for advancement. Cancellation runs out only the current
  bounded segment and does not undo it; read-only reconciliation never auto-resumes
  an uncertain sequence. Cancellation already in input wins before the next dispatch.
- Zero-length stages skip without motion; both-zero/invalid/oversized sequences
  fail before reservation. The normal stale/cold/fault/job/ownership gates remain.
- This does not complete XYZ segmentation, calibration, native PID operations,
  persistent profiles, the keyboard or production remote web server.

No hardware, mounted media, bootloader, options or installed application changed.

## Milestone 4 implemented — authorized profiles and native keyboard

After the user explicitly authorized ESP persistence, the new **0.2.3-stage4**
display source integrates bounded filament records, native CRUD/preheat/loading
save controls, the universal English ASCII rotary keyboard and a dedicated
two-bank ESP journal. See `PROFILE_STORAGE.md` for the evidence-backed8KiB region,
power-interruption limits, safe writes, exact Saved notices and tests. Startup
only reads; no physical storage, device programming or deployment was performed.
No filesystem format, stock asset/web-data overwrite or SDK/EEPROM use is involved.

## Milestone 5 implemented — native networking and authenticated HTTP

The **0.2.4-stage5** source now integrates an explicit-connect native Wi-Fi wizard,
RAM-only five-network LRU, DHCP/editable DNS, conditional mDNS and a bounded native
HTTP dashboard. Both frontends share one UiController/BridgeClient command owner.
Login credentials are private/per-build and separate from firmware-update secrets;
ordinary radio/server entry never enables maintenance. See `NATIVE_WEB.md` for
capabilities, deferred controls, privacy, parser budgets, trusted-LAN limitations,
browser/host evidence and the still-unqualified runtime heap. No device/radio
connection, network provisioning on the printer, flashing or SD write occurred.

## Milestone 6 implemented — authoritative job guard and scoped remote risk

**0.2.5-stage6 / controls-v4** adds motion event epochs and a reboot-challenged
fresh ESP binding. Confirmed web Stop is limited to actual motion-SD ownership;
live Z requires warning acceptance and an expiring job-bound grant. Native Stop
and live Z use the negotiated guard too; unsupported peers retain honest gating.
No inverse move, automatic replay, boot-region expansion or device write occurred.
See `JOB_GUARD.md` for exact contracts, tests, resource budget and qualification gaps.

## Milestone 7 implemented — local verified commit recovery

**0.2.6-stage7** adds read-only storage recheck, locally confirmed marker-only
completion of a single fully verified prepared snapshot, and a separate confirmed
RAM restore. Unknown/incomplete/ambiguous data is preserved; no force-format,
erase or remote repair permission was added. The confirmation compares exact
cached record bytes rather than relying on potentially colliding nested CRCs.
See `PROFILE_STORAGE.md` for conditions, tests, resource evidence and limitations.

## Milestone 8 implemented — capped extrusion, appearance and preflight metadata

**0.2.7-stage8 / controls-v5** supersedes the old100mm/s fast-stage target: all
stages use fresh firmware E limits, including slow stages/reductions, with no M203
increase or physical melt-flow claim. Appearance saves a separate preference
record in the same authorized journal. Native LCD preflight reads bounded metadata,
caches a128-byte monochrome preview before tagged launch, and exposes that cache to
web Overview without SD rereads during printing. Host normalization accepts sliced
Orca3MF/G-code without slicing or executable settings injection. See `PRINT_METADATA.md`.

All remaining requested areas stay in the active queue in `IMPLEMENTATION_BACKLOG.md`.
This batch does not pretend that calibration/PID/file writes/update staging/locale
or physical qualification are complete. A separate audited LTO budget build leaves
15092bytes instead of808; it is an experiment, not a deployed qualification.

## Milestone 9 implemented — typed motor settings and real PID workflow

**0.2.8-stage9** adds Calibration → Motor Settings / PID Tuning to the native UI.
The guided LTO motion profile advertises actual settings with motion-owned revision,
bounded RAM-only apply, XYZ trust invalidation and no feed/acceleration increases.
Real PID tuning uses actual measured-gain hooks, both readings≤35°C, token ownership,
abort/discard, heater-off cleanup and separately confirmed RAM-only application.
See `GUIDED_CONTROLS.md` for contracts, updater retention and precise live evidence.

Motion hardware testing is now authorized. Cold/idle/identity/settings reads passed;
SWD attach failed before backup, and one diagnostic M997 returned the preserved app
after a USB-serial encoding selection failure. No candidate was flashed or physically
tuned. New display firmware remains held; qualified software maintenance is retained
in source, not replaced or claimed requalified for the new image.

## Explicit remaining work

1. Physical storage/power-loss/endurance qualification, evidence-backed service
   handling for incomplete/unknown first-use bytes and Unicode/locale entry.
   Separate native appearance persistence is implemented.
   Fully verified prepared commits have a scoped no-erase local recovery path.
   Bounded records, native CRUD/keyboard and authorized persistence are implemented.
2. Broader guided calibration. Persistent loading/save-all and completion-aware
   load/unload are implemented and capped at firmware E limits. The old100mm/s
   target is superseded; no mechanical travel or hotend flow rating is claimed.
3. Remaining extensions for temporary relative overrides,
    Linear Advance, richer fan roles, complete E0 calibration and supported motion
    persistence. Motor/PID RAM controls are source-implemented but physically unqualified;
    file date/global sorting/delete/write and complete original PNG/ZIP ingestion.
   Unsupported options are disabled rather than simulated or sent as raw G-code.
4. Screw-turn assistance, probe-conditional ABL for a separately supported probed
   configuration, and full remote preflight/import. Bounded native preview/ETA is
   implemented with host-prepared thumbnails. Native corner tramming is
   implemented; this current motion profile still rejects a physical probe build.
5. Complete signed relative motion input handling: this milestone sends at most
   one bounded segment per input event, drops excess detents while pending, and
   does not queue uncertain motion. Z steps over 5mm cannot execute yet; multi-
   segment operations need causal completion/capacity feedback, not just ACK.
6. Physical network/socket/heap qualification, Unicode entry, fuller remote feature
   coverage and broader host-source arbitration. The native network wizard
   and authenticated bounded HTTP source are implemented; radio still boots OFF.
7. Inert motion-image staging and separately locally approved activation using
   the new bootloader contract; real signed display uploads keep the existing
   preservation-aware updater. See `MOTION_BOOTLOADER_UI_REVIEW.md`.

Do not flash these source milestones as a completed approved UI. Keep capabilities
honest. Per-axis trust is opt-in; old peers retain the all-axes gate.
Capable native/remote Stop and live Z use a negotiated authoritative event epoch
and fresh binding; older native peers keep their observed state/name protections.
The small native font now distinguishes upper/lowercase; it is not the host
system-font rasterizer. Appearance persists only on explicit Save Appearance.
Existing separate maintenance rendering remains unchanged in the recovery build.

## Build and host validation

```sh
work/mpsm_v2_firmware/.venv/bin/pio run -d work/mpsm_v2_firmware -e display_approved
python3 -B work/mpsm_v2_firmware/tools/validate_build.py --environment display_approved
cmake --build work/mpsm_v2_firmware/tests/ui/build
ctest --test-dir work/mpsm_v2_firmware/tests/ui/build --output-on-failure
python3 -B work/mpsm_v2_firmware/tests/motion_update_contract_tests.py
```

New host tests cover exact changed pixels, zero-write identical frames, inset,
icons, interrupted band convergence, partial-span repair, themes, root ordering,
native homing/jog dispatch, scoped hold timing, default-cancel Stop, no optimistic
idle on ACK, maintenance confirmation and stale-state rejection. The original
native UI suite is retained. No hardware timing/motion/thermal/flash evidence is
created by these tests. New build validation enforces ISR IRAM/no calls, existing
flash resource boundaries, flash-resident icons and a conservative 480KiB image.

## Archived milestone-1 build evidence

Both `display_approved` and baseline `display_v2` cross-compile and validate.
The native image is **366032 bytes** (357.5KiB), static RAM **45652/81920 bytes**
(44.6KiB), compared with baseline RAM42336 bytes. These are build measurements,
not runtime heap/stack/Wi-Fi qualification. Latest native SHA256:
`b78b517160f8d2122360a816b37a2d50c8307b86b9e562f2c56b79d907e1779d`.
Validation is recorded in `artifacts/display_validation_b78b517160f8.json`.

Both legacy and native C++ suites passed with ASan/UBSan. Five new motion-contract
tests and fourteen existing bootloader Python tests passed, alongside the SD
archive, app-only updater/USB session and cold/warm watchdog host mocks. The new
offline SD package is `motion_patch/sd_update_e74_b730c1a75856/UPDATE.BIN` and
contains the existing validated Marlin app, **not** a new motion feature build.
No deployment or general printer qualification is implied.

## Archived milestone-2 build evidence

- Native display image **368944 bytes**, static RAM **46144/81920 bytes**;
  SHA256 `f62ba25c4d5c72ce362358db543bab992a1604a7f7b5e6e4460c3dd9d35cc47b`.
- New motion image **115624 bytes**, static RAM **10792/15168 bytes**;
  **7256 bytes** of actual app-image headroom, still at0x08002000.
  SHA256 `e68d205f7d7bde0fd08f317ecfdaeae71ab61b50931152a784b6ee0f89f28dc2`.
- `artifacts/display_validation_f62ba25c4d5c.json` and
  `artifacts/motion_ui2_validation_e68d205f7d7b.json` record the audits. The latter
  checks all load sections, vectors, PID owner storage, app boundaries and absence
  of linked flash/option writers. These checks do not prove bootability.
- Workspace-only package: `motion_patch/sd_update_e74_e68d205f7d7b/UPDATE.BIN`,
  with hashes, manifest, patch and shared-source headers. No installed image changed.
- Native/legacy display suites pass ASan/UBSan, as do six actual-bridge variants,
  two relay variants, parser-offset regression and link tests. These cover paired
  validation/no partial changes, unsupported-peer gates, rate reports/drafts,
  homing masks, raw E/restoration/duplicates, PID ownership, input context/recovery
  holds and tramming ACK-not-completion.

Build the new motion environment with the same installed toolchain:

```sh
mkdir -p work/mpsm_v2_firmware/.build-tmp
TMPDIR="$PWD/work/mpsm_v2_firmware/.build-tmp" \
  work/mpsm_v2_firmware/.venv/bin/pio run -d work/mpsm_v2_firmware/Marlin-2.1.2.8 -e STM32F070CB_malyan_ui2
python3 -B work/mpsm_v2_firmware/tools/validate_motion_build.py
python3 -B work/mpsm_v2_firmware/motion_patch/package_candidate.py --environment STM32F070CB_malyan_ui2
```

Compiler scratch moved into this workspace because host `/tmp` is full; no
unrelated files, captures or recovery artifacts were deleted. Normal Wi-Fi, real
HTTP server, persistent storage, richer metadata and causal multi-segment
operations remain unfinished. Do not infer hardware approval.

## Archived milestone-3 build evidence

- Native display image **374016 bytes**, static RAM **46848/81920 bytes**;
  SHA256 `dadd97d8c0a9f8ee192580c83ade04e81362dc09f47f9595455013f9860a5627`.
- Motion image **119672 bytes**, static RAM **10860/15168 bytes**;
  **3208 bytes** actual remaining app-image flash. No boot-slot expansion or
  feature removal was used. SHA256
  `bf7fc94d45bf4db3a4034693ca7b94b0cdf9387390a75f95cebf587aef8bfe7c`.
- Audits: `artifacts/display_validation_dadd97d8c0a9.json`,
  `artifacts/motion_ui2_validation_bf7fc94d45bf.json`.
- Workspace-only app package:
  `motion_patch/sd_update_e74_bf7fc94d45bf/UPDATE.BIN`; includes contract headers,
  hashes, manifest and source patch. No installed firmware was updated.
- Legacy UI, native UI and new filament-sequence suites pass ASan/UBSan. Actual
  bridge mocks cover ordered identities, duplicates, capped speed, cancellation,
  quickstop/no false completion, passive expiry and foreign/unknown status. The
  UI tests cover both phase orders, multi-segment flow, ACK-not-progress, no replay
  after uncertain transport, operator release and no automatic heating/mode edits.

Motion flash headroom is now tight. Further protocol additions require measured
budgeting/refactoring; do not silently remove protections, change app address,
overwrite the8KiB bootloader or claim physical qualification from build success.

## Archived milestone-4 build evidence

- Display image **386704 bytes**, static RAM **50516/81920 bytes**; no framebuffer.
  SHA256 `51897c4c2d441a06fb82f8e32981c2400c99a749932c7ca0d763abb937997880`.
- Validation: `artifacts/display_validation_51897c4c2d44.json`; blank-region
  provenance: `artifacts/profile_storage_region.json`. The image remains below
  the conservative480KiB repeatable-update target; the journal is outside staging.
- Both display builds pass. Four C++ host suites pass ASan/UBSan, including journal
  interruption/fallback, CRC/index/name/ID/capacity, safe writes, collateral-byte
  preservation, saved timing/failure/cancel, native create/restore and horizontal
  keyboard/case/symbol/backspace/Done/Quit rendering within the3% inset.
- Motion firmware was not changed for this milestone. Its remaining app-image
  headroom is still3208 bytes. No controller/SD/programmer operation occurred.

Persistent storage is now authorized and implemented, not merely a RAM mock.
Actual flash timing/endurance/power-cut qualification and deployment remain
separate. Network setup, production HTTP access, full metadata/calibration/PID
features and typed update activation are still unfinished.

## Archived milestone-5 build evidence

- Native image **416688bytes**, static RAM **60240/81920bytes**, no framebuffer;
  SHA256 `fdc582761fe20eab5aa09781b90f5c97cd732da0e8518c141471e58bcf9324e8`.
- Audit: `artifacts/display_validation_fdc582761fe2.json`; compressed native HTML
  manifest: `artifacts/native_web_assets.json` (5821bytes gzip).
- Both display builds and five sanitizer suites pass. Desktop/390/320px host
  browser page checks pass, including native bounded-parser/command-owner Pause
  round-trip and no credential fields in the status response.
- Runtime station/socket memory is not physically qualified; a single-client
  parser/budget/deadline and free-heap guards are in source, not measured guarantees.
- Motion firmware/bootloader are unchanged. No GPIO/radio/device write occurred.

## Archived milestone-6 build evidence

- Native display image **422064bytes**, static RAM **60932/81920bytes**;
  SHA256 `606c2dbf6a33a530fa82867282b52441c06d1e6863e619ef6d8d124181d78d8a`.
- Motion image **120920bytes**, static RAM **10940/15168bytes**;
  **1960bytes** remaining actual app image. The8KiB boot slot remains excluded.
  SHA256 `7123bbf76d94bae64c3f1f2d73e1a9dfc7218813b84ecda12daa0929b0ec189d`.
- Audits: `artifacts/display_validation_606c2dbf6a33.json`,
  `artifacts/motion_ui2_validation_7123bbf76d94.json` and host-only browser record
  `artifacts/native_web_stage6_browser_validation.json`. Gzip HTML7126bytes.
- Both display/motion build environments, five C++ sanitizer suites, six actual
  bridge variants, actual timer/link/relay/parser regressions and five update
  contract tests pass. Browser Stop/warning/live editing and16mobile page/theme
  checks pass. Physical deployment/heap/motion/thermal/stop timing remain pending.
- Workspace-only e74 SD package:
  `motion_patch/sd_update_e74_7123bbf76d94/UPDATE.BIN`. No installed firmware changed.

## Archived milestone-7 build evidence

- Approved display **425696bytes**, static RAM **61640/81920bytes**, SHA256
  `75b17e559694e0d95d775cad83e91b4f0486af652af5e743bddc09d3439e5e69`;
  audit `artifacts/display_validation_75b17e559694.json`.
- Baseline `display_v2` retains hash
  `d615f1a5759e64a48b6aea265c252e4df615a8e7fbd374ec906badab1e47435f`.
- Both builds validate and all five sanitizer suites pass. New journal/native
  tests prove marker-only/no-erase behavior, preservation, power-interruption mocks,
  exact-byte approval binding, Cancel/offline/restore gates and no printer commands.
- Motion/bootloader/assets/credentials are unchanged. Motion headroom remains
  **1960bytes**. No device, UART, mounted SD or physical flash operation occurred.
- Physical flash/power-cut/runtime stack/heap/display/network evidence remains pending.

## Archived milestone-8 build evidence

- Approved display **434528bytes**, RAM **63308/81920bytes**, SHA256
  `d371696a3e01f6a3fcf021ae4fff5a0ebbfa640b77d0a6c3103fd29149f89924`;
  audit `artifacts/display_validation_d371696a3e01.json`. Gzip web7730bytes.
- Ordinary motion **122072bytes**, RAM **10988/15168bytes**, headroom **808bytes**;
  SHA256 `8af5aad5ec7b532984a2a82ff5eaa9cacad2923a08f219765f70083d666f5ca0`.
- Separate LTO experiment **107788bytes**, RAM **11084/15168bytes**, headroom
  **15092bytes**; SHA256
  `0e63ba45a6ecb33b77da4555a0aa2787763c655b4409640aafd06222c714a684`.
  Both preserve the8KiB boot slot/app base and pass the existing strict ELF/PID/
  no-flash-option-writer audits. No safety feature/configuration was removed.
- Both display, motion baseline/ordinary/LTO environments build. Six sanitizer
  suites, eight import tests, six bridge variants, timer/relay/parser/update
  regressions and21amended demo tests pass. Cached web bitmap/ETA and16mobile
  page/theme checks pass in host simulation, not on hardware.
- Firmware/OTA/vendor resources/SDK tail remain excluded; the journal accepts old
  v1 records and explicitly saved v2 appearance records. Credentials unchanged.
- No flashing, mounted-SD deployment, motor/heater or physical storage operation
  occurred. Physical qualification and all queued incomplete areas remain active.

## Latest milestone-9 evidence

- Approved display **440336bytes**, static RAM **64316/81920bytes**;
  SHA256 `f17eceb64d270db6ef9e6e8a3c41a41ab44edc0f8ef146f5d28f069c805418ee`;
  audit `artifacts/display_validation_f17eceb64d270.json`.
- Guided LTO motion **111092bytes**, static RAM **11208/15168bytes**;
  **11788bytes** actual image headroom; unchanged app base/boot slot.
  SHA256 `0fcde8dfc5b7fb28a36bd10b82283a79e90b0ba64e37826fbc130301231b9d57`;
  audit `artifacts/motion_ui2_validation_0fcde8dfc5b7.json`.
- Both display and ordinary/guided-LTO motion builds compile. Seven sanitizer
  suites, eight bridge variants,20updater tests and guarded relay/parser tests pass.
- Live inspection, failed SWD/USB-selection diagnostic and preserved-app return
  are documented in `GUIDED_CONTROLS.md`; do not label them candidate deployment
  or PID hardware qualification. No display access, heating/movement, protection
  write or firmware upload was attempted. Later reuse of the other agent's verified
  HELLO-held configuration passed two complete matching SWD backups; see
  `artifacts/motion_stage9_swd_boot_verified_20261011/snapshot_validation.json`.
  Running-app attach and new candidate/PID qualification remain unclaimed.
