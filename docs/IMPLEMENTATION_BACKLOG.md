# Active implementation scope after milestone 8

The user's request is to continue **all** remaining approved-display/web items.
This is the implementation queue, not a claim they are all finished. Motion
hardware inspection/testing is now authorized; display deployment is conditional
on retention of the qualified software-maintenance path. Motion live reads and,
after verified-tooling reuse, HELLO-held SWD backups passed; no new firmware was
deployed. Running-app attach remains unclaimed. See `GUIDED_CONTROLS.md`.
Capabilities remain disabled until their real peer contract exists.

## Delivered in the latest batch

- Firmware-limit-based extrusion targets, including slow stages/limit reductions;
  no assumed100mm/s stock-hotend/Bowden/BMG capability or automatic M203 increase.
- Explicit native appearance persistence with a separate bounded preference record.
- Native bounded metadata/monochrome preview cache before LCD launch, tagged job
  attachment and cached web Overview consumption without SD rereads during printing.
- Host normalization of thumbnail-bearing Orca G-code/already-sliced3MF; no slicing.
- Separate audited LTO budget experiment, without enlarging/relocating the boot slot.

## Remaining queue and acceptance gates

| Area | Next implementation / acceptance requirement |
|---|---|
| Guided E0 calibration | Stage10 native source implements owned heating → causal home/Z80 lift → mark120mm → capped100mm → user measurement → confirmed revision-bound RAM apply/readback. See E0_CALIBRATION.md. Physical qualification and supported persistent settings remain pending; pulses are not measured travel. |
| PID cooldown/start/abort/results | Source milestone9 implements real token-owned tuner/abort/measured results, both readings≤35°C and explicit RAM-only apply. Physical qualification and persistent settings on a supported configuration remain pending. |
| Motors and calibration | Typed actual reports/settings, revision checks, XYZ trust invalidation, no limit increases and native guided E0 source implemented. Supported persistence and physical qualification remain pending. |
| Linear Advance | Supported build/configuration and negotiated real K reports/setter; unsupported configurations stay disabled. Never assume the stock motion profile includes it. |
| Relative override | Explicit scoped danger acceptance; never mark an axis truly homed or permit printing; bounded causal motion and no mode/origin/position reset on exit. |
| Larger/multi-segment movement | Planner-capacity and physical-completion correlation before any next segment; stale/unknown outcomes must stop without replay. |
| Fans / leveling | Honest combined PB8 part/heatbreak policy and controller-fan roles; screw-turn assistance from supported measurements; ABL requires a separately supported **installed-probe** configuration, not a software assertion on this probe-less machine. |
| Files | Bounded global sorting/dates, generation/fingerprint-bound destructive confirmation, upload/delete/write receipts, cancellation and exclusive SD ownership. Never reread during active print. |
| Remote preflight/import | Stage11 source reuses one native PrintCache for prepare→cached review→explicit tagged web launch with fresh selection/job-binding ticket; actual browser/native API host evidence passes. Motion-owned read/review exclusion, upload/normalization of already-sliced archives and physical proof remain pending. No raw archive/Bambu project to interpreter; native PNG/ZIP needs measured budget. |
| Motion update staging/activation | Inert staging filename, app/target integrity checks, exact-device binding, separate local activation, UPDATE.CUR collision handling before mutation. Root UPDATE.BIN remains boot-active. No remote maintenance entry. |
| Signed display transfer | Preserve existing authenticated/signed updater and excluded regions; any ordinary web upload must not bypass local maintenance or expose firmware addresses/options. |
| Unicode/localization | Bounded UTF-8/grapheme entry and actual glyph coverage, seven-character profile names, safe versioned migration and RAM-only Wi-Fi credentials; never substitute unknown glyphs while claiming locale support. |
| Unknown first-use storage | Preserve incomplete/foreign/ambiguous bytes. Existing no-erase recovery handles fully verified prepared snapshots; destructive service handling requires independent evidence/backup and separate approval. |
| Host-source arbitration | Extend beyond recognized SD lifecycle to causal host/SD ownership; no browser identity or filename-only guess should control a different job. |
| Physical qualification | Fresh backups/recovery, display/input latency, heap/stack/socket/scan cancellation/DHCP/DNS/mDNS, motion/heaters/fans/Stop/printing, E travel/flow and journal timing/endurance/power cuts. Host mocks are not physical evidence. |

Implementation order: (1) validate/qualify the LTO resource route without relaxing
protection, (2) typed motor/E0/PID controls and native workflows, (3) owned file
operations/remote preflight/import, (4) update staging/local activation, (5) remaining
relative/probe/locale workflows and complete parity. Physical qualification plans
are developed alongside these increments; actual device operations are a separate gate.

No percentage-complete estimate is assigned: several hardware-dependent items
remain intentionally unsupported, and “buildable” does not mean qualified.
