# Native pre-launch metadata and capped extrusion — milestone 8

Source revision **MPSM-UI1-0.2.7-stage8**, motion **controls-v5**. This batch is
implemented/build-tested, not a complete approved UI or physical qualification.
No device, UART, mounted SD, motor, heater or physical flash was accessed.

## User correction: extrusion always respects the firmware ceiling

The earlier100mm/s fast-stage request is superseded. It is not an achievable
stock-hotend/Bowden/BMG-clone target and no UI assumes a replacement extruder changes
the hotend's melt-flow limits. Fast stages now request the fresh reported E ceiling;
slow load/unload are capped at min(5/10, that ceiling). Client targets are rounded
**down** to wire precision; missing/stale/invalid/too-low limits disable work rather
than substituting25/100. Segment length and60second duration bounds also apply.

Motion independently rereads and caps against the actual planner E max feedrate
for each accepted block. An intervening limit reduction therefore cannot be bypassed
by an older UI report. Nothing automatically edits M203, flow/volumetric factors,
modes, origins or cold-extrusion settings. The old wire parser's100mm/s maximum
remains a compatibility ceiling, **not** a fast-stage target or physical rating.
Emitted-step completion receipts still do not prove mechanical filament travel.
The LCD demo follows the same user correction, including mid-operation reductions.

## Preflight path and memory limits

Selecting an ordinary file on the native LCD now opens **Selected File** before
launch. Metadata scanning is cooperative/cancellable and reads at most the first
8KiB and last8KiB, using32-byte read replies. It has an absolute60second deadline.
No full-file copy, decompression window, ZIP/PNG decoder or framebuffer is allocated
on the ESP. Cache data is a bounded comment line, duration/material fields and a
**128-byte32×32 monochrome bitmap**. Large file sizes are never used to guess ETA.

Plain Orca `estimated printing time (normal mode)` and Cura `TIME:` comments in
the scan windows are recognized. Unknown/overflow/binary/invalid preview data is
not presented as valid metadata. The viewer remains disabled without a validated
preview. An unavailable estimate stays unavailable. Valid remaining time is
max(slicer estimate − reported elapsed time,0), explicitly labelled **slicer**,
not a promised wall-clock finish or physical completion signal.

The renderer keeps two RGB565 scanlines. A semantic tile payload can hold either
text or the packed bitmap; band transactions copy the bitmap so changes cannot
mutate a half-painted transaction. The view scales to288×288 inside the3% inset.
Hotend → Bed → Filament footer order/targets are preserved. The native web Overview
reads the same cached job data through the shared controller/API and renders the
bounded bitmap in a browser canvas; it does not read motion SD during printing.

## Already-sliced Orca/G-code import — host preparation, not ESP slicing

`tools/prepare_print.py` accepts ordinary thumbnail-bearing G-code and an
already-sliced`.gcode.3mf`. It uses bounded, CRC-checked ZIP/PNG handling on the
**host**, selects a sliced plate (explicit`--plate` for multi-plate input), converts
the preview to32×32 monochrome, and prepends inert UI1 metadata comments. It does
not slice models, change executable G-code/settings, heat/home/flash a printer,
extract archive paths to disk or overwrite an existing output.

```sh
python3 -B work/mpsm_v2_firmware/tools/prepare_print.py part.gcode.3mf \
  --plate 1 --output work/part-prepared.gcode
```

Output must have a G-code extension, never UPDATE.BIN or a boot-active name. This
command creates only the explicitly named new output file; it does not deploy it.
Unsliced projects, encrypted/unsupported/oversized/unsafe/duplicate ZIP paths,
binary/non-executable input and recognized Bambu-specific commands are rejected.
Bad/unsupported thumbnails produce no fake preview, but otherwise valid G-code
can still be prepared with a warning. This is a compatibility screen, not proof
that arbitrary user G-code is mechanically safe for this machine.

**Current limitation:** direct ZIP/PNG parsing on the ESP and the complete remote
upload/import workflow remain pending. Original Orca G-code can supply duration
comments; its original PNG preview needs host normalization for this bounded
native viewer. Raw3MF/archive/firmware binaries are not permitted as print commands.
Normalizing already-sliced3MF is a real working host→native path, not on-device
slicing or a claim that those remaining ingestion paths are finished.

The native comments are `UI1_TIME seconds`, `UI1_MATERIAL text`, four
`UI1_PREVIEW32 block:64hex` lines, followed by `UI1_PREVIEW_CRC 8hex`. Block numbers
are0..3, the bitmap is MSB-first row-major and its CRC32 covers exactly128bytes.
Duplicate/malformed/CRC-invalid preview blocks disable the preview.

## Motion negotiation, reads and job attachment

The original16-bit capability word is full. `FEATURES` negotiates a separate
schema1 mask: FileRead1, TaggedLaunch2. Old peers remain disabled for these
extensions; they are never assumed supported from a version string alone.

- `F_READ client-token,index,generation,offset` returns
  `F_DATA token,offset,total-bytes,up-to-32-bytes-uppercase-hex`.
- Reads require fresh idle, no movement/queued work/homing/operation/PID/extruder
  or updater ownership, a current generation/index/directory-cluster/name match,
  and no active printer file handle. A separate RAII read-only handle is used;
  the printer's file position, print flags and timer are not changed.
- `PSTART_T token,index,generation` launches a validated G-code selection and
  associates its pending token with the matching actual file-open lifecycle.
- Existing JOB_GUARD packets stay unchanged. `JOB_TAG client,epoch,file-token`
  accompanies guarded telemetry. Media removal/replacement drops the old tag;
  the client requires matching launch binding, actual active-media epoch/tag and
  printing/paused STATE before attaching cached metadata.

The media-start/internal-timer-reset transient is deliberately not treated as
the final print epoch. Once attached, cache loss of epoch/binding/tag/freshness,
stop, fault or ownership never transfers that preview to another job. There is no
SD reread, mutation replay, automatic launch after a read timeout, or metadata
restoration after an ambiguous rebind. Tags are correlation, not authentication.
Mixed native-host/SD arbitration is still not an exclusive general host lease.

**Remote file-start limitation:** the existing web file launcher still uses its
legacy generation-bound path, without this new LCD preflight. It does not claim a
preview/ETA for that launch. Shared remote preflight and browser ingestion are
explicit follow-up work; remote Overview already displays a tagged LCD-started
job's cached metadata without another command owner.

## Evidence and resource budgeting

Six C++ suites pass ASan/UBSan; eight host import tests pass. New tests cover
dynamic/stale/invalid E caps, capped slow stages, bounded parser/windows, preview
CRC/duplicates/binary rejection, tagged launch and timer-start transient, epoch
replacement, no SD reread during printing, inset rendering, ZIP plates/paths and
PNG/G-code rejection. Six actual motion-bridge variants and timer/relay/parser
regressions pass, as do the21amended LCD-demo tests. Browser host review shows
~30m slicer remaining, a real cached native-API bitmap, and16mobile page/theme
checks without horizontal overflow. All of these are host evidence, not hardware.

The ordinary motion image is **122072bytes**, RAM **10988/15168bytes**, leaving
**808bytes** of actual app-image space. Its SHA256 is
`8af5aad5ec7b532984a2a82ff5eaa9cacad2923a08f219765f70083d666f5ca0`.
The separate **experimental** LTO environment compiles the same feature/protection
configuration to **107788bytes**, RAM **11084/15168bytes**, leaving **15092bytes**.
SHA256 `0e63ba45a6ecb33b77da4555a0aa2787763c655b4409640aafd06222c714a684`.
PID keeps a noinline boundary in that experiment so the existing audit remains
meaningful instead of silently weakening the PID-implementation check.

Both retain app base0x08002000, exclude the unchanged8KiB boot region, and pass
ELF/vector/PID-owner/no-flash-option-writer audits. LTO is not yet a deployed or
physically qualified replacement for the ordinary build. It opens a measured
budget for remaining controls, but timing/stack/USB/watchdog qualification is pending.

The display image is **434528bytes**, RAM **63308/81920bytes**, SHA256
`d371696a3e01f6a3fcf021ae4fff5a0ebbfa640b77d0a6c3103fd29149f89924`.
The new web asset is7730bytes gzip; it stays in flash. Static headroom is not a
live Wi-Fi/socket/stack guarantee. These candidates have not been flashed.
