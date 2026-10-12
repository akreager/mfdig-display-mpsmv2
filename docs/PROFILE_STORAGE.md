# Authorized ESP profile storage — native source milestones 4 and 7

The user explicitly authorized persistent ESP storage during implementation.
This milestone implements it in source and host mocks; **no device/flash write or
installation was performed**. First runtime writes still require explicit UI saves.

## Dedicated region, not filesystem formatting

Use physical flash **`[0x3F8000,0x3FA000)`**, sectors **1016/1017**, two4KiB banks.
`tools/audit_profile_region.py` checks both retained4194304-byte acquisition reads,
their equality and stock SHA256
`0909ea1f1b4f0c4f20f6cea592ae6673ee297bfc8c7790c1356b42aeb4dcaafb`, and proves
all8192 bytes were erased in those captures. Evidence is in
`artifacts/profile_storage_region.json` and the original flash-layout analysis.

This does not overlap:

- firmware and OTA staging `[0,0x100000)`;
- vendor assets `[0x100000,0x200000)`;
- observed vendor web resources `[0x200000,0x22A000)`;
- reserved Arduino EEPROM sector/SDK tail `[0x3FA000,0x400000)`.

The ESP adapter checks the exact4MiB device size and restricts reads/writes and
erase arguments to these two sectors. No filesystem is mounted or formatted,
EEPROM is not enabled, and OTA's original preservation range remains unchanged.
Do **not** later mount/format the default full linker filesystem over vendor data
or this journal. A full-chip restore/composite based on the original stock dump
would deliberately roll back profiles; preserve current journal bytes when composing
future preservation images from fresh verified reads.

## Records and commits

`filament_library.*` has at most five actual records; defaults are PLA200/60C,
PETG230/70C, ABS250/80C. Default lengths are20/5/10/20mm in fast-load, slow-load,
slow-unload, fast-unload order. Names are seven printable English ASCII characters,
case-insensitive unique, with stable32-bit IDs. Names never select paths, addresses
or filenames. Deleting the last profile is refused. Reset intentionally restores
factory IDs, while the next custom ID remains monotonic.

Each40-byte `FLM1` record has explicit little-endian version/length/ID/name,
bounded targets/K/lengths and CRC32; the separate64-byte `FLI1` index has ordered
IDs, active ID, next ID, revision and CRC32. Restore validates the whole library
before replacing RAM state. Unknown version/CRC/IDs/names/bounds fail closed.

The concrete store keeps logically independent records in a bounded1024-byte
journal snapshot. A group stages all changes in RAM, writes only the **inactive**
bank, verifies the body/CRC, then programs the four-byte commit marker last and
validates the committed snapshot. The active bank is never erased during that
commit. Grouped save-all and index publication use one snapshot/erase, not one
erase per profile. Index replacement drops only unreferenced keys inside this
owned store, allowing repeated create/delete without filling it with orphans.

Only a verified commit returns success. A failed/ambiguous physical write disables
the store until a read-only reopen/reboot, preventing automatic mutation retries.
With a prior valid bank, host interruption tests recover old or fully new data.
**If the first-ever write tears before any valid bank exists**, storage is blocked
and RAM defaults remain available; unknown/incomplete bytes are preserved, not
automatically erased. Milestone7 adds explicit completion of a fully verified
prepared snapshot; incomplete bodies remain blocked and preserved (see below).
Real power-cut/endurance behavior is not physically qualified by these mocks.

Startup only scans/restores data. It never formats, writes defaults, heats, homes,
extrudes or replays a prior operation. Writes check fresh idle/nonmoving printer
state and refuse updater/bridge/pending/extrusion ownership. Residual heat is allowed;
these are short data writes, not firmware activation. These checks are software
interlocks, not proof against electrical faults or unobserved state changes.

## Native UI and notices

Profile Manager supports select/create/rename/delete/reset; delete/reset/save-library
use Cancel-default **Confirm Changes**, binding acceptance to the same library
revision and profile ID. Preheat settings edit drafts and commit only via Save
Settings. Loading saves target the active record or confirmed independent copies
to all profiles. Unsupported/unavailable storage never fabricates Saved.

Successful verified saves show a nonblocking **Saved** title for exactly2seconds.
Failures clear the notice; cancellations don't generate it. Dirty/unpersisted values
retain the RAM badge. File/save failures do not enable or issue printer commands.
Storage errors remain fail-closed; RAM editing does not imply persistence.

The native universal rotary entry now has Edit field/Done/Cancel, empty Done gating,
lowercase `a` on first edit, a scoped2s horizontal control carousel, case/letter
retention, digits-first English QWERTY punctuation, repeated Backspace, and accepted
Done/Quit. The field remains visible on errors and confirmations. Native lowercase
glyphs are distinct, characters are rendered70px high, and menu text remains35px
inside the3% inset. Unicode/locale-specific symbol entry remains a later extension.
External print takeover suspends rather than silently discards the name draft.

The profile journal deliberately stores **no Wi-Fi passwords**, session tokens,
motion jobs or update authorization. RAM-only saved-network policy is unchanged.
Appearance persistence was added in milestone8 as a separate v2 journal record,
not in the filament schema; further native settings remain future work.

## Host validation

```sh
python3 -B work/mpsm_v2_firmware/tools/audit_profile_region.py
cmake --build work/mpsm_v2_firmware/tests/ui/build-approved-sanitize
ctest --test-dir work/mpsm_v2_firmware/tests/ui/build-approved-sanitize --output-on-failure
```

Tests exercise stable IDs/capacity/names/CRC/index, separate settings records,
fresh restore, swapped-name grouped updates, garbage collection, erase/body/commit
interruptions, safe-state refusal, unknown first-use data, collateral-byte
preservation, keyboard/banks/case/backspace/confirm, Saved duration/failure/cancel,
and native CRUD with **zero motion/heating submissions**. They use in-memory NOR
mocks only; firmware cross-compilation is not installation or physical evidence.

## Milestone 7 — explicit, no-erase commit recovery

**MPSM-UI1-0.2.6-stage7** adds Settings → Maintenance → Profile Storage to the
opt-in approved frontend. Entering this page does **not** enable update maintenance,
an AP, remote authorization, heating or motion. There is no web repair/restore API.

The page distinguishes Ready, Blank, Verified unfinished commit, Unknown data
preserved, Read failed, Wrong flash size and Outcome unknown. **Recheck Storage**
is read-only: it reopens the two-bank journal and updates the inspection result.
It neither commits defaults nor silently replaces the current RAM library.
It remains usable with an offline link, but refuses updater/pending/extrusion
ownership. Recovery and RAM restoration require fresh idle/nonmoving printer state.

**Recover Commit** is enabled only when all these checks succeed:

- the physical device reports the exact4MiB geometry;
- there is no valid committed bank and exactly one recognizable prepared body;
- its v1 header, nonzero generation, slot lengths/keys, body CRC, record CRCs,
  index references, complete library bounds and cross-profile names are valid;
- reserved bytes/padding are canonical zero, with no orphan or missing records;
- its unused3KiB tail and the entire other4KiB bank are erased;
- the absent/partial commit marker has only NOR-compatible bits left to program.

After Cancel-default **Confirm Changes**, the backend revalidates geometry,
the exact cached canonical record/index bytes, generation/marker and both erased
regions. Confirmation also binds the inspection revision and current RAM library
revision/active ID. Changed bytes, a second candidate, unknown data, read errors,
future schemas, stale context or unsafe printer state refuse without erasing.

**A CRC is not an exact snapshot identity.** Internally CRC-valid record edits can
leave the outer journal CRC unchanged because of nested CRC residues. A regression
test exposed this case. Recovery therefore compares every inspected key/length/
record/index byte, using the existing staged snapshot RAM, not just the outer CRC
or a second full image allocation. CRC remains an integrity check, not authentication.

The only recovery mutation is a single four-byte commit-marker write at
`0x3F83FC` or `0x3F93FC`, followed by canonical readback and exact snapshot validation.
There is **no erase call, body rewrite, filesystem mount/format, EEPROM write or
default-profile creation** in recovery. All other journal bytes are unchanged.
The existing ESP IO adapter still restricts physical writes to the authorized range
and checks safe-state ownership again immediately before programming.

The RAM library stays unchanged after recovery. **Restore Saved Profiles** is a
separate Cancel-default **Confirm Changes** action warning that unsaved RAM edits
will be lost. It atomically validates/restores the saved library without flash
mutation. Failure preserves current RAM. Recheck, recovery and restore do not
show **Saved**: that two-second notice remains reserved for explicit verified saves.

Every attempted completion consumes its inspection context. A failed/ambiguous
marker write or readback sets Outcome unknown and disables further writes. There
is no automatic repair retry, even if all four marker bytes physically landed.
An explicit read-only Recheck or reboot can discover a completed bank or identify
the still-prepared body; any further mutation requires a fresh local confirmation.

**Deliberate limitation:** a torn body/CRC, only a recognizable header, unknown
nonblank bytes, two prepared candidates or dirty tails do not prove an intact owned
snapshot. They remain preserved and unavailable, not “repaired” by discarding them.
There is no destructive force-format/discard button. Offline evidence/backup and
separately approved service handling would be needed before any such action.

## Milestone-7 evidence and remaining qualification

All five C++ suites pass ASan/UBSan, including actual journal and native menu tests:
single marker-only write, both bank addresses, exact collateral-byte preservation,
marker interruption after0/1/2/3/4 bytes, failed readback, unsafe/geometry/read-error
refusal, unknown/tail/ambiguous/missing-index/duplicate-name/schema rejection,
changed valid snapshot with colliding nested CRCs, Cancel, stale inspection,
separate RAM restore, offline gating, no false Saved and zero printer submissions.
Evidence summary: `artifacts/profile_recovery_stage7_validation.json`.

Both display builds cross-compile and validate. Latest approved image:
**425696bytes**, static RAM **61640/81920bytes**, SHA256
`75b17e559694e0d95d775cad83e91b4f0486af652af5e743bddc09d3439e5e69`;
audit `artifacts/display_validation_75b17e559694.json`. The two-scanline renderer,
region boundaries and normal Wi-Fi-off startup remain unchanged. Baseline
`display_v2` keeps its prior binary hash. Motion firmware/bootloader are unchanged;
the latest motion candidate still has1960bytes of actual image headroom.

No device was flashed, provisioned or physically repaired. Real flash timing,
endurance, partial-bit programming/power cuts, stack/heap and concurrent radio/
display latency still need separately authorized hardware qualification. An
in-memory NOR cut test is not proof of a physical Winbond programming outcome.

## Milestone 8 appearance record and migration

**Save Appearance** explicitly commits the current native light/dark theme. Merely
changing theme remains a RAM edit; startup restores preferences read-only. A verified
save uses the normal two-second Saved notice and does not mark dirty filament
profiles as saved or silently publish their defaults/edits.

The independent32-byte `FAP1` record uses reserved key`0xFFFFFFFF` (never a valid
filament ID), explicit version/length/theme, zero reserved bytes and CRC32. Journal
v2 is emitted only when that record exists. Existing v1 profile journals load
without automatic migration/write. Snapshot capacity is12slots to accommodate
old/new five-record groups, index and preference; the1024-byte image, marker offset,
two-sector region and excluded ranges are unchanged. Index garbage collection
preserves the independent preference record.

A preferences-only first save is valid and does not invent saved filament records;
the next explicit profile save creates the actual library. Its fully verified torn
commit can use the same no-erase recovery. Cross-record/index validation and exact
prepared-snapshot comparison still apply. Tests cover v1/v2 preservation, theme
survival across profile CRUD/GC, startup reads, preference-only recovery and no
printer submissions. **Rollback caveat:** older native journal readers may fall
back to an older v1 bank or preserve/block v2-only data; do not assume older
firmware understands the new preference format. Preserve fresh raw journal backups
before any separately authorized downgrade/restore.

Current milestone8 resource/evidence figures are in `PRINT_METADATA.md`; the
milestone7 figures above are archived history, not the latest image.
