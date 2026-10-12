# Revision 03 — menus, live controls and calibration

This supersedes Revision 02's menu/profile defaults. All changes remain in the
offline demo: no physical motion, heater commands, firmware writes or programmer
access. Physical sizing remains 79 × 39.5 mm with the 3% inset.

## Implemented structure

- Main: Start Print → Prepare → Settings.
- Prepare: Move Axes → Filament Controls → Bed Leveling.
- Move Axes: Home Axes → X → Y → Z. Individual unhomed axes are unavailable
  unless an explicitly approved, temporary relative override is active.
- Home: existing All/X/Y/Z order, then Force relative home override.
- Filament: Filament Settings → Preheat → Extruder Control → Load/Unload Filament.
- Extruder Control has one Move Extruder session, not separate Extrude/Retract
  buttons. Clockwise moves E positive, counterclockwise negative; each entry starts
  its display at relative zero from the current E position. It does not send G92,
  M82/M83 or reset the printer's E coordinate. The two-second step configuration
  returns to the same session, with an E increment independent of XYZ movement.
  Cold/busy/stale conditions stop new requests; lengths are bounded per packet.
- Preheat: active preset → heaters off → nozzle target → bed target.
- Filament Settings: Active Filament → Preheat Settings → Filament Loading →
  Linear Advance.
- Active Filament: select → create → rename → delete → reset. Delete and reset
  require acceptance. There are three initial defaults (PLA/PETG/ABS), no empty
  D/E rows, at most five actual records, and names are limited to seven characters.
- Print pages contain exactly three controls:
  1. Pause/Resume, Stop, Preview.
  2. Print Rate, Flow Rate, Babystepping.
  3. Nozzle Target, Bed Target, Cooling.

Back is additional where appropriate; the print root still has no Back and is
never listed on the idle main menu. Print submenus return only to print controls.
Stop Print now requires confirmation, Cancel selected by default. Cancellation
retains the running/paused job and heater targets; acceptance is bound to the
same job identity/epoch and fresh state. Actual firmware must remain in its
stopping state until observed completion, not treat a request ACK as idle.

## Live Z adjustment

Starting Z tuning shows the requested bed/hotend damage warning, with Cancel
selected by default. After acceptance, **each detent sends a BABYSTEP request
immediately**. There is no per-adjustment Apply or confirmation. Clicking Finish
only leaves the live control; it does not undo movement. Recording the resulting
delta is optional afterwards and never automatically replays on restart.

The model enforces ±2 mm total and splits larger input batches into the existing
0.1 mm/request ceiling. Stale/fault/unhomed states stop new requests. The current
paired UI1 backend already has physical BABYSTEP support, but the real port must
retain bounded/coalesced serial delivery and deduplication without retrying an
uncertain movement. The UI's displayed delta is not a measured nozzle position.
Do not call this recording a persisted probe/home offset without a real motion
calibration/storage contract.

## Two-second increment controls

An active axis session holds the button for two seconds to enter its step
configuration. At or above 1 mm, increments are 1 mm. Below 1 mm, they are 0.1 mm.
The floor is 0.1 mm; the demo ceiling is 20 mm. Editing the step emits no movement.
Return restores the same active axis. Z moves larger than the existing 5 mm packet
limit are split into bounded pieces, not silently displayed as a different step.

The same hold works in filament length editors, adjusting the extrusion increment
without moving E0. Length changes are drafts until the requested Save action.
The real input router must keep these scoped holds separate from the existing
8/12-second firmware-recovery gestures and must not change GPIO0 boot straps.

## Relative-home override: conditional / high risk

The demo accepts a damage warning before creating a **local relative origin**.
It does not mark axes physically homed or enable print/ABL/tramming. Native homing
flags remain false. Relative travel is limited to a provisional ±20 mm envelope;
the lease expires after 60 seconds, link/fault loss or job start, and real homing
clears it. It is never persisted or restored on boot.

This is not safe to implement by pretending G92 means "trusted/homed", nor by
globally turning off endstops/soft limits. The existing UI1 bridge rejects ordinary
jogs unless all axes are trusted. A real implementation needs a dedicated,
versioned, bounded relative-manual session owned by the motion controller, with
confirmed coordinates explicitly distinguished from an arbitrary origin. With
unknown position, even a small relative move can collide. The demo requires idle /
stopped operation; it does **not** unlock XYZ travel while a print is queued or
running. Stop the job first. Per-axis normal homing/movement also needs the legacy
all-axes gate reviewed against a negotiated capability before individual-axis
readiness can be used on-system.

## Profiles and individual settings records

The active profile has its own hotend/bed draft settings, load-fast/load-slow and
unload-slow/unload-fast lengths. Save Settings commits the preheat pair. Loading
offers Save to active profile or Save to all profiles. Save-all first presents a
Cancel-default **Confirm Changes** dialog and freezes the intended values/profile
IDs; cancelling writes nothing. Acceptance copies independent records and writes
each individual record, not a shared mutable loading object. A changed profile
library requires a fresh confirmation rather than silently widening the write.

Confirmation wording now distinguishes semantics. Data saves, resets and profile
deletions use **Confirm Changes** with neutral text, Stop uses **Confirm Stop**,
and only damage-capable live Z, relative origin and automatic calibration actions
use **Accept risk** and warning color. The bottom info bar is ordered **Hotend →
Bed → Filament**, with the seven-character-capable filament badge at the end.

Browser storage uses a small library index plus distinct `mpsm-filament-file-ID`
records. Stable IDs, not user-entered names, choose the storage keys. Rename does
not change identity. Empty default fourth/fifth slots are not fabricated; an
explicitly modified/active legacy CUST record is preserved during migration.
Delete cannot remove the last profile. Reset is an intentional confirmed return
to the three defaults. Saved Wi-Fi passwords remain separate RAM-only records.

For the target, individual versioned files/records are feasible within the 4 MiB
flash, but the current application deliberately does not mount/format a filesystem.
Allocate an approved preservation-aware region first; do not format over vendor
assets or SDK sectors. Each file needs bounds/version/CRC and transactional
replacement. Saving all records individually is not automatically an all-or-none
transaction across a power loss. Measure wear and the current 1 MiB OTA staging
window; a host demo does not establish embedded build fit.

## Filament sequence: important requested-speed limit

Configured stage order and requested speeds are exactly:

| Operation | Stage 1 | Stage 2 |
|---|---|---|
| Load | Fast length at reported E firmware ceiling | Slow length at min(5 mm/s, ceiling) |
| Unload | Slow length at min(10 mm/s, ceiling) | Fast length at reported E firmware ceiling |

**The actual supplied motion configuration caps E0 at 25 mm/s**
(`motion_patch/effective_config.json`, DEFAULT_MAX_FEEDRATE). The user's later
correction supersedes the earlier100mm/s target: stock-hotend/Bowden/BMG-clone
configuration must not be represented as supporting100mm/s. Fast stages now use
the reported E ceiling, slow stages are capped too, and reductions while running
apply to each subsequent segment. No UI silently raises M203 or uses a100 fallback.

High-speed insertion must end before it reaches a constrained hotend; nozzle
extrusion at 100 mm/s filament speed is not a normal stock melt-flow capability.
Tube length, gear torque, filament and hotend geometry need physical qualification.
Even firmware-capped speeds are not proof against grinding/skipping or a measured
hotend melt-flow rating. The 5/10mm/s slow values are upper bounds, not overrides.
Lengths default conservatively until measured. Cold extrusion stays blocked.

Current UI1 E jogs are limited to 20 mm/request. The demo uses cancellable stages
and segments at that bound. A real operation must advance on causal completion /
capacity feedback, not assume ACK means completion, and must not replay ambiguous
extrusion after reconnect. Preserve the printer's G90/G91 and extrusion modes.

## Motor configuration and guided E0 calibration

Maintenance now includes X/Y/Z/E0 steps/mm from the controller handshake. Edits
are explicit runtime actions, not hidden physical moves or automatic EEPROM saves.
Changing XYZ scale invalidates its simulated geometric trust until real homing.
Marlin ExtUI already provides get/setAxisSteps_per_mm; UI1 needs new bounded
query/set operations, planner-idle ownership and real pulse-rate validation.
EEPROM is disabled in the current motion build, so persistent motor calibration
is a separate storage feature, not an assumed M500.

The E0 guide:

1. Confirms the automatic heating/homing/Z-lift procedure.
2. Preheats to a valid active-profile target (or a configurable 200°C fallback).
3. Homes XYZ, then moves Z to **80 mm**, rejecting insufficient reported Z travel.
4. Asks the user to measure from one fixed extruder-inlet reference and mark
   the filament at **120 mm**.
5. Extrudes **100 mm** slowly in bounded segments, respecting the E feed limit.
6. Accepts the remaining distance, initially **20.00 mm**, in **0.01 mm** detents.
   Click calculates. A two-second hold exposes Calculate/Edit/Cancel so a bad
   measurement cannot trap the rotary control.
7. Computes `new E steps/mm = old E steps/mm × 100 / (120 − remaining mm)`.
8. Displays the proposal and applies it only on explicit selection. For an old
   value of 411 and a 30 mm remainder, the proposal is about **456.67 steps/mm**.

Invalid/zero/near-zero actual extrusion and out-of-range results are rejected.
Cancel/link/fault/job takeover turns off the guide-owned heater request and
discards the operation; no movement is replayed. Real implementation must wait
for actual homing/lift/extrusion completion, preserve thermal/fan/watchdog behavior,
and measure raw filament millimeters without an unknown M220/M221/volumetric
multiplier distorting calibration. It must not change global modes behind another
sender's job. The guide is simulated here, not a measured hardware calibration.

## Other corrections

- Backspace stays in the text edit carousel for repeated deletion.
- Review connection can delete a saved network's RAM credentials. Forgetting it
  does not force a working connection to disconnect.
- Firmware Info shows the attached-controller INFO/version from the handshake
  preamble, not a hardcoded claim. The local mock explicitly reports itself as
  a mock Marlin UI1 build. Repeated unchanged preambles do not overwrite newly
  applied runtime steps; a real reconnect must reacquire controller state.
- Separate/combined fan role reporting, 8 KiB print-icon caching, approximate
  slicer ETA and the previous safety/ownership requirements are retained.

## PID cooldown and save feedback follow-up

Choosing a PID tune while either heater has a nonzero target or either actual
reading is above 35°C now offers a neutral, Cancel-default cooldown confirmation.
Acceptance turns **both** targets off and reserves a cancellable pending tune.
The display shows both readings; the selected heater/target are frozen. Autotune
starts automatically only once **both hotend and bed are ≤35°C**, using fresh,
finite telemetry. Waiting does not advance the tuning progress or fabricate a
result. Cancel, link/fault loss, changed connection generation, or a conflicting
new heater target discards the pending operation; it is never replayed on reconnect.
Actual motion firmware needs the same pending-operation ownership and freshness
checks, not just a display-side timer. Cooling preserves thermostatic fan safety.

Linear Advance now has a single menu entry in **Filament Settings**. Bed Leveling
and the desktop direct shortcut no longer link to it. Unsupported firmware still
greys out that one capability-dependent entry.

Every successful save uses the shared **Saved** notice for two seconds. It
temporarily occupies the heading area so it does not interrupt the bottom
Hotend/Bed/Filament data or cover the controls; the wheel remains responsive.
Expiration triggers a region update even when telemetry is otherwise static.
Cancelled confirmations and failed storage callbacks do not show Saved. On real
hardware, trigger it only after the persistence operation succeeds, not merely
after enqueueing a flash write. Critical warnings take display priority.

## Start Print sorting

Start Print defaults to **Folders Shown First / Alphabetical Asc**. Settings →
Appearance → Sort mode independently controls folder placement (Shown First or
Shown Last) and ordering (Alphabetical Asc/Dec or Modified Date Asc/Dec). Each
directory/file group is sorted separately; changing ordering never reverses
folder placement. Alphabetical sorting is case-insensitive English collation,
with deterministic name/identity tie breaks. Invalid or missing dates always
remain at the end of their own group, in alphabetical order. Parent navigation
stays first and is not treated as an ordinary folder.

Preferences persist through the existing save path and show the two-second Saved
notice. Sorting copies the displayed list; it never mutates the backing inventory
or substitutes a visual row number for a file's original identity. Host G-code
imports retain File.lastModified; a sliced-3MF plate inherits the uploaded
container's modification time. Mock Orca uploads preserve their optional RRF
`time` parameter. Sample dates are explicit fixture metadata, not invented dates
for unknown entries. The local mock interprets timezone-less RRF timestamps in
UTC for stable tests; real FAT dates require a consistent printer timezone policy.

The current UI1 paged listing does not report modification timestamps or globally
sorted cursors. On-system date/global sorting therefore needs a versioned motion-
board listing extension (dates plus sort/cursor behavior), preserving generation-
bound selection. Sorting only one received page is not global directory sorting,
and buffering an unbounded SD inventory on the ESP8266 is not an acceptable
shortcut. This host demo uses its bounded mock inventory; no SD access is performed.
