# Live deployment evidence

## Physical display acceptance failed; correction is pending

### First-fault diagnostic app now installed, cooling issue unresolved

Qualified boot-held residualRAMcapture identifies fan_fault_latched=1, not PID/
calibration/extrusion ownership or planner/homing/killed/job flags. LoaderBSS
overwrites fanPWM at0x200000c0; ignore that residualPWMvalue. ColdM106P0S0acknowledged
underseparateuserauthorizationbutfanunchanged; laterrelayrefusedagain. Roottrigger
unproved; nofault flagcleared/weakened, noheating/movement qualification attempted.

Under existing user flashing authorization, diagnosticguidedapp114496bytes/RAM11328
installedapp-only: SHA25628ca4e6fb3599e4f565522c66a56eca4f07e7f0dc7372d44c3b127395be466d1.
AllDATA/commitACKspassed; USBREADtimeout stoppedwithoutRUN/re-upload. Separatetwo
fullSWDreads prove exactcandidate, unchanged e74loader/options/UID; newHELLO/RUN
acknowledgedwithoutanotherreset. Fullflashhash
5df00428793b736862471755efc8225eebbcc28f5cd0144cd4de478a8f96c044.
NativeM115new11:51:06build/M503unchangedE411/E25/PIDs/M105coldtargets/output0 pass.
Evidence artifacts/motion_first_fault_deploy_20261011/ and
motion_first_fault_post_boot_20261011.json. NewnativeM995Q0 isread-only, returns
actualguardmask/immutablefirstfault time/raw/celsius/cause/count, neverclearsfaults
oropensrelay. Firmwareprotections retained, features63 unchanged.

Finite read-onlyQ0/M105monitoring running in
motion_first_fault_cold_observation_20261011.json, stops/persistsfirstfault. Do not
race displaytransferduringpost-resetwindow or claim correctedcooling/safeheating.
Display e306correction stillNOTinstalled, nativeUI physicalacceptance remainsfailed.

Stage10cb32 display completed authenticated447264byte transfer/commit in
`display_stage10_transfer_r2_20261011.json`. User rebooted and reported design
mismatch, reversedwheel and abysmallyslowupdates; **not UI-qualified**. User then
requested usablepassword visibility in wheelentry. Sourcecorrection in
`DISPLAY_CORRECTION.md` passedhost/driver/build/IRAM/480KiB checks, frozenimage
488400bytes SHA e306204459eba13bf45c61adc1b38f3f948d80dbce469a981e66f93470ee4119.

User confirmedlocalUART entry forcorrection. Firstattempt gotRELAY_UNSAFE before
relaygrant/ESPHELLO/BEGIN/data; noflash orreboot. IndependentliveM105 proves both
cold/targets/output0; M27 noSDprint, M114 XYZ/E0, M119 stopsopen, M503 unchanged.
Theguard refusalcause is unproved; do not override it. A distinctfreshcoldchecked/
plannerdrained admission is running in `displayfix_transfer_r2_20261011.json`.
Ifitrefusesagain, stopanddiagnose ratherthanreset orforceentry. Hostpreviews and
shiftcount savings are not physical speed/CW/password acceptance.

## 2026-10-11 stage10 motion candidate installed / display transfer in progress

User authorized flashing and disposable installed applications. Stage10 guidedLTO
motion114092bytes / RAM11308 /8788bytesheadroom was uploaded app-only over exactUID
MB1. All DATA/END ACKs passed. Post-commit USBREAD stall(-9) stopped the upload tool
withoutRUN or replay; first subsequent standaloneHELLO also stalled withoutRUN.
Two independent matchingfullSWD reads then verify exactcandidate and unchanged
e74boot/options. Controlled SYSRESETREQ restoresUSB, newHELLO/RUN acknowledged.
Candidate SHA256 `37479a573954c73851c13a19a506ed7642c6804270fd8db795bba8ba819d5f65`.
Full afterflash SHA256 `3bd71a13bd4f5e892c8dd2df4531f2f5d07d204cce777fc741c56072820faa9f`.

`artifacts/motion_stage10_post_boot_20261011.json` independently confirms Marlin
Oct11build, X100/Y100/Z400/E411, E25, unchangedPIDs and targets/output0.
No heating/homing/extrusion test was performed; M400 only waited for existing blocks.
Evidence in `artifacts/motion_stage10_deploy_20261011/`, failed reports preserved.

Newmotion M995 relay granted. Unarmed ESPHELLO had no response (not a proved
LOCAL_REQUIRED reply). User physically armedUART, signed BEGIN/ABORT succeeded
withoutimagechunks/write/reboot. User then re-entered localUART for actual signed
stage10display transfer. Finaldisplay447264bytes / RAM65404, SHA256
`cb32e0390951eec33809021c0f0a1e8aee7800f1459654ba4a59c1ac1d4f23d1`.
`artifacts/display_stage10_transfer_20261011.json` will record its outcome; reboot
and newnativeUI/recovery proof are pending. Do not describe pending transfer as deployed.

## 2026-10-11 later: verified other-agent tooling restores read-only SWD backup

The prior agent's actual launch was recovered and reused: exact-UID MB1 HELLO
hold, `reset_config none connect_deassert_srst`, one continuous halt/read session,
DBGMCU APB2 clock bit22 then IWDG freeze bit12. J-Link100kHz now reads DPIDR0BB11477,
ID20016448, RDP55AA/OBRFFFFFF00/WRPFFFFFFFF without changing protection. Two fresh
128KiB reads match exactly; full SHA256
`56d33b41422e95537cc57442d328385cbb8895a8eaa2d423183e0c239628273b`.
Boot/app match the retained e74 loader and preserved b730 Marlin byte-for-byte.

Preserved-app RUN acknowledged and independent M115/M503/M105 confirm return,
unchanged calibration/PIDs and heater-off state. No firmware transfer, bootstrap/
option write, movement/heating or display operation occurred. Evidence is in
`../artifacts/motion_stage9_swd_boot_verified_20261011/`; precise source/tooling
history and limits in `GUIDED_CONTROLS.md`. The HELLO-held read-only backup gate
passes; running-app SWD and new candidate/PID qualification remain unclaimed.

## 2026-10-11: motion inspection authorized; no new firmware deployed

User permits motion hardware testing over J-Link EDU Mini. Display deployment is
conditional on retaining the qualified maintenance path and has not occurred.
Native USB read-only identity/settings/temp/status captures confirm preserved
Marlin2.1.2.8, X100/Y100/Z400/E411, E25mm/s, existing PIDs, heater targets/output0,
and no SD print. New stage9 PID/motor controls are source/host-tested only.

J-Link serial801029810 / VTref~3.29V enumerates, but100/50kHz no-programming SWD
attempts fail before debug-port ID/capture. No unlock, flash/option write or backup
was performed. A cold M997 diagnostic reset failed USB selection because of a
UID-byte-order error in the new helper; no HELLO or firmware transaction followed.
The source helper is corrected offline, not replayed. Preserved Marlin returned
and M115/M503/M105 independently confirmed unchanged identity/settings and heater-off
state. Evidence and precise limitations: `GUIDED_CONTROLS.md` and
`../artifacts/motion_stage9_swd_20261011/`. Do not call this a new-firmware or PID
hardware pass. SWD connection/recovery backup remains a deployment blocker.

## 2026-10-10 final: repaired 8 KiB loader; real SD and USB updating verified

Installed loader `e74fad4e0c7b0110995deab58bdb6558a77f26df9264d52232296523b454e034`
is **8164 bytes used / 8192 padded**, with **unchanged 08002000 app address**.
Cold-watchdog setup and native-mode CMD0 readiness faults are corrected. Root
lookup is specialized to UPDATE.BIN/UPDATE.CUR; no folder listing/LFN writer or
flag checks. USB has measured **5000 ms first refusal before SD**.

Physical card inspection confirms UPDATE.CUR at the original entry96/cluster152,
114760 bytes, and a complete missing-UPDATE.BIN search. The existing Marlin
M997 resets into the USB window; exact-UID HELLO skips SD and holds maintenance.
Actual same-version USB programming then passed all **114760 bytes**, END ACK,
full exact readback, unchanged boot/options and RUN ACK. Final M115/M503/M105/M27
confirm Marlin2.1.2.8, saved X100/Y100/Z400/E411/PIDs, zero heater targets/output,
and no SD print. Printer is **running Marlin**, not Supervisor or a partial app.

An unpaced first USB packet previously programmed64 bytes but lost its reply;
state was identified by matching full captures before a separate controlled
recovery/test attempt. The successful host pacing (80ms/page-start DATA,
10ms/other DATA, 150ms/END) is now in the normal updater. No uncertain packet
was replayed. F070 DBGMCU freeze also requires its APB2 clock bit22; the corrected
debug config prevents halted-watchdog resets during long captures. USB discovery
has bounded fresh-node access retries, no permission edits or escalation.

Evidence and remaining limits are summarized in
`../motion_bootloader/debug/QUALIFICATION_E74.md`, including successful
`usb_paced_20261010T064030Z.json` and `post_usb_marlin_verified_20261010T064518Z.json`.
RDP0/WRP disabled remain explicitly approved; no further option or boot changes
occurred during USB app qualification. Physical power-cycle/power-loss recovery
and general printer motion/thermal/fan/printing qualification are still pending.

## 2026-10-10: card detected/read successfully; flagless flow size decision pending

With operator-confirmed inserted SD, uninterrupted SRAM SPI tracing confirms
CMD0 idle01 responses. The resident pre-CMD0 FF-ready gate was preventing reset
command transmission before SPI-mode entry. Shared driver now excludes CMD0
from that gate; regression tests cover native-busy initialization. A real RAM
profile with the fixed driver mounted/read **114760 bytes / CRCFB4F57CE**,
matching known Marlin, with zero SPI timeouts. No flash/directory writes occurred.
Target is left **halted at resident Reset_Handler**, pending build/size decision.

User requests flagless **UPDATE.BIN→UPDATE.CUR** root-only updating (8.3 accepted),
five-second USB first refusal before SD, and software application-side entry.
First source implementation with safe verified rename/collision guards is
**436 bytes over 8 KiB** and is not deployable/installed. A 10 KiB region would
fit but changes APP_BASE to08002800 and requires coordinated relinks. Relocation
has not been authorized. Installed loader is still 1e93a8e5c4dc; CMD0 and new flow
are source-only. See `../motion_bootloader/debug/FINDINGS_20261010.md` for logs.

## 2026-10-10: approved RDP regression and corrected-loader restore completed

User explicitly approved **RDP1→RDP0 mass erase and debug restore**, leaving
RDP0/WRP disabled. The exact UID/device/protection were checked first. The
unlock command reported a timeout; it was not replayed. Readback and option
reload established RDP55AA/OBRFFFFFF00/WRPRFFFFFFFF, and a complete 128KiB dump
was all FF. Logical USER/DATA/WRP remained unchanged.

Corrected loader **1e93a8e5c4dc** plus original backed-up Supervisor/tail were
restored. Full-flash image SHA256 is
`7ca8a8a92f43e18f9952d3c74e801c7306c30c5e29721b725ddae5c9bf78c216`.
OpenOCD verification and two independent full reads match the image exactly.
Source fix starts IWDG before waiting for its PR/RLR updates.

Resident **SYSRESETREQ** execution is now verified: reset PC08001EC0/SP20004000
with inactive IWDG; corrected initialization reached PC0800158A with PR6,
RLR0530, SR0, 48MHz clocks. Automatic handoff reached the existing Supervisor's
Reset_Handler/main, correct vector remap/SP/thread mode, and 1000ms live tick
progress. Target is currently **running Supervisor**, not Marlin. No heater or
motion operation was requested.

An NRST-based OpenOCD reset did not yield a valid CPU reset context; software
reset did. Do not count that attempt as a physical cold-boot pass. Actual power
cycle, USB enumeration, known-card mount/recovery and real SD update remain
pending. In this debug run no card mount was observed and current card insertion
is unconfirmed. See `../motion_bootloader/debug/FINDINGS_20261010.md` and logs.

## 2026-10-10: SWD available; cold-watchdog blocker confirmed and fixed in source

J-Link EDU Mini connection is working through operator-installed OpenOCD and
libjaylink (serial801029810, 100kHz SWD, target ~3.28V, STM32 ID20016448).
RDP1 is unchanged and prevents valid flash-backed debugging. Connect-under-reset
HardFault at FFFFFFFE is a debugger/protection artifact, not a normal-boot trace.

A verified **328-byte SRAM-only diagnostic** reproduced the deployed watchdog
initialization failure: write PR/RLR before start left SR3 and timed out. Starting
IWDG before unlock/configuration allowed SR0 and the expected PR6/RLR0530. The
resident source is corrected; cold/warm/timeout mocks and existing protocol/SD/
USB tests pass. Corrected candidate is `../motion_bootloader/artifacts/1e93a8e5c4dc/`,
8192 bytes padded/8100 used, SHA256
`1e93a8e5c4dc5bc93459a8391fb4f08e599a31525bdcdb3e95b974c11d0144aa`.
It has **not** been programmed or fully cold-boot qualified.

No flash/option erase/write/unlock has occurred during this debugger session.
Target is halted at the SRAM BKPT with volatile watchdog-halt freeze enabled.
See `../motion_bootloader/debug/FINDINGS_20261010.md` and adjacent hardware logs.
Continuing resident SWD debugging requires separately approved RDP1→RDP0 mass
erase and controlled full-flash restore; that approval is still pending.

## Recovery required: replacement resident loader failed startup

User explicitly approved flashing the corrected `e680f86a...eb0ed` bootloader.
The commissioning command lost its COMMIT reply; no mutation was replayed and
no reset followed until separate **read-only** complete captures proved the
new 8 KiB image matched exactly and every outside byte/options remained intact.
That established completed programming, not functioning boot code.

The subsequent explicit reset returned neither resident USB nor the application;
user reports no app start and no SD flashing. Stop installation/experimentation.
User is locating SWD for J-Link recovery. No probe access or automatic RDP
unprotect/mass erase is authorized by that wiring discussion.

Offline original-loader + known-Marlin full 128 KiB restore image is ready:
`../motion_bootloader/recovery_original_20261008/original_bootloader_plus_marlin_128k.bin`,
SHA-256 `bf83b8a4606490c5cf9972686b57b4954d1a2f5e9f72d8d62f1f8d32a1d4afc6`.
See `../motion_bootloader/RECOVERY_REQUIRED.md` for evidence and RDP-aware recovery.
It contains no experimental bootstrap and has not been programmed. Prior RAM/SD
preflight success did not qualify this resident cold-start path.

## Corrected SD/RAM preflight passed completely

`../motion_dumper/maintenance/artifacts/preflight_live_20261008_sd_qualified.json`
records successful complete preflight for candidate
`e680f86a76a56e392334ccd1a82f27422accabf7876cfd52bdc0f5fe1e9eb0ed`.
RAM execution/USB, mounted SD, firmware lookup/CRC, 2048-byte simulated
update/readback, ACK-gated reset and Supervisor return all passed. Card file is
5356 bytes / CRC2609F634, matching the known Supervisor. SPI diagnostics show
zero transfer timeouts and the corrected expected configuration.

All four saved before/after 131072-byte dumps match byte-for-byte. Original
bootloader hash remains `67f5d0310fcd069a0af6d571f5ac34308135f722d45d080b7afa4fb0ba6cf442`;
full flash remains `0754974cf4fcde7710a2631b829a5708a113e703f2d2ca41cebc57e0796e2bd6`.
Option/protection metadata remained unchanged. This qualifies **RAM preflight,
read-only SD and simulated updater**, not physical erase/program, a resident
FLASH-linked cold boot, actual application handoff or power-loss recovery. No
bootstrap/protection write and no programmer access occurred.

## SD RAM bring-up corrected and observed working

With the known card inserted and the USB cable fixed, the prior RAM profile
reproducibly completed its diagnostics without mounting SD. Stock-code comparison
confirmed explicit PA4–7 pulls/push-pull/speed and an SPI1 peripheral reset before
CR2 setup, unlike the inherited-state RAM initializer. Those differences were
corrected in both RAM and resident sources; no live flash reprogramming occurred.

`../motion_dumper/maintenance/artifacts/ram_sd_diagnostic_live_20261008.json`
now observes mount, firmware lookup and valid file CRC. The **5356-byte** SD file
CRC **2609F634** matches the known Supervisor image. Diagnostics show CMD17/R1=0,
stage23 read success, **8875 transfers / zero SPI timeouts**, CR1=0354, CR2=1700,
and expected GPIO configuration. The cached-sector signature is not a BPB
finding: it is the last firmware-data sector. The 2048-byte RAM-model update and
ACK-gated return also passed, without physical flash/option writes.

The diagnostic RAM image is **8084 bytes**, hash
`8ccdfdef0ba941c004159f7a78ac37f339f921e161f4d2ba3a47f9e8b48ccc59`,
with SRAM globals ending at 0x20003400 and 3072-byte stack headroom. Extra opcode9/10
diagnostics are read-only and compiled out of the resident loader. Its matching
resident candidate now uses **8096 bytes / 8192 padded**, SHA-256
`e680f86a76a56e392334ccd1a82f27422accabf7876cfd52bdc0f5fe1e9eb0ed`,
under `../motion_bootloader/artifacts/e680f86a76a5/`.

The first corrected SD run retained a host debug-opcode allow-list error before
model/reset completion; that was fixed without firmware reflash. A complete
corrected run is collecting before/after equality in
`../motion_dumper/maintenance/artifacts/preflight_live_20261008_sd_qualified.json`.
Actual flash erase/program, resident cold boot and power-loss recovery remain
unqualified; no permission to write is inferred from SD/RAM success.

## Operator correction: physical USB instability

User reports the USB cable was physically unstable and its positioning is now
fixed; recent random disconnects were physical, not firmware failures. Earlier
transport stalls/identity lookup failures must not be labeled firmware defects
without a stable-cable reproduction. The padding/service-gap workaround is
provisional; those experiments were confounded by cable state. RAM's exact
2048-byte HELLO schema mismatch was independently observed and remains a genuine
host expectation correction.

The first card-in attempt could not acquire Supervisor identity and stopped
before RAM execution/write (`preflight_live_20261008_sd_card.json`). USB was
reconnected with printer main power kept on, card inserted and fcupdate.flg
confirmed absent. A fresh stable-cable/card-in RAM preflight is running under
`../motion_dumper/maintenance/artifacts/preflight_live_20261008_sd_stable_cable.json`.
It remains non-flash-writing; do not treat a started run as qualification or
write permission.

## RAM preflight completed; full flash/protection unchanged

`../motion_dumper/maintenance/artifacts/preflight_live_20261008_complete.json`
records a **successful** complete live preflight (19:26:56–19:28:41 UTC). A
7756-byte RAM-linked profile uploaded/verified, explicitly executed, returned
actual RAM PC/SP, completed a 2048-byte **simulated** update and readback, reset
after acknowledged RUN, and reconnected to Supervisor.

All four actual 131072-byte captures before/after are byte-identical, independently
checked from saved files. Full flash SHA-256 remains
`0754974cf4fcde7710a2631b829a5708a113e703f2d2ca41cebc57e0796e2bd6`;
original 8 KiB loader remains
`67f5d0310fcd069a0af6d571f5ac34308135f722d45d080b7afa4fb0ba6cf442`.
Raw RDP/WRP/option bytes also match. Checksum manifest and protected captures
are in the adjacent `.json.files/` directory.

Qualification is **RAM upload/handoff, USB, status, simulated updater and return**.
It does not qualify actual flash erase/program, cold boot of the FLASH-linked
candidate, physical app handoff or power-loss recovery. SD diagnostic completed
but flags report **not mounted/no firmware**, so the SD fallback is still
unqualified. Physical RAM-origin flash probe was NOT TESTED. No bootloader or
option write occurred, and successful preflight is not permission to write.

## Live RAM execution and simulated update observed

The padded preflight acquired two matching full Supervisor-era backups, SHA-256
`0754974cf4fcde7710a2631b829a5708a113e703f2d2ca41cebc57e0796e2bd6`, and uploaded/
verified the 7756-byte RAM-linked profile. RAM USB re-enumerated successfully.
Its exact HELLO advertised the intended 2048-byte simulated bank; a host check
incorrectly expected 120 KiB and stopped. This was corrected without firmware
reflashing. Failed report is retained as `preflight_live_20261008_padded.json`.

`../motion_dumper/maintenance/artifacts/ram_status_live_20261008.json` and
`ram_model_live_20261008.json` record actual RAM status and successful **2048-byte
RAM-model** BEGIN/DATA/END plus full matching readback. Sampled PC was
`0x20001708`, SP `0x20003F20`. Explicit RUN/reset was acknowledged after the
model commit. Before model commit, standalone RUN was refused; that failed
attempt is retained in `ram_return_supervisor_20261008.json`.

No physical flash/protection write occurred. SD diagnostic completed but did
not report a mounted filesystem; do not claim SD functionality qualified or
assume the reason is card absence. Physical RAM-origin flash probe remained
NOT TESTED. A corrected full-chain run is collecting fresh before/after equality
in `../motion_dumper/maintenance/artifacts/preflight_live_20261008_complete.json`.
Starting that run is not itself a successful report or permission to write.

## Supervisor connected; RAM preflight transport qualification

User confirms the new test firmware connected. Cached USB identification shows
the exact Supervisor interface `1209:0002 / MPSM_MCU_SERVICE`, with the captured
chip UID. Initial preflight failed after 384 initial backup bytes with USB PIPE
(-9), **before any RAM upload, execution or flash/protection write**. Report:
`../motion_dumper/maintenance/artifacts/preflight_live_20261008_1.json`.

Read-only transport probes established that an even-length USB OUT (one ignored
zero pad byte after the unchanged MB1 frame/CRC) plus a bounded service gap could
read the complete **8192-byte original loader**, matching its `67f5d031...cf442`
hash exactly. Evidence: `../motion_dumper/maintenance/artifacts/padded_read_diagnostic_20261008.json`.
Host now applies that workaround; thirty host tests pass. This does not claim a
definitive driver cause. A fresh non-flash-writing preflight is running under
`../motion_dumper/maintenance/artifacts/preflight_live_20261008_padded.json`;
do not treat its start as execution/qualification success.

## Extended dumper / RAM preflight and commissioning tools built offline

User requested flash reading, writing and pre-flash RAM bootloader testing, plus a debugger-free boot-update unlock. The new temporary Supervisor is at `../motion_dumper/maintenance/artifacts/e6247b7aab11/sd_update_candidate/`: **5356 bytes**, SHA-256 `e6247b7aab11ab71b5faa851e7d5ba99a6a87b95fc667cea723f5ada8e133dc5`, linked at 0x08002000. Original loader, existing RO dumper and backups were not changed on the printer.

Its 10 KiB low-SRAM upload arena does not overlap live globals/stack, and its first 192 vector bytes remain shadowed until IRQ-off execution. It reads all flash, stages/arms boot-only writes while protecting its own executing code, and explicitly launches separately RAM-linked preflight/writer profiles. Software BOOT_ARM/COMMIT is a one-shot scoped unlock; the new loader never enables hardware WRP and neither tool performs RDP unprotect/option-byte writes. Actual WRP protection fails closed.

RAM preflight image **7756 bytes** (`fb8157f2d59398ee934d6819741d112448c689f1a6c19d457c418ddf3b85c50e`) tests real USB/SD/PC-SP behavior plus simulated updater writes; before/after full flash equality is required. It does not test physical erase/program. Separate all-RAM writer **5960 bytes** (`4c7d79e2ed5deeef6e733e492a8a79567dee6b2cd32b9e2f7c3288da70427a06`) supports full 128 KiB writes after exact profile/guarded read-probe checks, with explicit destructive authority and no rollback claims.

Host tool: `../motion_dumper/maintenance/tools/maintenance.py`; detailed gates/limits in its README/HOST_README. Twenty-eight host mock tests, service state tests, RAM-profile audits/tests and shared transport/engine tests pass. All work remains offline; no new firmware installation, RAM execution, flash/protection write or programmer access occurred. Next step is manually installing Supervisor as a temporary app, then separately authorizing **read-only/RAM-simulation preflight**, not bootstrap writing.

Shared-profile/session refinements rebuild the resident candidate as **8152 bytes used / 8192 padded**, SHA-256 `193bc9f44ff07459b21d6a0ea215f65ff30064993255196e12e55fc8e8dbd3e5`, in `../motion_bootloader/artifacts/193bc9f44ff0/`. Use matching ELF/manifests. It is still not installed or hardware-qualified.

## Bootloader reverse engineering and USB replacement candidate prepared

User requested REA-based analysis and reimplementation with USB direct updating. The exact captured loader was hash-bound through REA/Binwalk Evidence `ev_2bcced09382db8888bf7b58ff085e52ad6debf007a6875daa84c3faa1cd75f7b`; because the released REA native adapter rejects this host's installed Ghidra/Java versions, explicit Cortex-M0 mapping/decompilation used the existing Ghidra directly, without disguising versions or upgrading software. See `../motion_bootloader/reverse/FINDINGS.md` for static anchors and unresolved coverage.

An original-source candidate with SD fallback and USB vendor-control app updating fits the existing 8 KiB slot: **8144 bytes used**, **8192-byte padded image**, SHA-256 `350e1bcd79d6a2c88a23a1d5774fcef06d9b49bb4a64ad401510ad8073f7a549`. Current artifact: `../motion_bootloader/artifacts/350e1bcd79d6/bootloader_8k.bin`.

Application ABI remains 0x08002000 / 120 KiB. Normal writer cannot alter bootstrap/option bytes, uses receive/readback CRC and deferred vectors, and requires acknowledged explicit RUN. SD stays read-only; trigger removal is manual. OEM RDP/self-stamping paths and factory proprietary RAM identity ABI are not replicated. The USB transport is not standard CDC/ROM DFU; the supplied host utility uses libusb and an explicit UID serial.

All work was offline. Tests/ELF bounds audits pass, but physical startup, USB enumeration, SD flashing, watchdog/app handoff, power-failure behavior and installation are unqualified. No commissioning writer or bootloader installation is authorized/provided by this artifact. **Never install this boot-address image through the stock SD app recipe.** Current printer still runs the original loader and temporary dumper; keep originals and RDP-aware recovery planning intact. Prompt-before-any-CH341-access remains mandatory.

## Motion MCU full-flash USB backup completed

The user installed the temporary dumper and explicitly confirmed cold/idle backup readiness. The actual native USB product identified as `MPSM_F070_READONLY_DUMPER`. Two complete **128 KiB** reads match, the installed dumper bytes verify, and the **8 KiB** SD loader was extracted with plausible vectors. Capture directory: `../../../inputs/flash_dumps/mpsm_motion_f070_20261008_capture1/`.

- Full flash SHA-256: `af9063514e22e7ee6fa18fb3e5c732cee5abd1e0fa500cd6d59a102d4e4da11c`.
- Loader SHA-256: `67f5d0310fcd069a0af6d571f5ac34308135f722d45d080b7afa4fb0ba6cf442`.
- **RDP Level 1 (`BB 44`)**, with WRPR `FFFFFFFF` (no page WRP asserted); metadata unchanged before/after.
- No flash/protection write and no J-Link/CH341 access occurred. External readout-unprotect may mass-erase; do not accept automatic unlock. See `MOTION_USB_BACKUP_RESULT.md`.
- The dump contains the temporary application, not original Marlin. Marlin restoration and bootloader reverse engineering remain subsequent tasks; no writer was created or authorized.

## Read-only motion dumper prepared offline

At the user's request, `../motion_dumper/` now contains a separately built STM32F070CBT6 temporary USB acquisition application and read-only capture tool. No hardware/SD/programmer access occurred during this work. It links at 0x08002000, excludes the existing 8 KiB SD loader, contains no linked flash erase/program/unlock/option modifier, and reads main flash plus fixed identification/protection snapshots.

- Dumper package: `../motion_dumper/artifacts/sd_update_candidate/`, three identical **22,888-byte** images, SHA-256 `fcde0eaf21dd958dfbb34653a39bc76ae2aab84a65dee2ddc4fd54966fd07a3b`.
- Known motion restore package: `../motion_dumper/artifacts/restore_motion_sd/`, unchanged copies of the previously running `b730c1a758566572979e195b078161d2a1d7da1b7d65dd70e26831b2fde30a46` Marlin image.
- Nine host/protocol/GPIO tests and target ELF/layout/symbol audits pass. Physical installation/startup/USB capture is still pending.
- Installing the dumper replaces Marlin; its dumps include the temporary application, **not a preserved copy of the displaced application**. No writer or bootloader replacement is provided or authorized by this preparation.

See `../motion_dumper/README.md` for manual USB-disconnected SD installation, capture gates, saved-file layout and restoration. Keep J-Link for emergency recovery; do not unlock/unprotect on a read failure. Existing prompt-before-any-CH341-access restriction remains in force.

## UART update and reboot confirmed; reassembly may proceed

User confirms the display came back up successfully after the same-version authenticated UART update and explicit reboot. The USB → guarded M995 relay → display UART transfer, verification/commit, and subsequent boot are now hardware-observed for this 0.1.2 image. User plans to reassemble the printer; normal display updates can use this working software route rather than removing the Winbond.

Use the paced `tools/motion_relay_update.py`, not an unpaced terminal/carrier implementation. The updater remains locally armed, authenticated, and idle/heater-off gated. No new CH341 access is approved; prompt before any future access.

OTA association/transfer remains unqualified. Independent post-reboot UI1-link evidence and staged motion, fan, thermal, homing/clearance and printing qualification remain outstanding; successful display updating is not printer safety/printing qualification.

## Same-version UART update committed successfully

The paced host relay completed the full signed/authenticated 0.1.2 UART update on 2026-10-08. All **362,992 bytes** were acknowledged, followed by a matching authenticated UPDATE_END acknowledgment. Image SHA-256: `9248c89a504c27983be5e03f17ad4ab4e357751374171c972dddda1d6ffe2948`.

Evidence: `../artifacts/uart_0.1.2_same_version_paced_20261008.json`. The transfer ran 05:06:44–05:17:29 UTC (about 10 min 45 s), within the active-transfer lease. No relay/update error is recorded. The host requested relay release; no automatic reboot was issued. Explicit encoder-click reboot and post-update UI1/revision verification are still pending. This qualifies the authenticated transfer/commit path, not yet the entire post-reboot update cycle. OTA remains unqualified.

## 0.1.2 boot confirmed; software-update qualification in progress

User confirms the reinstalled display boots and reports 0.1.2. Same-version OTA attempts could not activate the maintenance Wi-Fi connection, even though a refreshed scan saw `MPSMV2-maintenance` at signal 54; neither attempt sent firmware. Reports: `../artifacts/ota_0.1.2_same_version_test_20261008.json` and `../artifacts/ota_0.1.2_same_version_rescanned_20261008.json`. Original Wi-Fi was restored after both. Do not equate a failed Wi-Fi association with a failed authenticated OTA transfer.

The first 0.1.2 UART trial obtained ESP HELLO but no BEGIN reply, with zero image chunks sent (`../artifacts/uart_0.1.2_same_version_test_20261008.json`). Native USB probes with the relay **closed**, using synthetic authentication data, isolated a command-length/burst problem before the ESP:

- Short 59-byte carrier returned `ERROR/RELAY_OFF` as expected.
- A 307-byte BEGIN-sized burst returned no relay error.
- The same-length command, paced as 32-byte USB writes with 5 ms gaps, returned `ERROR/RELAY_OFF` as expected.

Evidence: `../artifacts/uart_closed_relay_length_probe_20261008.json` and `../artifacts/uart_closed_relay_paced_probe_20261008.json`. No image chunks or flash writes were involved. This demonstrates the transport workaround; the exact native-CDC internal cause has not been established.

Host uploader now paces carriers above 128 bytes, keeping one logical command/CRC, flushing each fragment, and never hiding/retrying a short write. Nine relay transport tests pass. No ESP or motion firmware change is required for this host fix. Same-version paced trial: `../artifacts/uart_0.1.2_same_version_paced_20261008.json` once complete. Successful commit and subsequent reboot must be verified before claiming UART updates hardware-qualified.

## Display 0.1.2 programmed; boot verification pending

On 2026-10-08, after separate operator approvals for CH341 identification/backup reads and programming/verification/readback, the off-board W25Q32FV was programmed with the corrected full UI 0.1.2. Flashrom reported VERIFIED; a separate complete 4 MiB readback matches the composed image byte-for-byte.

- Fresh pre-write reads match: `6c129b7d2f35692b9457d1808ed0fa68b72c413841a0e5d940d7cc694e2d5dce`.
- Fresh primary image matched the known 0.1.0 application hash; earlier failed software updates had not replaced it.
- Programmed full-chip/readback hash: `8223964904c7a315e81bb8a344f1c0db8d3449af981b08f84f17cc0c58fdb682`.
- Every byte after the new 362,992-byte application is unchanged, including all resources/SDK/config data at 0x100000–0x3fffff.
- Backups, logs and `programming_result.json`: `../../../inputs/flash_dumps/mpsm_v2_recovery_20261008T035415Z/`.
- Chip reinstallation, displayed 0.1.2 revision and UI/encoder/maintenance behavior are not yet verified. Motion/thermal/fan qualification and end-to-end software updating remain pending.

No further CH341 access is authorized implicitly; prompt again before any additional probe/read/write.

## Latest decision: stop live retries; prepare display 0.1.2 offline

User chose off-board Winbond recovery and requires a prompt **before any CH341 access**, including probe and reads. No such access was performed during this preparation.

Display 0.1.2 is offline built/validated at `../artifacts/display_0.1.2/firmware.bin`: **362,992 bytes**, SHA-256 `9248c89a504c27983be5e03f17ad4ab4e357751374171c972dddda1d6ffe2948`. Thirty host tests, 42 updater FSM cases, 18 OTA-stack regressions, UI/fuzz/encoder/link/recovery tests and IRAM/layout validation pass. It is not installed or hardware-qualified. See `DISPLAY_0.1.2_RECOVERY.md` for changes and the fresh-read preservation workflow.

The final live retry `../artifacts/display_uart_relay_wait_local_20261008.json` obtained ESP HELLO after waiting for local entry, but still timed out at BEGIN with zero image chunks sent and no commit. Entry timing is therefore not the sole established explanation. Further live retries are stopped; display 0.1.0 remains installed until recovery.

## Motion controller verified after SD boot

On 2026-10-08 UTC, native USB M115 identifies **Marlin 2.1.2.8 (Oct 7 2026 21:42:33)**, matching the staged F070CB application. User reports that booting with USB disconnected resolved the earlier SD-installation failure. This is an observed successful procedure, not proof of the precise electrical cause.

- SD image SHA-256: `b730c1a758566572979e195b078161d2a1d7da1b7d65dd70e26831b2fde30a46`.
- Three identical 114,760-byte image-bearing files were copied and read-back verified on card UUID `6518-2DFD`; no formatting or G-code changes.
- Evidence: `../artifacts/motion_sd_staging_20261008T021715Z.json` and `../acquisition/after_usb_disconnected_sd_boot_verification.json`.
- M503 confirms steps X100/Y100/Z400/E411 and retained hotend/bed PID settings. M115 reports babystepping enabled and no probe/automatic leveling.
- User confirms the display detects the UI1 bridge and has locally enabled normal authenticated UART maintenance, not the physically isolated bench mode.
- Fresh M105/M27 before the display transfer confirms zero heater targets and no SD print: `../acquisition/pre_usb_relay_display_update_state.json`.

## Fan correction supersedes earlier documentation

The user identifies **PB3 / MALYAN_FAN2_PIN / FAN2 header as the PWM chassis/controller-fan output**. Earlier statements that this fan is always powered and that PB3 is not a fan output are superseded. The current installed motion image does not initialize PB3 as a fan. The user reports the default low state leaves this fan working; electrical polarity/duty and physical cooling are not independently qualified.

PB8 remains the combined part/heatbreak fan with max(request, 40% above 50 C) arbitration. Do not alter PB8 on the strength of the separate PB3 correction. Keep heat/movement qualification on hold pending controller-fan control review and physical testing.

## Display update candidate and pending verification

The revised full UI 0.1.1 includes Gray-code encoder interrupts, 10 MHz display SPI, nested menus, bounded repainting, and a locally vendored bounded ArduinoOTA receiver. It passes full-image/IRAM/layout validation and 24 host tests.

- Raw image: `../.pio/build/display_v2/firmware.bin`, **361,888 bytes**.
- SHA-256: `0c5937a12596d00e918c46efb09a05a0a908394e4c958a4ffc456d36e215fb7b`.
- This supersedes the earlier 361,552-byte 0.1.1 candidate; do not reuse its hash as evidence for this image.
- Transfer route: native USB guarded M995 relay to UI1 authenticated UART updater. No motion bootloader rewriting or external Winbond programming.
- Relay attempts did not install the image. `../artifacts/display_uart_relay_install_20261008T0223.json` records a HELLO timeout; `../artifacts/display_uart_relay_install_rearmed_20261008.json` records a valid ESP HELLO followed by a BEGIN timeout. Both have zero acknowledged image bytes and no commit. The no-image-write test in `../artifacts/display_uart_relay_auth_diagnostic_20261008.json` records native Marlin `ok` replies but no ESP HELLO reply. Cause remains unproven; display 0.1.0 remains installed. No image chunks were sent in these three attempts.
- Only click to reboot after a verified commit. Then verify the displayed revision, menu responsiveness and encoder behavior. OTA remains hardware-unqualified until an authenticated end-to-end test succeeds.

No heater command, motion command, M500 or automatic print was sent during these checks. Startup, watchdog, fans, thermal control, axis direction/limits and SD printing still need staged physical qualification before use.
