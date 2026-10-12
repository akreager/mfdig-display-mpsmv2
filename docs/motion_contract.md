# MPSM V2 motion contract — supplied Marlin 2.0.9

## Original-source blockers and current companion decision (2026-10-07)

**Current decision:** user subsequently authorized a companion motion update and identified the actual chip as **STM32F070CBT6**. The separate latest working copy now builds for `STM32F070CB_malyan` with clean **UI1, 115200 8N1**, not Malyan braces. Parent owns all hardware/read-back/flashing. The original-source limitations below still explain why ESP-only replacement was insufficient; no original reference file has been changed.

**Current authoritative decisions:** parent recovered acknowledged read-only [live M115/M503/M105](../acquisition/live_motion_settings_hostready.json). Installed motion reports **Marlin bugfix-2.1.x Sep19 2023 15:29:38**, not supplied2.0.9. Latest defaults now use live steps**{100,100,400,411}**, hotPID**13.09/.73/58.39**, bedPID**60.07/10.57/227.47**, J0.01 and all other mapped settings. EEPROM remains disabled as liveCap0; **no M500**. User subsequently confirms PB8combined fan, chassis always powered/notPB3, MAX(requested,40%) at actual≥50°C, and image-bearing officialSDrecipe. Prior calibration/fan/filename decision holds are superseded; **physical startup/watchdog/heat/fan/SD qualification and actual installation remain parent-only, not performed by this offline track**.

**ESP-only firmware cannot deliver true babystepping with this supplied configuration.** `BABYSTEPPING` is commented out in `Marlin/Configuration_adv.h:1575`; `M290` and ExtUI babystep APIs are compiled only when it is enabled. A Z jog is an ordinary planner move, not a substitute.

**This checkout is not evidence of the running motion binary.** It enables `MALYAN_LCD` but contains no active `LCD_SERIAL_PORT` definition. `Marlin/src/inc/SanityCheck.h:2688–2689` requires one. No M200 `.elf`, `.bin`, `.hex` or map was found in this checkout (the only `.bin` is the unrelated bundled JGAurora bootloader). Build products elsewhere in the supplied archive target `mega2560`, not this STM32 M200. Obtain the actual build configuration/artifact or passive running-firmware evidence before treating source-derived behavior as installed behavior. Any later flash remains parent-only after target/bootloader/read-back checks.

**No brace queries for positions, homed/trusted axes, queue completion, print-state snapshot, or real MCU revision exist.** `{VER:99}` is sent on startup as an explicitly unsupported placeholder; `{V:0}`, `{S:U}` and `{S:S}` are not implemented here. `{TQ:100}` does not prove successful print completion.

Scope: offline source audit, latest working-copy changes/build, and host tests only; no hardware/UART/programmer access, flash, original-source changes, or real motion commands executed. Companion patch/build evidence is under `../motion_patch/`; physical qualification remains outstanding.

The remainder of this report records the exact source-derived command API and evidence; installed-firmware qualification remains a separate gate.

## Evidence paths and confidence

`OLD` means `references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/` relative to the handoff root. `M` means `OLD/Marlin/src/lcd/extui/malyan/malyan.cpp`; `E` means the adjacent `malyan_extui.cpp`; `A` means `OLD/Marlin/src/lcd/extui/ui_api.cpp`. Line references below are to **original supplied files**, not the modified latest working copy.

Source evidence links:

* [Original configuration](../../../references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/Marlin/Configuration.h): `SERIAL_PORT=-1`:109, `BAUDRATE=500000`:126, `BOARD_MALYAN_M200_V2`:133, `SDSUPPORT`:1748, `MALYAN_LCD`:2185.
* [Original advanced configuration](../../../references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/Marlin/Configuration_adv.h): baby disabled:1575, manual feedrates:1031–1033, idle timeout:820–825.
* [Original parser/actions](../../../references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/Marlin/src/lcd/extui/malyan/malyan.cpp), [callbacks/startup](../../../references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/Marlin/src/lcd/extui/malyan/malyan_extui.cpp), [ExtUI implementation](../../../references/Marlin_custom/Firmware/MP-Mini/Marlin-2.0.9/Marlin/src/lcd/extui/ui_api.cpp).
* [Prior stock ESP binary protocol](../../../docs/uart_protocol.md) is a comparison, not authority for this motion source. It requests 512000 baud; this motion LCD code requests 500000. Do not infer physical interoperability from either nominal rate.

The old `platformio.ini:16` default is `STM32F070CB_malyan`; `ini/stm32f0.ini:36–41` selects board `malyanm200_f070cb` and STM32 UART/USB flags. `src/core/boards.h:298` defines V2 as STM32F070CB; `src/pins/pins.h:457–458` selects STM32F0 V2 pins, which include the shared M200 pin map. This is **not F103**. However, actual hardware MCU markings/bootloader remain a deployment gate: upstream M200 documentation warns early V2 machines may use F103.

No matching M200 build directory, compilation record, ELF/map, or output binary was found. `Marlin/Version.h:31` is a commented vendor override, not a compiled revision. Sibling mega2560 artifacts and generic bootloader blobs are unrelated. Consequently none of this source-derived protocol is a read-back claim about the physical printer.

## Original transport/parser contract

* `E:52–55` defines **LCD_BAUDRATE=500000** only if not overridden, then `LCD_SERIAL.begin(LCD_BAUDRATE)`. USB `SERIAL_PORT=-1` and main `BAUDRATE` are separate. `HAL/STM32/HAL.h:91–97` resolves LCD UART from `LCD_SERIAL_PORT`; no definition was supplied. Comments saying Serial1 do not substitute for a missing macro. Desired source profile: 500000, 8N1, dedicated LCD UART; physical pins and actual bitrate unverified.
* Motion sends normal frames with each ASCII byte OR `0x80` (`M:76–95`), including startup CR/LF. ESP should send the same tagging for compatibility. **Motion receive is less strict than stock ESP**: it masks every incoming byte with `0x7f` and does not test tagging (`M:373–401`). Untagged `{S:I}` is therefore also recognized by this motion parser. This asymmetry does not change the stock ESP receive requirements.
* Only a **one-character key followed by `:`** dispatches: S/J/P/C/B/E (`M:348–367`). It ends a brace command only on `}`, not comma; nested `{` does not restart while collecting. Many action handlers examine only the first payload character and use permissive `atoi`/`atof`. Never use invalid text as a harmless capability probe: invalid `{P:...}` can select file zero.
* `MAX_CURLY_COMMAND=(32+LONG_FILENAME_LENGTH)*2` (`M:68`). Parser stores at most size−2 bytes, silently discards excess, and **executes the truncated prefix** on closing brace. No checksum, sequence, acceptance/completion acknowledgment, timeout, escaping, or overflow error. The latest extension rejects overflow instead; ESP should retain its stricter ≤9-character key/≤63-character payload limits.
* Normal G-code forwarding exists but is unusual: send **plain** `\r\n` to enter G-code collection, then `G28 X\n`, for example (`M:399–400`,391). Standard bare `G28 X\n` while idle is ignored. Consecutive commands should each have the CR/LF introducer. G-code bytes are retained raw, so **do not high-bit-tag G-code**.
* Forwarded G-code goes through `queue.enqueue_one_now`, not an LCD-aware reply channel. Main `MYSERIAL1` is USB; M114/M115 and `ok` are host output, not tagged LCD replies (`OLD/Marlin/src/gcode/queue.cpp:87–101,186,238–256`, `HAL/STM32/HAL.h`). There is no proven LCD return route for those queries. A write is not acceptance, physical completion, or a safe retry condition.

## Exact original command API

ASCII frames below must be encoded by the ESP transport before transmission. Integer formatting width is a client convention, not receiver clipping. All mutations require explicit operator intent; no reconnect replay.

| Request | Source-derived effect / units / response | Evidence |
|---|---|---|
| `{S:I}` | T0 hotend actual/target, dummy T1=0/0, TP bed actual/target. Minimum-three-digit signed decimal fields, not guaranteed exactly three characters. | M:303–315 |
| `{B:0}` (also `{E:0}`) | Same temperatures plus TQ and TT. TT is **elapsed** HHMMSS from print timer; hours can exceed two digits. No TR. Idle TQ=100; non-media running timer gets 0..90 animation, **not measured progress**. Media print/paused uses SD byte percent. | M:157–185 |
| `{C:T0190}` | `atoi("0190")=190°C`; it skips only `T`, not `T0`. `{C:T190}` also sets 190. **Do not emit `T0` followed by four digits** (e.g. T00200), expecting an extruder selector. | M:123,135–139 |
| `{C:T0000}` | Requests zero; **ignored when print timer is running**. Heater-off confirmation must use returned target, not assume command worked. | M:138–139 |
| `{C:P050}` | Bed target 50°C, even while printing; zero accepted. | M:142–143 |
| `{C:S09}` / `{C:C09}` | Feedrate percentage=integer×10, clamped 10..999%. No reply. Use conservative client range; this is not the ExtUI setter's 500% bound. | M:129–132 |
| `{J:X+100}` / Y / Z | Relative **10.0 mm** (`atof`/10) added to commanded ExtUI position. Decimal numeric text permitted by receiver, so `{J:Z+0.25}` is +0.025 mm ordinary jog. No speed field, completion reply or homing check. | M:203–214; A:307–335 |
| `{J:A+100}` / `{J:A-100}` | E0 extrusion/retraction ±10 mm, not continuous feed. `A` is extruder; `E` isn't. Load/unload can be UI-labelled bounded repetitions after live heating/cold gate, but are not automatic filament-change macros. | M:211; A:337–342 |
| `{J:E}` | **No-op**, not stop, disable, quickstop or emergency stop. | M:210 |
| `{P:H}` | Queues G28 all axes. No homing completion reply. Individual homing requires the plain-G-code route or negotiated extension. | M:257 |
| `{S:L}` | Mount if necessary, sends every current-directory DIR/FILE in index order, then SYS:OK. No pagination, count, root/path, media-presence or reliable error reply. | M:317–336 |
| `{P:000}` | Zero-based **combined directory/file index** from listing. Directory: change into it then SYS:DIR. File: PRINTFILE and SYS:BUILD emitted **before** `openAndPrintFile`, so not success proof. Listing has no generation token; stale/out-of-range/invalid index unsafe. | M:267–281 |
| `{P:P}` | Request pause through ExtUI, immediately SYS:PAUSED; not acknowledgment of fully parked/stationary motion. | M:244–246 |
| `{P:R}` | Request resume, immediately SYS:RESUMED; no completion transaction. | M:248–250 |
| `{P:X}` | SYS:CANCELING, ExtUI abort request, SYS:STARTED immediately. **Not emergency stop** and not synchronous queue-empty proof. | M:252–255; A:1051–1053 |
| `{V:0}`, `{S:U}`, `{S:S}` | Unimplemented here, no response. Startup emits VER:99 and USB notification R:UC/UD without these queries. | M:356–363; E:58–65; M:409–416 |
| `{RI:...}`, `{RC:...}`, `{RM:...}`, `{U:...}`, `{H:...}`, `{WU:...}` | No implemented dispatcher route. Do not enable stock file transfer/update/baud switching against this source. | M:348–367 |

### Original asynchronous messages / state limitations

`E:58–65` emits STARTED, VER:99, STARTED, USB R:UC/UD; `M:409–416` emits USB changes. `E:90–97` emits TQ changes using `ExtUI::isPrinting()`, which includes **ordinary queued motion** (`A:1041–1047`). `E:128–130` emits BUILD when timer starts, **TQ:100 whenever timer stops**, including cancellation. Faults use `{E:<text>}` via killed/PID callbacks. No ENDOFBUILD, complete print-state query, fault-clear report, homing callback report, positions, selected filename query, queue/free slots, SD generation, or MCU revision. Progress=100 alone must never distinguish idle, canceled and successful completion. After an ESP-only reboot, print state is unknown until independently verified; the model must not invent idle.

## Original limits, safety and requested-feature matrix

Configuration XYZ geometry is 0..120 mm each (`Configuration.h:1144–1153`) with min/max software endstops enabled (`1165–1177`). ExtUI manual XYZ setter applies **runtime** manual limits (`A:319–335`; `module/motion.h:163–180`). Disabled/loose software endstops allow ±100000 mm instead. `NO_MOTION_BEFORE_HOMING` is commented (`Configuration.h:1126`), and legacy J doesn't call `canMove`; software coordinates are not proof of homing. Client should require verified homing and idle for jogging/leveling.

Manual speeds are XY=50 mm/s, Z=4 mm/s, E=2 mm/s (`Configuration_adv.h:1032`), subject to planner constraints, EEPROM/runtime settings and feedrate effects. Default steps/mm={93,93,1097.5,97} (`Configuration.h:762`). There is no per-command legacy speed control.

Hotend max-temperature cutoff=250°C; target clamp **235°C** from overshoot default15 (`Configuration.h:465`, `Conditionals_LCD.h:676–677`, `temperature.h:341`, `A:996–1005`). Bed cutoff100°C, target max**90°C** from overshoot10 (`Configuration.h:473`, `Conditionals_post.h:2552–2555`, `A:985`). These are source-derived maximum targets, not recommended material temperatures. Cold extrusion prevention enabled, minimum170°C; lengthy extrusion limit200mm (`Configuration.h:586–594`). ExtUI E setter advances commanded E even if planner later suppresses cold/long extrusion (`module/planner.cpp:1858–1885`); lack of a brace error isn't proof of filament movement. Never disable these protections to implement load/unload.

| Requested feature | ESP-only with original source |
|---|---|
| Temperatures / targets | Supported; poll and confirm actual target, including ignored hotend-zero during print |
| Print state | Partial event-derived only; robust reboot synchronization blocked |
| All-axis home / jog | Home-all and XYZ jog supported; completion and homing trust unavailable; individual G28 possible via special G-code uplink, no LCD ack |
| Extruder load/unload/jog | Bounded A jog with live temperature gate; no filament sensors or auto-change sequence |
| Motion SD browse/start/pause/resume/stop | Basic current-directory listing/selection supported; parent-directory navigation lacks brace API; errors/recovery ambiguous |
| ESP revision / rotary encoder | Display-side features; no motion firmware change needed |
| MCU revision | VER:99 is not revision; actual build/silicon information unavailable on brace channel |
| True Z babystepping printing + idle | **Unavailable**: BABYSTEPPING disabled; ordinary J:Z never substitutes |
| Four-corner screw-leveling | Ordinary idle moves theoretically possible but no position/trust/completion telemetry for a reliable closed workflow; provisional geometry requires physical verification |

`LEVEL_BED_CORNERS` is disabled (`Configuration.h:1372`); no LCD leveling command. G29/mesh or probe-offset changes are not equivalent to screw adjustment.

## Latest Marlin working-copy extension

Latest requested tag `2.1.2.8` was shallow-cloned to `../Marlin-2.1.2.8/`, commit `1cd56c4ccd483045eb5a92c99e3ad3b5ab1bea6d`. It retains `BOARD_MALYAN_M200_V2` and `STM32F070CB_malyan`/`STM32F070RB_malyan` (`ini/stm32f0.ini:25–40`). User confirms **CBT6**, so only **STM32F070CB_malyan** is built/default; neither RB nor F103 is substituted. User now authorizes both companion updates, but this track still has **no hardware access**. Parent must identify the device, preserve/read back the bootloader/application and qualify the paired update before writing.

The current packet contract is parent-owned [PROTOCOL_V1.md](PROTOCOL_V1.md). The former brace proposal in `motion_patch/PROTOCOL_V1.md` is explicitly **superseded**. The working copy disables MALYAN_LCD and uses clean ExtUI callbacks plus `example/ui1_bridge.cpp`; no legacy brace/G-code forwarding exists on the dedicated LCD UART. Shared codec: `../common/wire.hpp`. Queries negotiate capabilities and source revision, and STATE supplies temperature/print/progress/elapsed/native commanded position/homed-and-trusted/moving telemetry. Only valid CRC-protected UI1 requests can cause a display action. There is no startup heat/move/home/print replay.

True **XYZ** babystepping calls `babystep.add_steps`, with enabled `BABYSTEPPING`, `BABYSTEP_XY`, `BABYSTEP_ALWAYS_AVAILABLE` and trusted XYZ gates. It does not issue planner moves, alter G90/G91 or extrusion modes, use G92, modify probe offsets, or persist EEPROM. Per-request magnitude≤0.1 mm, rounded to whole motor steps; cumulative magnitude≤2 mm per axis since homing; pending pulses≤1000. Live M92 gives X/Y increments**0.01mm**, Z**0.0025mm**; tests assert10steps for X0.1/Z0.025, not stale93/1097.5 values. M290 compiles; no BABYSTEP_WITHOUT_HOMING. Installed live M115BABYSTEPPING0 confirms a paired motion update is required.

HOME/JOG/TRAM require no active print, no homing/other UI operation and empty G-code/planner queues. XYZ jog additionally requires all axes trusted and active software endstops; maximum relative jog20mm (Z5mm). E jog requires actual hotend cold-extrusion check and max20mm. TEMP limits derive from live Marlin target limits (235/90°C here), including **zero during printing**, unlike old C:T behavior. FEED accepts10..300%. Pause/resume/stop are operator actions, ACK is acceptance only, and PSTOP is not emergency stop.

TRAM accepts corner0..3 and asynchronously waits for each planner stage: raise Z by5mm, X then Y to inset15mm corners, lower Z to0.20mm. Current120mm geometry yields (15,15),(105,15),(105,105),(15,105). Limits/trust checked before acceptance and trust checked throughout. **After true babystepping, rehome adjusted axes before TRAM:** planned coordinates do not contain physical baby offsets, so otherwise lowering to0.20 could put the nozzle below the bed. Per-axis counters reset only when that axis actually reaches its homing-reference routine (`module/motion.cpp` companion hook), not merely when any homing starts. Pending baby pulses must drain before idle home/jog/tram/list actions. No global mode mutation. This is manual screw assistance, not probing/mesh compensation, and real screw/nozzle clearance must be verified.

STATE state derives from actual print timer/media state, **not** ExtUI `isPrinting()` alone (which also considers queued jogs). STATE.homed is `axes_homed & axes_trusted & 7`, intentionally conservative; STATE.moving includes homing, typed operations, pending baby pulses and planner/G-code queues. Positions are commanded/native, **not measured/real-time stepper feedback**; invalid/unrepresentable positions reject telemetry rather than inventing coordinates. Unsolicited STATE every500ms; caller can also query without mutations. Host print progress is unknown, reported0, never fake animation.

The most recent accepted mutating request is cached by sequence and exact verb/payload; exact duplicates return ACK without repeating the action; conflicting same-sequence reuse errors. This cache is volatile and one entry, not exactly-once/power-loss safety. Never automatically retry/replay actions. Protocol currently has no DONE transaction; observe fresh STATE and do not treat ACK as physical completion.

**Requested SD/job/fan follow-up implemented:** [UI1_SD_JOB_FAN.md](../motion_patch/UI1_SD_JOB_FAN.md) gives exact fields for parent shared-spec/ESP integration. FILE=`index,isdir,generation,escaped-name`, LIST_END=`page,total,generation`, PSTART=`index,generation`; each admitted LIST page gets a new nonzero16-bit token and cache of ≤8 DOS shortnames/directoryflags. PSTART reselects and verifies current index/name/flag/directory identity before directory entry/print queueing; stale/token/media/reorder changes reject. Cache invalidates on navigation/selection/media-change/unmount; CDUP/ROOT supports back/root browsing while idle without requiring homing. Exact duplicate accepted actions ACK without repeating them; no auto-replay. Same-name content replacement without observable media change isn't authenticated.

JOB query returns escaped actual open DOSpath,size,raw readpos via public read-only CardReader APIs; emptyname,0,0 when no open file. No mount/select/seek/open/close/stop side effects; read-ahead isn't physical completion. **Updated fan policy:** sole index0PB8combined part+heatbreak; index1 rejectsUNSUPPORTED, chassis always powered viaY-split/notPB3. **FANS=`requestedpercent,effectivepercent`**, not twofans. FanCap256 iffHAS_FAN/currentCAPS511. Core actualoutput path applies MAX(latestmanual/slicerPWM,102) when actual≥50°C; no higher request overwritten, no target0 hotcooling cancellation. Stock E0autowriter disabled, PB3 fan route removed, unknown/thermalfault fullfan; hardware/software output branches guarded/tested. Details: [COMBINED_FAN_POLICY.md](../motion_patch/COMBINED_FAN_POLICY.md). STATE13 unchanged; paused truebaby still guarded. No physical GPIO/heat/SD/job qualification claimed.

Configs use pinned official M200 templates (`f083973abeb6ece641e3437ddf03dc43a268c6a4`) with [migrate_config.py](../motion_patch/migrate_config.py), retaining latest schema. Acknowledged liveM503 **overrides stale old-source** steps/PID/JD/motion/volume defaults, with capture-hashed `calibration_provenance.json` and effectiveARMmacro assertions. Source-only unreported directions/endstops/geometry/homing values remain explicit candidates, not live proof. User fan confirmation overrides wrongoldPB3fan/255°C assumptions: PB8fan0, PB3unused,E0auto writerdisabled, softwarePWM and corearbitration active. ExactF070CB, UART1/**115200**, cleanExtUI,XYZbaby/no probe/noEEPROM,thermal safeguards retained.

**User-confirmed cooling architecture, not inferred from M503:** PB8 combined fan; chassis is electrically always powered; no PB3fan driver. Approved trigger50°C/minPWM102 applies in `Temperature/Planner`, with original requestedPWM preserved separately from actual effectiveoutput. Native thermal faults/kill latch fullfan; software GPIO HIGH persists after interrupts stop. ADC/core housekeeping, not UI polling, refreshes arbitration; watchdog feeding isn't added. Heater-capable companion fails compilation without this policy. Detailed provenance/renames: [CALIBRATION_MIGRATION.md](../motion_patch/CALIBRATION_MIGRATION.md), compiled macros `motion_patch/effective_config.json`.

Authoritative live settings: M92**100/100/400/411**, M203**300/300/5/25**, M201**3000/3000/100/10000**, M204**P/R/T3000**, M205**B20000µs,S0,T0,J.01**, M206**XYZ0**, M301**13.09/.73/58.39**, M304**60.07/10.57/227.47**, M200**S0,D1.75**. InstalledEEPROM0,AUTOLEVEL0,Z_PROBE0,BABYSTEPPING0,THERMAL_PROTECTION1,SDCARD1,SD_WRITE1,LONG_FILENAME1. M105observedcold14.86/0,bed18.43/0 only. Source93/1097.5/97 and genericPID values are **superseded**, not preserved or inferred from mechanical descriptions. Zero home offsets use nativefactoryreset defaults, not startupG-code. No EEPROM save/erase/restore or device action.

**No probe installed:** mechanical Z endstopPB5 is preserved. Probe sharing/homing/automatic bed leveling are disabled and a companion compile-time guard rejects any active HAS_BED_PROBE/HAS_LEVELING/HOMING_Z_WITH_PROBE. A wired unused header is not a probe. Conditional old `TEMP_SENSOR_BED 70` is only under disabled BED_LIMIT_SWITCHING; active thermistors11/11 are preserved. Manual screw tramming does not require G29/probing.

Build/test status, board/startup/watchdog evidence and deploy blockers are recorded in [motion_patch/README.md](../motion_patch/README.md). Original motion source is untouched; no firmware has been written by this track.

Parent has connected motion hardware for read-only acquisition; this track remains offline. User confirms **firmware.bin/update.bin/fcupdate.flg**, all image-bearing, superseding earlierupdflash.flg recollection. Workspace-only package/procedure in [SD_UPDATE.md](../motion_patch/SD_UPDATE.md); actualbuild outputs onlyfirmware.bin/.elf, packaging adds confirmedaliases/flag. No actualSD/devicewrite, physicalbootloadersector-preservation proof or motion-update success claimed.

## Guarded USB updater transport follow-up

New feature `MPSM_UI1_USB_RELAY`: [USB_UPDATE_RELAY.md](../motion_patch/USB_UPDATE_RELAY.md). **M995 B1 / M995 D<upperhex of UI1linewithoutLF> / M995 B0**, nativeUSBonly; validCRC/nonzeroseq/UPDATE_* family, maximum178bytesincludingLF. No UDP/network forwarding, ESPauth/HMAC bypass, automatic localmaintenance entry or MCUimage write. ESPresponses forwardrawUI1 toUSB; nativeMarlinok is not updateracceptance. NormalSTATE/FANS remainsfreshLCDtelemetry; nativeM995/read-only queues don't falsely meanphysicalmovement.

Entry/data require actualidle/targets0/nojobs/openfile/queues(otherthancurrentM995)/UIop/motion/babypulses/fault. Parsednative/UI mutations lock out; M105/M503/M115/M995 allowed, emergencyM112/M410/M108 remain safetyexceptions. Absolute15minlease; stop/fault/timeoutretainslockdown untilexplicitB0. EmptyESPabort is best effort, **not an authenticated abort guarantee**. Not a claim of physicalinterlock beyond these softwarepaths. QueueMAX384/BUFSIZE4; rawM995 parser and conditional16bitfast-parseroffsets protect >255character lines. Originalcalibration/fan/watchdog/bootloaderconstraints unchanged. No device/programmer access byagent.
