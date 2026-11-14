# Active UI/storage corrections — continuation, not completion

## Latest — combined source validation PASSED

All three agents finished; parent integrated blue web assets, matched cold0..35C
gates and refresh duringStep editing. Final display build/audit487168bytes,
SHA9b91825a7201ed95f4b67f92a7ac3caa1669d724ed5a3ee31b680d9e44090010,
RAM67236,4352bytes below unchanged491520cap. Display12hostchecks/16native suites,
motion18hostchecks,4ISR-bound/no-call regressions, shared16snapshot equality and
diff whitespace checks all passed. Defaultmotion build/audit119384/RAM11628,
SHAaf23b00a013f13273712bc0289b141d1d86ced06c9bd68c0d0cbf2231821b0a9.
Opt-in onchip layout audit124380/RAM12724,548appheadroom remainsvalid; ROMshim
independent parent62cases/2negativelinkerfixtures and712/864byte audits passed.
Current e74defaultbinary stillbyte-identical.

Evidence summary at workspace `archive/migration/ui-fixes-final-verification_20261012.json`.
No hardware, deployment, commit or publishing occurred. UI fixes/blue/Z/save
integration are source-complete and validated, not installed; onchip architecture
still needs explicitSD/MB1 tradeoff, reserved-range migration, exactUID ROM host
and energy-isolated heater-pin/clock/watchdog/recovery qualification. Do not run
an automatic nextflash or infer ROM safety from priorLOW writes. ADCblock remains.

Earlier sections below are chronological investigation notes, superseded by the
latest source proof and `motion-firmware/docs/mpsm/Z_ZERO_PERSISTENCE_CANDIDATES.md`.

User requests: E0 max-mm/s must not leave all motor options grey; unchanged title
and temperature bar must survive scrolling/menu changes; cold/unhomed G-code must
be selectable/startable with file-authored startup; tramming must offer homing;
positive physical print Z zero must use an existing Marlin feature. New steering:
**real persistent saves, never "RAM saved"**, prioritize STM32 flash, FAT-backed
storage allowed if chip room is infeasible; investigate ROM DFU for loader space.
Latest requests: blue/neon-blue accents (both themes) to match encoder LEDs; user
explicitly authorized parallel subagents to accelerate the work.

## Parallel ownership / integration contract

- Display agent `ses_ecf2b166fffeKzWE2ouoHRn922`: display app/tests, Z/verified-save
  GUI and blue palette. Excludes common/manifests/platformio/validation/docs.
- Motion agent `ses_ecf2a8363ffeVlp5aVrtAKZxrw`: motion firmware, storage, revision
  coverage, actual-source mocks and sizing/relocated-app feasibility. Excludes
  common/manifests, bootloader and display.
- ROM agent `ses_ecf2a0607ffeZAXNpRf858P6eB`: bootloader-only ROM shim/2KiB
  feasibility, normal GPIO/watchdog/vector safety, no powered ROM assumptions.
- Parent coordinates common/manifests/docs, protocol consistency, target-build
  guards/ISR auditing and final combined validation. All work host-only, no
  hardware, resets, flash, power-cycle, SD access, actuator requests or publishing.

Agreed protocol: CFG schema1 legacy14 fields; schema2 exactly16 fields (schema,
revision,13 values including positive Zzero at motors[12], effective logicalZmax).
Feature64HomeOffset,128PersistentSettings. `SETTINGS_SAVE` payload`token,revision`;
ACK plus actual `SETTINGS_RESULT` payload`token,success(0|1),generation`. Only
matching actual success/nonzero generation with ACK can show2s Saved; handle
reply-before-ACK and lost outcomes without mutation replay. Save revision must
cover PID/other relevant persisted parameters, not just motors. Parent updated
both shared manifests for new guided_controls hashca58d1f37b50538eb7de321e5c3ac4379e51ca8b95d0ac3686dcda3d44da394b.

No agent result is yet claimed complete; await completion notifications rather
than polling or duplicating their owned work. Latest SD prototype build before
Z edits failed by1404bytes; no fitted storage candidate yet.

ROM agent completed: opt-in one-page shim712bytes withoutROM,864bytes with bench
ROM;48-vector/zero-C-RAM/no-undefined-symbol ELF audits and30/32native sanitizer
cases passed, negative code/RAM-overflow fixtures passed. Currente74default still
byte-identical. App integration requires **initialSP20003ff0 and top16SRAM mailbox
reservation** (forwarded to motionagent). ROM can releaseheaterPB6/PB7 gates;
prototype dropsSDupdates/MB1 and needs an explicit architecture decision and
energy-isolated exact-board qualification before deployment. Parent independently
reran opt-in build/audit/native tests; all passed. All agents have now completed.

Display agent proof:12 checks/16native tests, old/newCFG2 and Z range/revision/
readback, explicit save-all ACK+matching verified result, no falseSaved or replay,
blue/neon-blue boththemes with amberwarnings. Lossless sparse font preserves288
metrics/25369decodedbitmap bytes. Target487152/RAM67236 beforeparentweb regeneration.
Parent integratedweb-blue gzip, tightened cold gates tofinite0..35 bounds, keeps
offset refresh active inStep editor, and is running final tests/build/audits.

Motion agent proof:18hostchecks includingactual-source Flash/FAT/Marlin mocks,
M206homing survival/logical coordinates/tram, full-native-serializer fingerprint
revision, fresh explicit SETTINGS_SAVE result/readback with cachedduplicate only,
nativeM500/M501/M502 safety/trust. DefaultguidedBIN119384/RAM11628 auditpassed;
8KiBloader+flash overflow5596, retainedloader+FAT overflow2556; relocatedoptin
flash candidateBIN124380/RAM12724 with548headroom andexplicitELFauditpassed.
See motion-firmware/docs/mpsm/Z_ZERO_PERSISTENCE_CANDIDATES.md. Sharedpackages
unchanged; no hardware. Savebackendfit is source-only, architecture still gated.

Server-restart recovery: all three child sessions resumed with their existing
session IDs and file ownership; uncommitted edits were preserved. Canceled old
native-web preview listeners need not be restarted. Parent changed only web CSS
to blue/light/neon-dark accents; gzip header regeneration waits until display
agent finishes app edits. Parent added ELF-function bound/no-call helper and four
host regressions (all passed), including real-call rejection vs trailing literal
data. Final combined candidate still awaits agent results and joint audits.

## Implemented source / verified so far

- Motor menus/edit/confirmation request actual MOTION_CFG every1500ms so the5s
  validity lease doesn't expire during normal editing. No stale guessed values.
- Scene pageKey is menu identity, not option viewport. Menu transitions erase
  only option bands; unchanged footer remains intact through menu/Print geometry
  changes. Header/footer changes are direct pixel diffs.2px old-outline ordering,
  fixed temperature cells, empty slots, two RGB565 scanlines remain.
- File launch no longer requires pre-homed axes. Idle/fresh/media/generation/
  correct-G-code/owner/fault gates remain; real extrusion/jog guards are unchanged.
- Tramming has fixed Home All Axes, four corners and Back; explicit homing-needed
  message, corners disabled while unhomed/busy. No automatic corner move after ACK.
- Regression tests prove viewport/footer/title-write behavior, long E0 editor
  refresh, cold/unhomed launch with protected actual jogs, and tramming home offer.
  Last full display host run: all12 checks passed (before HomeOffset feature edit).
- Font glyph offsets narrowed32→16bits: all288 metrics and25369 bitmap bytes are
  unchanged (bitmap SHA968083e636126eb8bb787c6dca83533c990c44c5fc8cf0d7efab4d2ce4bcb9a5).
  Runtime struct12→8bytes; bounds/static assertions; no font/size/character removal.
  Source display built490176bytes/RAM66732 under unchanged491520cap.
- Encoder ISR audit falsely included following Xtensa literal pool after glyph
  layout shift. Audit now uses actual ELF symbol size (190bytes), not blank-line
  separation, retaining no-call/IRAM checks. No ISR implementation changed.
- One test ignored TMPDIR and filled/tmp/opencode; corrected to workspace temp.

## Incomplete / do not deploy

Motion/GUI changes are **uncommitted/unpushed** and not hardware deployed. Default
hardware stays Net40 df5f +motion94aa +loadere74. No target operation is running.
ADC instability still blocks heating/mechanics. Current source is a work in
progress, not a coherent frozen candidate.

- Existing Marlin **M206 home_offset** is the correct basis: positive physical
  print-zero P corresponds to home_offset.z=-P; unlike G92 position_shift it
  survives G28 and is included in Marlin's EEPROM serializer. Not M851/probe or
  live babystep. Native homing baseline remains unchanged.
- MCU bridge edits have started:13 observed motor fields (extra physicalZzero),
  MOTION_CFG schema2 with extra Zzero/effectiveZmax; compact numeric formatting;
  logical XYZ telemetry; tramming paper/lift uses RAW_Z_POSITION conversions;
  feature64 HomeOffset and128 PersistentSettings. **ESP parser/menu and actual-source
  motion mocks must now be updated before tests/build/candidate admission.**
- Shared guided_controls.hpp changed identically in both repositories; update
  bothSHARED_SOURCES.json hashes after coherent protocol tests, not by bypassing
  the manifest test. Motor observed array was increased12→13.
- Actual MCU persistent backend prototype: `Marlin/src/HAL/STM32/mpsm_settings.cpp`,
  portable `motion_patch/settings_journal.hpp`, tests/settings_journal_tests.*.
  Two2KiB slots, bounded1KiB RAM snapshot, generation+CRC32+last commit halfword,
  read-only startup, previous record preserved on partial/corrupt commit, foreign
  bytes/unsafe/bounds refusal. Host cut-point tests passed before latestIO.good edit;
  rerun. Backend wraps Marlin PersistentStore/serialization, no bespoke Z datum.
- Native Marlin erroneously discards access_finish() and returns successful_load
  when access_start fails; corrected bool propagation and ERR_EEPROM_CORRUPT.
  Raw-transfer noinline factoring is an optimization trial (56byte gain); direct
  PersistentStore noinline was worse and reverted.
- Opt-in STM32F070CB_malyan_ui2_settings has a116KiB linker reservation at upper
  flash; overflow trials4516,5116 (reverted),4460bytes. No updater bounds changed
  and no storage region initialized on hardware. Current app occupies part of the
  proposed region; migration must explicitly account for that before erasing.
- Opt-in STM32F070CB_malyan_ui2_sdsettings wraps the same snapshot journal in FAT
  MPSM0.DAT/MPSM1.DAT with dirty-only writes, sync/cache-invalidation readback and
  unknown-file refusal. First compile (before latestZ edits) exceeded120KiB app
  by1404bytes. SD-specific actual-source mocks/fault tests remain mandatory; do
  not claim power-cut atomicity for FAT sectors/directories. No SD card accessed.
- No persistent Save UI1 request/result or GUI Save Settings control exists yet.
  Must return actual verified store result, not merely ACK. Freeze intended config
  revision/state, no replay, only then show nonblocking Saved for2s. Include PID/
  other persisted variables in revision/fingerprint, not just motor values.
- ROM DFU research: `../bootloader/ROM_DFU_FEASIBILITY.md`. ExactF070xB supports
  DFU, supported8MHz HSE; potential2KiB shim reclaims6KiB. **ROM I2C1 PB6/PB7
  conflict with heater pins**: cannot assume LOW persists; bench with heater/motor
  energy isolated before any powered DFU. No loader alteration/ROM jump performed.

## Next

1. Complete schema2/HomeOffset/Save UI and mocks, retain old schema1 compatibility.
2. Re-run native journal tests (IO.good now required) and store error-propagation tests.
3. Measure a source-only2KiB ROM shim/relocated app layout to assess on-chip room,
   without changing installed bootloader. Consider documented GPIO risk before
   choosing a deployment architecture; SD fallback still needs1404+ bytes saving.
4. Keep display≤491520, boot≤8192 and enforce real app/storage boundaries. Build/
   audit coherent paired candidate; no automatic hardware deployment or reboot.
