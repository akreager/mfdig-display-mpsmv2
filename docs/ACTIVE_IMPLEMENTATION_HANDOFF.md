# Active continuation — do not report full completion

## CURRENT — USB-triggered UART installed and hardware-qualified (2026-10-12)

Latest steering: user confirmed station MAC5c:cf:7f:fd:30:6a, cannot create a new
AP yet, and explicitly requested completing USB-triggered UART maintenance now,
deferring Wi-Fi diagnosis. User reports a deep scratch approximately one-third
into a wider antenna-geometry section: possible RF impairment, cause unproved.
No AP/driver or antenna modification authorized/performed in this step.

USB-entry COMPLETE for entry/handshake qualification. Fresh native cold/idle/
guard0 baseline: `artifacts/usb_uart_entry_predeploy_native_20261012.json`.
App-only94aa installed through `artifacts/motion_usb_uart_entry_swd_20261012/`.
Outer host shell timed out at120s while original OpenOCD body writer continued;
no body restart/reset occurred. Event-driven wait observed successful writer exit.
Completion marker +two identical full reads proved candidate body, erased vectors,
boot/options/UID and unknown-byte preservation. Tested continuation tool committed
only four vector halfwords, verified full preservation, resumed held loader and
issued one acknowledged RUN. Final proof: `continuation-report.json` in that
directory. Full flash SHA256:
`4b7802896bab787c0247148b245ef9f4e93f21439147fbd53ed665c7a9fa07ee`.
No boot/options writes, body replay or reset during continuation.
Host-only final phase
`usb-uart-entry-release-and-held-stage-proof` PASSED all checks, including
continuation proof/refusal tests and actual RELAY_EXIT->RELAY_OFF->ok cleanup
ordering: `artifacts/implementation-phases/20261012T054845Z-usb-uart-entry-release-and-held-stage-proof/report.json`.
Native boot proof: `artifacts/usb_uart_entry_postdeploy_native_20261012.json`;
M115 Oct12 01:28:34, M503 exactly unchanged (E411/E25/PIDs), normal cold/guard0,
USB-entry+ARQ supported, HAL ownership experiment absent (capabilities223).
Actual computer-led test from ordinary display operation PASSED:
`artifacts/usb_uart_entry_hardware_handshake_20261012.json`, actual ESP entry ACK,
HELLO, authenticated BEGIN+ABORT,17 logical ARQ packets, zero image DATA/bytes,
no commit, no ESP flash/reboot, no local wheel arming and no fault-service override.
CRC-native RELAY_OFF +ok proved release. Follow-up idle/cold/guard0/job/planner
queries passed: `artifacts/usb_uart_entry_postqualification_native_20261012.json`.
No hardware operation active. CURRENT motion is94aa, not6ba; current display stays
Net40 df5f. Full-image update through this new entry was NOT performed in this
qualification; earlier ARQ delivery qualification remains separate evidence.

This section supersedes the historical transfer-active/current2a149/SaveRAM notes
below. No hardware operation is active.

- Net40 df5f2628b94b (491184 bytes/RAM66668) was fully acknowledged and committed:
  `artifacts/display_net40_arq_transfer_after_user_cycle_20261012.json`.
  Cleanup verified relay OFF and guard0:
  `artifacts/display_net40_postcommit_native_cleanup_20261012.json`.
  User performed wheel reboot and reported normal startup/slightly improved
  responsiveness; exact revision label was not independently read. Current display
  is Net40; current motion is94aa239/modes223. Root private credentials remain
  current; archived credentials are not current.
- User now explicitly requires up to five FLASH credential records, saved even
  after association failure. RAM-only is superseded. Implementation is pending;
  preserve filament/appearance journal and unknown flash, verify readback before
  Saved, restore read-only at boot with NO auto-connect and never log passwords.
  Unchanged display guard491520 leaves only336 bytes in the installed build.
- Keyboard NameEntry scene pageKey and header pagination now remain stable across
  carousel control3->4. Host-only phase PASSED, all checks exit0, no hardware access:
  `artifacts/implementation-phases/20261012T053442Z-keyboard-stable-panel-viewport/report.json`.
  This source correction is not yet deployed.
- Network: user reports WPA/WPA2,2.4GHz,802.11r mesh on WS-AP3825i/OpenWrt;
  OPNsense DNSmasq supplies DHCP. SDK7/E1 alone gives no specific rejection cause.
  Stock ESP8266 Arduino3.1.2 station driver/authentication remains unmodified;
  application boot radio-off, explicit connects, disabled automatic connect/reconnect
  and event/ownership handling differ from default behavior. No WPA3/SAE backport.
- User supplied logs from both in-range APs. AP1 shows candidate Espressif station
  `5c:cf:7f:fd:30:6a` authenticated on `phy1-ap0` at Oct11 17:09:25 and Oct12
  03:47:25,03:48:00,03:51:31,03:51:56,03:52:48,05:07:51,05:08:31, followed by
  inactivity deauthentication at17:14:25,03:57:48,05:13:31. No associated,
  AP-STA-CONNECTED or EAPOL completion for that MAC appears in the supplied excerpts;
  AP2 excerpt has no entries for it. User confirmed MAC identity; phy1 band remains
  unconfirmed. Evidence points before completed association/WPA, not
  established DHCP failure. 802.11 authenticated does NOT prove password acceptance.
  Repeated key-addition errors accompany other clients' FT activity and cannot be
  attributed to the printer; RA-lifetime warnings concern IPv6 router advertisements,
  and udhcpc leases are the APs' own management leases, not printer DHCP evidence.
  Next diagnostic: confirm printer station MAC and AP band; correlate one fresh
  attempt, obtain association status/reason or test separate non-FT WPA2-PSK/CCMP
  SSID on same VLAN/DHCP server. No AP changes or speculative driver changes made.
- USB U1 entry/handshake qualification completed as above. Wi-Fi diagnosis and
  five-record flash credential storage remain deferred/pending; keyboard viewport
  source fix is tested but undeployed. ADC instability still blocks heating/
  mechanical tests. Do not infer full UI or thermal/mechanical completion.

## NEWEST — display2a149 booted; next Net40 fixes and USB-led UART entry (2026-10-12)

Actual frozen2a149 display transfer **COMMITTED successfully**:488784 bytes,
69214 native ARQ packets/oneIDwrap,real10185 ESP UPDATE_ACKs,8m40sec. Evidence
`artifacts/display_mode_clear_arq_transfer_20261012.json`; no fault-service override,
heaters/motors or automatic reboot. Postcommit cleanup **RELAY_OFF ACK +guard0**
verified `artifacts/display_arq_postcommit_native_cleanup_20261012.json`.
User explicitly used wheel reboot and reported new display firmware started.
`artifacts/display_mode_clear_operator_boot_20261012.json` distinguishes operator
boot observation from independently read exact version label. CURRENTESP is2a149 /
0.2.16-clear, **CURRENT credentials are root `build_credentials.private.json`**
(Wi-Fi-only AP), not archived1e494. Signing key unchanged; archive preserved; no
passwords/codes logged. CURRENTmotion6ba402 /ARQmodes95/e74/options unchanged.

User acceptance notes/latest requests:
- Scanning/keyboard work but all connects report DHCP timeout; cannot keep/save
  network details after failure and leaving menu. Must allow explicit saves to
  bounded5 RAM-only credential records even before successful association.
- Keyboard must dynamically mask previous characters and show only newest inserted
  character until next insertion. Keep Show/Hide, cancel/confirm, and hide on deletion.
- Splash never observed. Make it visibly complete/enabled before normal-page erasure.
- Explicitly trial **40MHz display HSPI** (flash clock unchanged), retain driver GPIO/
  initialization/rotation assumptions and480KiB repeatable image guard.
- **NEW authorization superseding old no-remote-UART-entry restriction:** add a
  native USB command allowing computer-led ESP UART maintenance entry. USB only,
  actual native source+cold/idle+exclusive guards+real ESP ACK before image data.
  It does NOT enable LAN/web or AP entry; physical AP/Wi-Fi-only policy unchanged.
- User now **has display in local UART maintenance** “when ready”. Do not ask again
  just to transfer next qualified image; wait tests/audit. No hardware command active.

Implemented source candidate **MPSM-UI1-0.2.17-net40**:
NetworkManager explicitSaveDraft()/canSave independent of connection success;
WifiDraft newSaveNetwork(RAM) option; failure/SSID recall preserves entered key.
Found concrete reporting bug: core3.1.2 **WL_WRONG_PASSWORD=6**, UI only handled1/4.
Now wrong-password/auth/association vs true DHCP are distinct; DHCP timer starts
at actual station-connected event, realSDK status/event/heap/MAC shown, IP cleanup
and manual DNS stay unchanged. No password logging. No claiming router issue solved
without device diagnostics. Two captured WiFi event handlers initially cost too
much; now **one public lifetime C WiFi.onEvent callback** (core fan-out preserved,
SDK callback NOT replaced) gives association/disconnect events without two capture
templates/shared handlers. Deprecated API use locally documented/suppressed.

RotaryEntry displayed() uses variable-length stars plus newest inserted char;
begin(existing)/explicitHide/delete/finish clear reveal marker, no timer hiding.
Scene clips to newest26 characters. New largeMPSM startup scene, fully painted then
enabled, **450ms visible hold after radio off**; no second framebuffer or redundant
full paint. Approved buildflagMPSM_DISPLAY_SPI_HZ40000000; recovery baseline stays10M.
Persistence/journal startup read-only, outline2px/page passes, controls untouched.

USB-led source: **M995 U1** (new motion capabilitybit128,expectedmodes223), same
normalB1 guards (notB2 override), grants lock/absolute15m then sends seq65534
UPDATE_ENTER payload`1,USB_UART`. ESP special handler requires fresh maintenance-safe
state,temps0..35,no pending action/exclusive update; stops normal network and begins
UART, returns actualUPDATE_ENTER_ACK`1,MPSMV2,1,UART`. No radioAP/flash/reset/action.
Host `--computer-led` requires actualMcu capability+cold/guard checks, and validates
actual ESP entryACK before BEGIN/image. Old unsupported ESP fails closed. LAN
RemoteApi allowlist unchanged. Physical current2a149 does not yet support entry.

Motion U1 candidate built/audited **119104/RAM11620/3776appheadroom**, SHA256
`94aa2390291e88fd452aef1e67c88d9459b4cd8b09d6795c528db5cbe301e6f1`.
Not installed; current MCU stays6ba. Seven actualrelay variants+ARQ/cache tests,
USBentry cold/moving/heater/no-source guards and pureESPentry admission tested.
Initial full phase **20261012T042750Z-display-net40-keyboard-splash-usb-entry PASSED**.
Display first build was492320 **800 bytes ABOVE guard**, blocked deployment; guard
was NOT raised. Single-C-callback optimization succeeded. Final full phase
**20261012T043822Z-display-net40-usb-entry-final PASSED**, both builds/audits pass.
Frozen ESP **491184 bytes/RAM66668/336 below491520 cap**, SHA256
`df5f2628b94b8a9cbe89216a8b0742a3a01b7c5b2a9552c00fb0f4cea6ea7bb3`, immutable0400
`artifacts/display_net40_df5f2628b94b.private.bin`. Complete app/nativefont/IRAM ISR/
imageCRC/preservation audit, expected0.2.17-net40 marker and displaySPI40 trial.

First Net40 attempt failed **before serial port open completed**, RTS-control
ioctlOSError71/ProtocolError. `artifacts/display_net40_arq_transfer_20261012.json`
proves relay=false,HELLO=false,BEGIN=false,zero image bytes,commit=false. Read-only
reopen also failed same way; USB still enumerated (nativeVID0483/PID5740), no kernel
disconnect events. No firmware/image restart or agent reset. User then **power
cycled system and returned to UART maintenance**. Fresh native M115/M503/M105
restored; current6ba/Oct11 23:53:51/E411/E25/PIDs unchanged/T17.22 B17.08 target/PWM0.
`artifacts/after_user_power_cycle_net40_native_settings_20261012.json`.
This control-endpoint fault is separate from ARQ bulk recovery; not proven fixed.

**NET40 GUARDED TRANSFER NOW ACTIVE**, shell`sh_12e779017001sDjdEoailB4SKe`, report
`artifacts/display_net40_arq_transfer_after_user_cycle_20261012.json`. Known port,
installed6ba ARQ, CURRENTROOT2a149 credentials, fresh guard/carrier/cold checks,
physical UART freshly rearmed; exactfrozendf5f image. No computer-led flag yet
(CURRENT MCU lacks U1/bit128), no motors/heaters/agent reset/reboot. Wait notification,
no competing target commands/polling. Initial failed attempt sent no image, so
this is fresh admission after operator recovery, not an uncertain-image replay.
Commit-proof is mandatory before requesting wheel reboot. ESP still2a149 until
newcommit/reboot/operator observation; never infer newversion from partial progress.

Next deploy order: **display first over installed qualified6ba ARQ**, since user
already has local UART ready; useCURRENT ROOT2a149 manifest. No computer-led flag yet
(oldESP/oldMCU lack it). Commit-proof then separate wheel reboot/user acceptance of
splash/40MHz/newmask/SaveRAM/realSDK eventdiagnostics. THEN app-only SWD deploy94aaU1
from exactCURRENT6ba ifcold/idle, preserveboot/options/UID; actualmodes223 and realESP
entryACK qualify `--computer-led --handshake-only` (BEGIN/ABORT,no DATA/flash/reboot).
Do not reset MCU during currently armed display waiting just to installU1 first.
No heating/motion/PID tests whileADCinstability unresolved. No completeUI claim yet.

## NEWEST USER STEERING — ordered packets / request-resend recovery (2026-10-12)

User explicitly requested fault tolerance: packet223 then225 must request224,
not halt the transfer on first loss. This supersedes earlier no-carrier-retry
policy **only for bounded, CRC-checked, duplicate-safe updater RAM packets**.
Ordinary motion/heating/unknown actions remain non-replayed; faults/unsafe owner,
image/auth boundaries, no automatic image restart/reboot and explicit ESP reboot
remain protected. `docs/FAULT_TOLERANT_PACKET_CARRIER.md` is the wire/safety contract.

Installed volatile-PMA candidatecb557 did NOT solve all loss:145 frames/924 receipts
then seq146/offset64/49-byte command,41 missing already at RX; all actual stages
equal, guard0, no init/queue violations. `motion_usb_pma_volatile_validation_20261012.json`
preserves it. Installed current MCU until new deployment iscb557; display1e494,
pending2a149 unchanged. Further HAL consume-before-retire experiment was drafted
but is **paused/opt-in only** (`custom_mpsm_rx_ownership=yes`), NOT bundled with ARQ
and not linked in the audited candidate. Do not claim an underlying wire-loss fix.

Implemented new `M995 P`/read-only`Z` packets: independent16-bit IDs/frame IDs/
offsets,16-byte data, per-packet CRC, max64 native bytes. Actual receiver holds
expected ID + exact last-packet cache (36 bytes) sharing legacy178-byte frame RAM.
Gaps NACK expected ID/cursor; duplicates including final re-ACK without append or
second UART forwarding. Whole-frame UI1 CRC/update-only gates still apply. Cache
commit follows pending/forwarding gates, so a refused frame cannot claim acceptance.
`M995 Rpacket` tagged RAM cursor; `Z0` explicitly resets only an unlocked/cold
RAM test session. Partial carrier prefixesM/M9/M99/M995 are discarded with NACK,
never executed/replayed, and do not abort a locked update. All other command,
injection, thermal/job/queue/emergency guards retained. No data-mode mixing.

Host `tools/carrier_arq.py` uses stop-and-wait ACK/NACK + cursor recovery, exact
packet resends (six retries/20-sec recovery budget,1-sec receipts). Accepted packet
with lost ACK is recognized by ID/frame/end/CRC WITHOUT retransmission. Only RAM
frame CRC failures can restart bounded assembly, not image admission. Relay uploader
selects ARQ when actual capability bit64 is advertised; explicit--carrier-arq
requires it. Native capability should beQ2modes95. Synthetic test uses read-only Z;
--usb-evidence still distinguishes wire loss from correct logical delivery.

Actual C++ relay/receiver tests pass, including223→225 requests224, duplicate-final
once-only forwarding, CRC/wrap/bounds/partial-prefix no-execution/no UART test.
Eight host injection tests pass:loss,ACK loss,truncation,CRC,short host write,
persistent-loss bound,largest64-byte packet and unforwarded RAM-frame CRC recovery.
The last test was added/passed after the full phase; target binary unchanged. Full phase
**20261012T024942Z-updater-ordered-packet-arq-final PASSED**. Both MCU builds pass;
strict LTO audit after final change: **118936 bytes/RAM11620/3944 app headroom**,
SHA256`6ba402db16960c9122e21177dc6ecfb7fb6fb7ab0790ca6fb06a05388c5f0c12`, frozen0400
`artifacts/motion_usb_arq_6ba402db1696.bin`. Linked ARQ state36 bytes, no HAL
experiment, shared package unchanged, no app flash/options writer. Adds40 RAM.

Fresh guard0/invalid0, T17.23/B17.28 targets/PWM0 recorded
`artifacts/before_usb_arq_guard_20261012.json`. **APP-ONLY SWD ARQ INSTALL VERIFIED
COMPLETE**, report `artifacts/motion_usb_arq_swd_install_20261012/report.json`:
exact CURRENTcb557 pre-erase proof, deferred-vector body verification, boot/options/
UID full preservation and one RUN. Final full flash SHA256
`8e047305fe6943568827da3d9d4b048dd818c61e6dc469005956887223b0aed7`.
Native postboot M115 Oct11 23:53:51; E411/E25/PIDs unchanged, targets/PWM0;
`artifacts/motion_usb_arq_postboot_settings_20261012.json`. Source uncommitted;
display still1e494, no ESP write. CURRENTmotion is now6ba402, notcb557.

**FIRST REAL ARQ QUALIFICATION PASSED**, report
`artifacts/motion_usb_arq_validation_20261012.json`:2048/2048 frames,12928 RAM ACKs,
32.583sec,765188 actual/expected wire bytes; all RX/dequeue/parser hashes match,
no init/queue violations, guard0 before/after. Actual Q2modes95. No loss occurred,
so this proves live ordered transport but not live retransmission yet.

**REAL INJECTED RECOVERY QUALIFICATION PASSED**, report
`artifacts/motion_usb_arq_injected_validation_20261012.json`:2048/2048 frames,
35.526sec,all5 planned faults recovered,4 retransmissions +1 lostACK cursor recovery,
3 NACKs,actual/expected765368 wire bytes with all stage hashes matching, guards0.
Read-only Z; no image/UART/relay/reset/actuators. Controlled host-only hooks injected:drop17,
truncate193 to10 bytes,send225 while224 expected (valid CRC), discardACK257,
badCRC513. Injection is forbidden for real forwarding/image traffic, and actual
wire observer sees transformed/suppressed bytes correctly. Two hook/privacy/gate
tests and eight host ARQ tests pass. Host NACK handling now also honors a peer's
expected-current-ID request when the rejected packet ID is ahead (your example).
Target image6ba402 unchanged; no extra flash/reset/UART/ESP/image/actuators.

**FULL-IMAGE-SIZED / PACKET-ID-WRAP QUALIFICATION PASSED**, report
`artifacts/motion_usb_arq_full_image_wrap_validation_20261012.json`.
12000/12000 frames (~576000 payload bytes),85047 logical packets (85045 normal
ACKs +2 cursor-recovered ACKs),219.43sec. All6 injected faults recovered inclACK65535,
one packet-ID wrap65535→1. Seven recovery requests /5 retransmissions /2 ACK
recoveries demonstrate one additional genuine MCU loss:44 bytes missing from
actual RX vs wire observer, but logical delivery completed. Actual RX/dequeue/
parser counts and hashes all agree, no reinit/queue violations, guards0. No test
UART/image/relay/reset/actuators. Do NOT claim physical wire defect disappeared.
Three hook/gate tests +eight host ARQ tests pass; current image6ba402 unchanged.

User then explicitly selected **Ready—install display update**, confirming fresh
local UART maintenance entry. **FROZEN DISPLAY TRANSFER ACTIVE**, shell
`sh_12e2dbb17001tC7EJsmGo5iyw4`, report
`artifacts/display_mode_clear_arq_transfer_20261012.json`. Known native port,
--fragment-carrier/--carrier-arq/actual guard+carrier diagnostics/cold preflight,
--wait-local-seconds180 (HELLO only until physical entry observed). Frozen
`artifacts/display_mode_clear_2a1490fa19e7.private.bin`,488784 bytes/hash2a149...;
**archived INSTALLED1e494 credentials** for this first signed UART upgrade,
not pending root manifest. No secret/image bytes logged; no heaters/motors.
Wait completion notification; no competing target commands/polling. This is now
an authorized actual display write, not the earlier synthetic validation.

Require actual commit_acknowledged before requesting the separate wheel reboot.
No automatic reboot or image/session restart. Native RAM ACKs are not ESP flash
progress; progress requires real UPDATE_ACK offsets. Only AFTER verified new ESP
boot switch CURRENT credential ownership to pending root/new Wi-Fi-only policy.
Display currently1e494 until proven otherwise; don't claim2a149 installed merely
from data progress. Thermal/mechanical qualification remains blocked by ADC faults.
Require logical completion + actual internal stage consistency, report recovered
loss/retry counts. Physical wire loss may remain; do not claim zero lost wire bytes
when recovery succeeds. No relay/ESP entry/UART/image/reset/actuators during Z test.
Only after real recovery qualification consider the frozen display's guarded
transfer with fresh local maintenance entry and archived installed credentials.
Heating/motion remain blocked by unexplained ADC instability; e74 boot unchanged.

## Latest continuation — bounded RX/dequeue/parser tracing (2026-10-12)

User explicitly requested continuing transport repairs. No display image retry or
actuator work. **App-only trace deployment and USB metadata correlation are
complete; the volatile-PMA app correction is installed and synthetic qualification
is active.** Display remains1e494. Expanding volatile-snapshot host interruption coverage still passed
(6173 callbacks), so do not assert a queue race without target evidence.

Added guided-only68-byte fixed-state `M995 Q3` evidence at actual CDC RX callback,
actual queue dequeue and actual parser input. Byte counters/rolling hashes, last
RX size/relative offset/before-commit queue fields, reservation violations and
init count; no bytes/credentials logged, queue changes, fault reset or retries.
Q2 modes15 advertises actual support. Host synthetic V capture`--usb-evidence`
compares host writes at all three boundaries; on failure only one explicit
newline resync then bounded Q3/Q0/Q2, no forwarding/reset/replay/image.
`docs/USB_RX_PIPELINE_EVIDENCE.md` has contract and interpretation.

Both MCU builds/audits pass; diagnostic LTO image116840/RAM11580/6040 app headroom,
SHA256`87bfc99aa42c3817b190c033d9a353648e63c5d21da1101470577eb57d697e12`.
Ordinary image has no trace/extra RAM. First full phase blocked only on a host
test fixture attempting to drop45 bytes from a25-byte window; corrected fixture
to a54-byte window (no target code change). Original failed report is preserved.
Final phase **20261012T003713Z-updater-rx-dequeue-parser-evidence-final PASSED**.
Both audits passed, immutable0400 image frozen:
`artifacts/motion_usb_pipeline_trace_87bfc99aa42c.bin`, exact SHA87bfc99... above.
**SWD INSTALL VERIFIED COMPLETE**, report
`artifacts/motion_usb_pipeline_trace_swd_install_20261012/report.json`.
Exact CURRENTd798 body proof before app erase,
WORKAREASIZE0, erased-vector body verification, full boot/options/UID preservation
and one verified RUN. Full flash SHA256
`ced03e6aec30aac95d44baf1ed132f7c0720ee1d251bf83b4db1c5184cfd629b`.
Initial postboot port open raced re-enumeration (no native command sent); kernel
proved new exact CDC product/serial, then a new read-only capture succeeded:
`artifacts/motion_usb_pipeline_trace_postboot_enumerated_settings_20261012.json`.
M115 Oct11 21:33:37; E411/E25/PIDs unchanged, targets/PWM0. It is a
diagnostic candidate, not a claimed remaining-loss repair; instrumentation may
affect timing. No boot/options or display writes planned.
Fresh preflight Q0mask0/invalid0 and heater targets/PWM0;
T18.12/B11.69 recorded `artifacts/before_usb_pipeline_trace_guard_20261012.json`.
This remains evidence of unstable cold ADC values, not thermal repair.
Additional host-only follow-ups pass:6 Q3 decoder/window tests including partial
response reassembly,2 complete capture tests against a fake serial module. The
failure test verifies exactly one V write, one newline, and Q3 localization with
no fragment replay or other hardware commands. All capture reports stay bounded,
timestamped, explicit completed=false until a full qualification actually passes.

**SYNTHETIC CAPTURE COMPLETE / FAILED**, report
`artifacts/motion_usb_pipeline_evidence_validation_20261012.json`:951 frames /
6009 RAM receipts +6009 native ok, then seq952/offset48/total95/49-byte command
unacknowledged with **zero received response bytes**. Built-in synthetic-only
single newline resync yielded61 response bytes, then actual Q3/Q0/Q2. No replay,
relay/UART/ESP/image/reset/actuators. Target guard0, no reinitialization or queue
reservation violation. **Host expected290009 window bytes, actual RX/dequeue/
parser each289970 (39 missing); all three actual hashes equal.** Loss is already
present at/before CDC callback—not between that callback, dequeue and parser.
This is actual count evidence, unlike the earlier visible-M99-only inference.

User explicitly approved **sudo USBmon printer-only metadata capture, including
loading usbmon if needed**; no install/device permission changes/reset/flash or
other-device logging. `sudo -n` required a password; none was requested in chat.
Using desktop Polkit authentication instead. Root helper
`tools/capture_printer_usbmon.py` never opens a serial/USB target or sends USB
requests; it only reads USBmon, filters exact sysfs1-1 VID0483/PID5740/serial207...
and logs sanitized submission/completion lengths/statuses (no payload or kernel
URB addresses). Its synthetic V child drops to UID1000/groups before execution.
Three metadata/privacy unit tests pass; no packages/mounts/permissions changed.

**CORRELATED CAPTURE COMPLETE / MCU LOSS PROVED**, files
`artifacts/usbmon_printer_rx_metadata_20261012.jsonl`,
`artifacts/motion_usb_host_mcu_correlated_validation_20261012.json` and `.log`.
36154 sanitized printer records;1439 bulk OUT completions /68127 bytes, allstatus0
and exact submitted lengths. No payload/other-device data or root USB requests.
226 validated frames /1431 receipts, then seq227/offset0/total95/48-byte command
timeout. That command's **host completion status0/actual48 bytes** is captured.
Window after subtracting actual pre/post diagnostics:1434 host OUT transfers and
1434 MCU callbacks;host68087 bytes vs RX/dequeue/parser68039 (48 absent). All actual
hashes equal, init unchanged, violations0, guard0. Thus the loss is in MCU receive
handling before CDC observation, not Linux short writes or parser/dequeue handoff.
Offline correlated proof `artifacts/usb_host_mcu_rx_correlation_20261012.json`.
Native endpoint max packet64 separately read from sysfs. USBmon module was enabled
as explicitly approved; no package/mount/device-permission changes. **No hardware
command running.** Installed motion remains87bfc/Q2modes15, boot/options unchanged.

Next tested candidate: hardware PMA table counters/address accesses in pinned
`stm32f0xx_hal_pcd.h` use unqualified RAM pointers (8 casts/6 declarations). MMIO
must be volatile; newer ST setters use__IO, and local correction also qualifies
counter getter pointers. `motion_patch/stm32_pma_volatile_backport.py` pins original
SHA256`d85d693f65bd41deb095333e1706d34ad5e26eaf0dc2888f5e224e33b0c92cc2`, retains
the full source/license and generates an8-macro overlay plus C11 type assertions.
No shared framework edits or queue/layout/heap/thermal changes. This is a concrete
MMIO contract correction, **not yet proof it fixes every remaining loss**.
Host actual-macro tests reject old nonvolatile pointer types and verify1..64-byte
RX capacity, hardware counter updates and separate IN/OUT addresses in simulated
RAM. Full phase **20261012T013017Z-updater-volatile-pma-registers PASSED**.

Build integration initially failed: direct forced full-PCD header initialized
CMSIS before USE_HAL_DRIVER (missing GPIO/UART); a normal-framework overlay fixed
that but forcing it into Marlin C++ broke its later UNUSED-macro initialization.
Corrected to **C translation units only** (all actual USB/HAL PMA accesses are C);
C++ headers unchanged, feature advertised through an explicit build definition.
**BOTH MCU BUILDS AND STRICT AUDITS PASSED** after C-only integration fix.
LTO candidate **116896 bytes/RAM11580/5984 app headroom**, SHA256
`cb557281c9bf253e117d8778d4010e7f3095dd8dfd7a388b4229945118099fdb`, frozen0400
`artifacts/motion_usb_pma_volatile_cb557281c9bf.bin`. Adds56 image bytes/no RAM
vs installed87bfc. Ordinary image122760/120headroom is audited, NOT deployment
candidate. Shared sources/header unchanged; linked single-bank endpoint table
and local PMA/queue provenance checked; no linked flash/options writer.
Additional actual-macro ARM GCC test reproduced stale-counter optimization:
unqualified getter folds hardware count change across a volatile event tozero,
qualified version emits two actual counter loads. This establishes compiler
contract defect, not the exact physical failure's sole cause. Test passes along
with1..64-byte capacity/layout and old-type rejection. No temperature smoothing.

Fresh Q0mask0/invalid0, T23.86/B15.70 with targets/PWM0 recorded
`artifacts/before_usb_pma_volatile_guard_20261012.json` (ADC still unstable).
**APP-ONLY SWD INSTALL VERIFIED COMPLETE**, report
`artifacts/motion_usb_pma_volatile_swd_install_20261012/report.json` proves exact
CURRENT87bfc before erase, erased-vector body verification, final boot/options/UID
preservation and one RUN. Final full flash SHA256
`cf364bc276be3320ccb5328ea6feff8b253012d920214a08c18efbe9ad10aa34`.
Postboot native M115 Oct11 22:33:58; E411/E25/PIDs unchanged, targets/PWM0;
`artifacts/motion_usb_pma_volatile_postboot_settings_20261012.json`.
**SYNTHETIC QUALIFICATION ACTIVE**, shell`sh_12dc893f3001T2t89MZ4fN5ziE`;
report `artifacts/motion_usb_pma_volatile_validation_20261012.json`.2048 frames /
180sec /--usb-evidence, no forwarding/ESP/image/reset/actuators. Wait notification;
no competing hardware command or polling. Display remains1e494/frozen2a149 untouched.
Requires actual Q2modes31 (bit16 PMA contract) and unchanged Q3
trace; synthetic V with --usb-evidence + exact echo must pass before any display
upload. No pacing/longer-timeout workaround, boot change or actuator test.

## Current status — burst test passes, fragment loss still blocks uploads (2026-10-12)

This section supersedes all older **ba3 installed / first-fix qualification
running** notes below. Do not claim transport qualification or full completion.

- First NULL-arm fix `6707aa53...` installed and booted with full preservation
  proof and one RUN (`artifacts/motion_usb_nak_swd_install_20261012/report.json`).
  Postboot M115 Oct11 20:51:38; E411/E25/PIDs unchanged. Full flash SHA256
  `9f39338b736aada20064c272477b4179a8149f53b27be474ffc3fdc0b3182ad0`.
- Physical **no-image M118 echo** failed at193 bytes after9 successful bursts
  through192. No reset/retry/ESP entry occurred. Newline-only resynchronization
  recovered just70/187 payload bytes (117 lost) and native ok; Q0 clear, Q2 modes7
  zero decoder rejects. Reports `motion_usb_nak_exact_echo_stress_20261012.json`
  and `motion_usb_nak_after_echo_timeout_20261012.json` under `artifacts/`.
- Found additional actual lower-layer defect: pinned CDC OUT uses **double PMA
  buffering**, HAL frees a bank before the queue callback checks capacity.
  Additional packets can use an unreserved advancing RAM pointer/accumulating
  count. Actual-source queue/callback + actual HAL RX branch reproduces unread
  queue collapse despite the NULL-arm fix. Mocked hardware ownership remains a
  model, not proof of every physical failure's sole cause. Single-bank OUT test
  preserves all193 bytes by NAKing until the consumer supplies valid space.
- Workspace-only second candidate changes one endpoint row to single-bank OUT
  at existing PMA base160; EP0/IN addresses unchanged, second bank left unused.
  Original source hashes pinned; shared PlatformIO package never modified.
  Strict audit checks the **linked five-row endpoint table**. Both builds pass.
  Frozen image `artifacts/motion_usb_single_bank_d7982971bb12.bin`, 116152 bytes,
  RAM11512, 6728 app headroom, SHA256
  `d7982971bb12246a3665f9b106f55cf4298ef49b83663225b2c8464ccf10b395`.
- Full host phase passed:
  `artifacts/implementation-phases/20261012T001120Z-updater-single-bank-hal-backpressure/report.json`.
  Includes9 native suites/actual bridge-relay-parser/updater/host transport/echo
  tests and expanded actual-source CDC/HAL tests.200000 callback/drain boundaries,
  6151 simulated ISR arrivals between volatile snapshots passed. Separate full/
  minimal boot EP0 mocks pass but establish no bootloader physical repair.
- **APP-ONLY SWD INSTALL VERIFIED COMPLETE**; report
  `artifacts/motion_usb_single_bank_swd_install_20261012/report.json` proves body
  with erased vectors, final app/boot/options/UID preservation and one RUN.
  Final full flash SHA256:
  `eeb112a70fe853c69d3056b8475478387578a3a6eb4aaf4f2468121e4cbd37e8`.
  Fresh preflight Q0mask0, T17.62/B18.19, targets/PWM0;
  `artifacts/before_usb_single_bank_guard_20261012.json`. Uses exact CURRENT6707
  proof before erase, WORKAREASIZE0, body proof/erased vectors, final boot/options/
  UID full proof and one RUN. Native postboot M115 Oct11 21:11:34, E411/E25/PIDs
  unchanged, M105 targets/PWM0. Evidence:
  `artifacts/motion_usb_single_bank_postboot_settings_20261012.json`.
- **EXACT ECHO PASSED:**448 bursts /84096 exact bytes, lengths63–383,32 rounds,
  guard clear before/after. Report
  `artifacts/motion_usb_single_bank_exact_echo_stress_20261012.json`. This proves
  improvement beyond the previous193-byte loss, not overall updater reliability.
- **M995 V STRESS FAILED:**22 validated frames /146 CARRIER_ACK +146 native ok;
  sequence23, offset64 of93,48-byte native command timed out. No automatic retry,
  reset, relay entry, ESP maintenance, UART/image/flash/actuator activity.
  Report `artifacts/motion_usb_single_bank_validation_stress_20261012.json`.
  Subsequent bounded passive read was empty. Newline-only resynchronization
  recovered `echo:Unknown command: "M99"` and native ok: only3 visible command
  characters. This does **not** distinguish45 dropped bytes from embedded NUL/
  corrupted bytes; actual RX/dequeue/parser counts were not available then.
  Fresh Q0mask0/Q2schema2modes7 no decoder faults;
  `artifacts/motion_usb_single_bank_after_validation_timeout_20261012.json`.
  No B0 needed: V never entered/locked any relay. **No hardware command running.**
- Stop deployment/image retries. Next investigation must trace remaining
  short-packet loss below the fragment decoder (HAL/queue/parser ownership), with
  bounded actual packet/queue evidence or a deterministic reproduction—not just
  longer timeouts or pacing. Current deployed motion remainsd798 (single-bank+
  NULL-arm fix); do not reinstall old6707/ba3 blindly. Keep both verified SWD
  backups and frozen images. Echo tool retains bounded response length/prefix/hash
  evidence. Host-only follow-up now also records failed fragment response lengths,
  receipt/native-ok flags, incomplete-line size and deferred-reply count, without
  native text/credential contents.20 host transport tests pass. This follow-up
  was not rerun on hardware; the immutable failed report remains unchanged.
  USBmon discovery at `/sys/kernel/debug/usb/usbmon` was permission-denied; no
  privilege escalation/module loading/system permission change was attempted.
- ESP remains `1e494`; pending immutable display `2a149` untouched. No display
  image retry has occurred. Boot modifications authorized **if necessary within
  8 KiB**, but e74 is unchanged. ADC instability remains unexplained: heating,
  movement and PID qualification stay blocked. See `docs/UPDATER_USB_BACKPRESSURE.md`.

## Highest priority: physical display correction (supersedes stale transfer notes below)

## LATEST STEERING — outlined build booted, new UI/network/ADC goals active

### TOP PRIORITY LATEST POLICY / hardware status — supersedes signed-AP notes

**NEWEST LIVE STATUS (after user chose relay route):**

### URGENT SUPERSEDING: motion app interrupted; explicit SWD recovery running

**LATEST — prior interruption fully recovered, short-carrier support installing:**

**NEWEST COMPLETE / LIVE TRANSFER:**

### LATEST: image retries stopped; actual upstream USB backpressure defect found

**LATEST VERIFIED / ACTIVE SWD APP FIX INSTALL:**

- FinalUSB-backport+Vdryvalidation build **116152/RAM11512/6728appheadroom**, hash
  **6707aa53d535ad2744caee891740f4f5728452b1d4d70e4df553be9edec5a661**, frozen0400
  artifacts/motion_usb_nak_6707aa53d535.bin. Bothbuildsstrictauditpass inclactual
  patchedobjectprovenance/sharedpackageunchanged/USBD_CDC_ClearBuffernotlinked.
  Phase **20261011T235124Z-updater-nak-backport-and-dry-validation** complete:
 9sanitizer/8bridge/3relay+parser +actualold/newCDCtest10000wraps +19hostrelay
  +20updater tests. Earlier762dc hash supersededbyV-capability build.
- User explicitly authorizedupdaterrepair, SWDrecovery andbootchangesifnecessary
  within8KiB; currentfixisdifferent**APPUSBcore only**, NOTbootloaderreplacement.
  Appdeploymentcontinuesunderthatscope. BeforedeploymentnativeQ0mask0/count0,
  T17.40/B18.00 targets/output0 recordedbefore_usb_nak_backport_guard_20261011.json.
- **App-only SWD fix INSTALL RUNNING**, timeout0 shell
  `sh_12d655a08001S3omMQqadidU9U`, folder
  `artifacts/motion_usb_nak_swd_install_20261012/`. SamequalifiedcoldM997/HELLO,
  verifiedCURRENTba3 bytesbeforeerase, WORKAREASIZE0, appbodyverifybeforevectors,
  e74/options/UIDfullproof/oneRUN. NoUSB/SWD/hardwarecalls/pollingwhileit runs.
  Waitnotification, inspectreport forcompleteproof/RUN; iffailedleaveheld/noauto
  image replay. CurrentESPstill1e494; pending2a149mode-clear imageunchanged.
- AfterSUCCESS verifynativeM115/M503/M105/Q0/Q2; newQ2schema2modes7supports**V**
  read-only dryfragmentvalidation (currentlyba3modes3cannotV untilnewappRUN).
  Run `tools/stress_carrier_validation.py --port KNOWN --output NEW --frames2048
  --seconds180 --operator ... --execute`: NO B1/B2/localESPentry/forward/flash/
  imagechunks, syntheticDATA-shapedframeswithrealCRC/RAMreceipt/nativeok. This
  exceedsprior~6733fragment failureload. MustPASSbeforeanydisplayimage retry.
  Ifvalidationtimesout preservepartialnative-stream evidence andnoautoreset/
  uncontrollednewline image replay. LastfailurecleanupalreadyprovedrelayOFF.
- User's8KiBbootauthorization nowrecorded; noRootBOOTimagewrittenyet. Investigate
  customEP0 bootupdaterseparatelyifneeded, preserveold e74asrecovery baseline and
  appbase/options; no unprotect/broadchip erase. PhysADCraw6–7CjitterandWi-FiLinux
  interopstillunresolved; doNOTclaimbackportfixesthoseorallowsheating/movement.

- FragmentedESPtransfer FAILED53760ackbytes: timeoutnativefragment4s, NOcommit/
  signedabortACK. Reportdisplay_mode_clear_acknowledged_carrier_transfer_20261011.json.
  SourceApp healthyba3, ESPstill1e494. Explicitcleanupnewline+M995B0 **RELAY_OFF
  proved** /Q0mask0/Q2nofault; after_fragment_timeout_native_cleanup_20261011.json.
  No activeUSB/SWD/transfercommand now. Don'tclaimlastattemptwasacknowledgedabort.
- User: “time toupdatefirmwareupdater itself.” Stopblindimage/pacingretries.
  User ALSOexplicitlyauthorizesbootloaderchangesifneeded withhard **8KiBbootblock**
  budget; SWDrecoveryavailable. Earlierabsolute“neverchangeboot” notes superseded
  onlybythisscopedauthorization. Preserveappbase0x08002000/options, e74baselineand
  backups; no unprotect/optionchange. Bootloadernotyetmodified.
- **ConcreteUPSTREAMfix found:** STM32duino2026-08-25commit
  cd7b8c243dadc6c480294e8f11069e39d3daf724 (“stoparmingOUTendpointwithaNULLbuffer”).
  Pinned1.9callbackonRXfull callsUSBD_CDC_ClearBuffer ->PrepareReceive(NULL,0),
  canACK/retrycopytoaddress0. FixleaveOUTunarmedNAKuntilnormaldrain/rearm. Notyet
  physicalsolecauseproof orADC/WiFif ix. Currentupstreamqueueotherwiseunchanged.
  No otherportconsumerfound; ModemManager/brlttyinactive; kernelnoUSBresetentries
  infailedtransferwindow. Allreadonlydiagnosis. docs/UPDATER_USB_BACKPRESSURE.md.
- ImplementedHASH-PINNED workspacebackport motion_patch/stm32_usb_rx_backport.py,
  originalSHA cf4b4115b80ac79c74c9e019593d1065e130a5ec469e5b0f331843e050b670b4.
  BuildmiddlewaregeneratedreplacementCoreCfileunder.pio/build; sharedpackageNOT
  edited. FirstmiddlewareObjectreturnfailedbeforecompile, correctedreturnCnode.
  BothMCUbuildspass. Auditrequiresprovenance/unchangedsharedcore andno linked
  USBD_CDC_ClearBuffer. Intermediatecandidate762dc...116024/RAM11512/6856headroom
  audited; NOTfinalbecausevalidationcapaddedlater, don'tfreeze/deployoldhash.
- Actualold/newRXcallbacks+actualCDCqueuehosttests oldNULLarmreproduced, patched
  NAK/drain/rearmbytepreservation10000wraps/odd/shortpackets PASS. Newportabletest
  tests/stm32_usb_rx_backport_tests.py isnowincludedin implementation_phase.py
  alongside18+hostrelay and20updater tests (notjustmanualpass).
- Added guided-only **M995V** read-only fragmentvalidation outsideanylockedrelay,
  requiresnormalidleguard/currentqueueproof; noUARTforward/lease/ESP/flash. Q2
  schema2capability nowmodes7(bit4validation), ordinarymodes1. Same16bytebounded
  assembly/CRC/update-onlychecks; tools/stress_carrier_validation.py usesactual
  capability/guard andsyntheticframes only. Mustqualifyabovepreviousfailureload
  beforeanynewimageattempt. Hosttransportvalidate_only usesVnotF, waitsRAMACK+
  nativeok; no retries. It doesn'tclaimflashprogress. Testsadded butfinalphase
  stillrunning; currentINSTALLEDba3hasmodes3 anddoesNOTsupportV/backport.
- **HOST-ONLY FINALCHECKS RUNNING:** finalbothMCUbuild shell
  `sh_12d60dbb20014cBtZnQPxIFOo8`; phase
  updater-nak-backport-and-dry-validation shell `sh_12d60dbb70015rq3bFlq7RrX6e`.
  Waitnotifications (don'tpoll). Thenauditnewhash/freeze; nohardwaredeployment
  started. Currenthardwarestill ba3/e74motion+1e494ESP, normalrelayOFF/Q0mask0.
  PendingESP2a149/0.2.16 frozenunchanged/rootAPnewcredentialsnotdeployed.
- Next: testupdatedUSBcore appviaqualifiedSWD(app-only) ifcold/idle andauthorized;
  nativeQ0/Q2modes7 /M115/M503 thenboundedVstress**withoutESPentry/imagebytes**.
  Noheating/movement/PID whileADCraw6–7Cjitterunexplained. InvestigatebootEP0
  updaterseparately onlyifneeded, within8KiB. Notfulltaskcompleted/uncommitted.

- App-only short-carrierSWDupdate SUCCESS, **ba3c42ace68f9381ed3adf7393f098b9e369d9aa67306830b5be3c686286b7e3**
  nowINSTALLEDmotion116072/RAM11512/6808headroom. Exactbodyverifiedbeforevectors,
  fullapp/boot/options/UIDdoublechecked, onecoldM997entry +freshHELLO/oneRUN ACK.
  Noactuators/unprotect/boot/optionswrites. Fullflash
 14bc77b8955bc92faf4e1f9efca0897accb07f725b18cc81193d8f4b0e576574.
  Reportsmotion_short_carrier_swd_install_20261011/ andpost_boot/native_capability.
  NativeM11520:13:31,M503E411/E25/PIDsunchanged,M105off,Q0mask0/Q2schema2modes3
  fragmentcapabilityproved. Oldd07 no longerinstalled; currentApp no longerpartial.
- User explicitly **fresh UARTready/proceed** afterSWDupdate. **ONE fragment-carrier
  ESPtransfer RUNNING**, timeout0 shell `sh_12d49d4630011fjapJZfohGo1E`, report
  artifacts/display_mode_clear_acknowledged_carrier_transfer_20261011.json. Frozen
 0.2.16/488784byte2a149 image +ARCHIVEDINSTALLED1e494credentials, normalB1 NO fan
  exception, coldpreflight/Q0/Q2 capability required, --fragment-carrier, every
  command≤64 and16rawbyteRAMfragments withreceipt/nativeokstop-and-wait. Noimage
  progressuntilactualESPUPDATE_ACK. Noartificial2/5msgap/noauto fragment replay.
  NootherUSB/SWD/controlcalls orpollingwhiletransferruns. Waitfornotification then
  inspectexactackbytes/commit/diagnostics. Failure stops andabortreceiptgoverns;
  noautomaticnewsession/reboot. Successneedsuserwheelclickforexplicitdisplayreboot,
  new0.2.16UI +maintenanceclear/page/splash/fixedtemp/direction/password acceptance.
- Ifnewdisplaybootsverified, CURRENTESPcredentials becomependingROOTprivateJSON
  (new12charAPcode +ap_recovery_wifi_only=true); oldarchived1e494onlyforfallbackold
  image. DoNOTswitchthatclaimbeforeverifiedcommit/boot. FuturephysicalAPupdates
  requireonlyWiFiauth, noOTApassword/signingsecret; integrity/layout/gates retained.
- Thermalrawjitterstillunresolved (270samplecapture6–7Csteps), heating/motion/PID/
  mechanicalprintingqualificationblocked. NoADCacquisition/protection changes.

- Recovery r2 SUCCESS: bodyverifiedwhilevectorserased,4halfwordvectorcommitlast,
  exactapp/boot/options/UID checkedtwice, freshHELLO/RUN ACK, noreset/unprotect or
  actuators. Installedmotionnow**d07ea11ba8d65192a39fba2f78268f84290d12390612741eeddab621d05119da**,
 115344/RAM11332; fullflashabb53a5b7a0f5ff552963dcb7dc4b1a0960532213a1d7654968b6dad4dd6cd80.
  NativeM11518:36:16/M503E411/E25/PIDs unchanged/M105off/Q0mask0/Q2schema1zero prove
  boot andsupport. Reports motion_carrier_adc_swd_recovery_r2_20261011/ +post_boot
  +native_q0_q2. MainboardisNOTcurrentlybricked/heldpartial anymore.
- 60sec Q0/Q1/M105 capture270samples: hot13.525..20.722C/maxstep6.821C,
  bed13.813..20.722/maxstep6.166, rawsum changes644/585. Off/no faultsrecorded but
  **realraw instability persists**, notUIformat/“fixedwire” proof. Heatingblocked.
  artifactafter_wire_repair_swd_raw_thermal_60s_20261011.json. NoADC acquisition edits.
- ESPsource0.2.16-clear audit+9native/8bridge/3relay/parser phase
 20261011T223519Z-maintenance-mode-surface-clear pass. Frozen0400
  **488784/RAM66396/hash2a1490fa19e7079bb3704b5e34994fe78a6e3367382a64fd954bcdd82ced04b9**
  artifacts/display_mode_clear_2a1490fa19e7.private.bin; only2736bytescapheadroom.
  Containspage/windowoptimization/fixedtemp/splash/networkdiagnostics/actualcase/
  APWiFi-onlyauth/12charcode/fullclearONCEpermaintenancemodetransition inclreturn.
  ESPstillINSTALLED1e494, newimageNOTcommitted. Initialcc344frozenkeptunchanged.
- One newlyarmednormal B1/5ms transferwithQ2failedafter1680bytes,signedabortACK,
  guard0/no thermal fault. **Exact charloss:** expected186hex,received163 (23lost),
  firstfailure LENGTH; reportdisplay_mode_clear_carrier_diagnostic_transfer_20261011.json.
  Noautotransactionrestart. Stopusinglonglines/pacingguesses. SDKCDCqueue192bytes.
- Implemented guided-only **M995F** 16rawbytefragment withseq/offset/total, eachnative
  command≤64; one178byteRAMassembly. HostwaitsCARRIER_ACK(RAMreceipt)ANDnativeok
  eachfragment; onlyfullCRC-valid/update-only frameforwardstoESP once. ActualESP
  UPDATE_ACK aloneadvancesflash/imageprogress. Allnative/local/safety/queue/owner/
  lease/signature gatesretained, nofragretry. Schema2Q2 capabilitymodes3required,
  oldschema1hexonly. docs/ACKNOWLEDGED_USB_CARRIERS.md hascontract/evidence.
- 18hostrelay tests +9native/8bridge/3relay/parser phase
  **20261011T231316Z-acknowledged-short-usb-carriers** pass. BothMCUbuildspass.
  Frozen116072/RAM11512/6808headroom candidate
  **ba3c42ace68f9381ed3adf7393f098b9e369d9aa67306830b5be3c686286b7e3**,
  artifacts/motion_short_carrier_ba3c42ace68f.bin. User **InstallviaSWDandcontinue**
  explicitlyapprovedapp-onlysupportupdate +subsequentguardeddisplaytransfer.
- **APP-ONLY SWD UPDATE RUNNING**, timeout0 shell `sh_12d411f71001o9iQiC3cWsb5s8`, folder
  artifacts/motion_short_carrier_swd_install_20261011/. GeneralizedSWDhelpercurrent-
  image modeperformsacknowledgedcoldM997/HELLO toqualifiedheldboot, verifiesCURRENT
  d07bytesbeforeanyerase, bodyapp-only, vectorslast, fullpreservation/oneRUN. Before
  resetQ0mask0/T18.11/B17.55/off recordedbefore_fragment_support_guard_20261011.json.
  NoUSB/SWD/reset/polling whileupdate runs. Waitcompletion/report. Ifsuccess verify
  nativeM115/M503/M105/Q0/Q2schema2+modes3. ThenfreshlocalESP UARTentrymaybeneeded;
  userauthorizedsubsequentdisplaytransfer. Runfrozen2a149withARCHIVEDINSTALLED1e494
  credentials, --cold-preflight --guard-diagnostics --carrier-diagnostics
  **--fragment-carrier** (no artificialgappacing/bitoverride). NewrootJSON applies
  onlypendingnewESP APcode, notinstalledlegacyclient. NoextraAPauth/signing model.
- MB1hostupload/readbacknow32bytepayloads =>48bytecontrolpackets(singleEP0), aligns
  every2KiBpageforexistinglongerasepacing.5offline tests pass; NOTphysicallytested,
  bootloaderunchanged. NoDataUploadretrieswererunusingthisafterrecovery.

- d07diagnostic MB1 install failed **duringDATA at100544 acknowledged bytes**, not
  postcommit. **ABORTACK=true, NOcommit/RUN**. MainboardcurrentlyhaspartialAPP and
  deliberatelyerasedvectors, so mustNOTRUNpartialapp. QualifiedheldSWD twofullreads
  identify `swd_partial_upload_identification/identification.json`:
  flashhash0a9db417b1da033c1ed0be06cb92345a9e495406c05addaf8e1a57bd607504fa,
  vectorsFFFFFFFFFFFFFFFF, receivedbodymatchesd07through100544, e74boot/options/UID
  unchanged. Appunavailableuntilverifiedrecovery. DoNOTtrydisplaytransfer/queries.
- User explicitly selected **Recover app over SWD**, samecandidateapp-only, SDout/
  coldidle, deferredvectorsuntilbodyproof, boot/optionsunchanged, oneverifiedRUN.
  `tools/recover_motion_app_swd.py` usesqualifiedpinnedUID/JLink100k/freezechecks,
  **WORKAREASIZE0** (no loaderRAMscratch), erasesonly apppages coveringbody, body
  at0x08002008 verifiedvia2fullreads againstexactexpectedflash BEFORE4halfword
  vectorwritesinorder4,6,0,2 (SP highlast). Fullapp/boot/options/UIDcheckedagain,
  resumeheldloader thenfreshHELLO/oneRUN; noreset/unprotect/optionwrite/autoreplay.
 4offlinebounds/vectororder/actualtemplateindent tests pass.
- FirstSWDhelperattempt failedinSCRIPT PREPARATION BEFOREflashcommand: substring
  indentationbug. Evidence `motion_carrier_adc_swd_recovery_20261011/` retained,
  annotatedbody_flash_command_issued=false. Correctedtestedhelper usesline.strip
  checks. It didnotmutatetarget orRUNanything.
- **SWD RECOVERY r2 RUNNING**, timeout0 shell `sh_12d1952300010djp7xqxidHVfC`, folder
  `artifacts/motion_carrier_adc_swd_recovery_r2_20261011/`. App-onlyslow directSWD
  programming maytakeminutes atqualified100kHz/zeroRAMworkarea. DO NOTaccessUSB,
  SWD, reset, polloutput or launchotherhardwarecommandswhileit runs. Waitnotice.
  Readreport forbody_verified_vectors_erased/full_app_boot_options_uid_verified/
  run_acknowledged. Failurebeforevectorcommit leavesappinvalid/held; noautorun or
  USBrestart. SuccessthenindependentnativeM115/M503/M105/Q0/Q1/Q2 coldqualification.
- UserlatestDISPLAYsteering: **entry/UART/OTA maintenancemodetransitions needfull
  screenclear**; ordinaryoptions/menunavigation shouldn'tfullrefresh. Implemented
  app/maintenance_surface.hpp portableModeTracker +Application one854×480blackfill
  perEntry/Uart/Ota/Verified/returnNormal transition, resetsoldpaintcache, never
  repeatsclearforprogress/wheelselection. otaTransport getteravoidsstaleOTAbytecounts
  mislabellinglaterUARTmode. CurrentSOURCE **0.2.16-clear** notyetbuilt/audited/frozen.
  Phase `maintenance-mode-surface-clear` shell `sh_12d1b305a001M5egdVZcSysroF`; both
  ESPbuild shell `sh_12d1b305f001uqaVWD8nTCEyx7` pendingnotifications. Existingcc344
  frozen0.2.15 remainsunchanged, NOTinstalled. Neednewaudit/hash/freezeafterpass.
- Userprovided https://github.com/unsplorer/esphome/tree/mpsmv2_tft . Inspected
  TFT.cpp/h: sameGPIO12pixel/15commandlatches +same-colorretention optimization
  (oursalreadyhas),40MHzSPI (stockceiling), per-pixelwindowprogrammingnotimprovement
  overourscanlines. Itsinit/rotation/format differ; doNOTadoptunverifiedregisters/
  cachedcoloracrosscommandboundary orassumecontrolleridentity. Usefulfortargeted
  futureclocktest onlyafterrecovery (ourSPIstill10MHz). Read-onlyreference, nocopy.

- Final0.2.15AP-only/case/page/splash/IP image audited/frozen0400 **488624bytes/
  RAM66384 /2896capheadroom**, SHA256
  **cc3441bd113324904fffd646b9d223f9414c265ccb050af4e533b39520c0100d**,
  `artifacts/display_ap_only_cc3441bd1133.private.bin`. Phase
  `20261011T211955Z-wifi-only-ap-wording-final` completed9native/8bridge/3relay/parser.
  Earlierb7d3 hash superseded. Still NOTcommitted/booted.
- User chose **mainboard relay instead of phone uploader**. He found/fixed a
  broken J-Link wire (housemate bump suspected), power-cycledmainboard himself,
  rearmedESP UART, and nativeSTM32 USB nowenumeratesagain. FTDI_A25M86CW remains
  unidentified andUNTouched. Ralink wasremovedbylatestUSBlist; don'tassume wlan1
  existswhenreturningtoWiFitests. SWD mainboardwire repaired, no claimADCfixed.
- NativeQ0/M105 freshafterusercycle: mask0, firstfaultnone,count0,16.80/18.08C/
  targets/output0 (`after_probe_wire_repair_guard_20261011.json`). One newlyarmed
  **normal B1, NO fanexception, 5ms** displaytransfer attempted. FailedPACKET after
  **5184bytes**, signedabortACK, noc ommit/reboot. Guardremained0/count0 atfailure:
  `artifacts/display_ap_only_normal_relay_after_wire_repair_20261011.json`.
  Rejectedcarrier preserved: seq111,UPDATE_DATA,**195carrierbytes**. This separates
  carrier rejection fromthermal/fan admission; cause stillunproven.
- Implemented **read-only nativeQ2** CARRIER_FAULT schema1,count,firstHexChars,
  DecodeFailure ordinal: none0,length1,hex2,envelope3,crc4,fields5,zeroSeq6,verb7.
  RecordsONLYmetadata beforeanyUARTforwarding, firstreasonimmutable withinlease,
  counterssaturate, resetsatnewB1/B2. NoCRC/auth/guard bypass, noautomaticreplay.
  Q1existingADCsnapshot remainsincluded. CLI `--carrier-diagnostics` requirescold+
  guardproof andQ2beforeimageentry, capturesfaultonfailure. Don'tuseflaguntilnew
  appverifiedinstalled; current5ac3doesnotprovideQ1/Q2.15hosttransporttests pass.
- Candidateguided**115344bytes/RAM11332/7536appheadroom**, hash
  **d07ea11ba8d65192a39fba2f78268f84290d12390612741eeddab621d05119da**. Frozen0400
  `artifacts/motion_carrier_adc_diagnostic_d07ea11ba8d6.bin`; bothMCUbuildspass,
  strictapp-base/no-loader/options-writer auditpass. Phase
  `20261011T215734Z-carrier-refusal-evidence` completed9native/8bridge/3relay/parser.
- **APP-ONLY DIAGNOSTIC INSTALL RUNNING**, timeout0 shell
  `sh_12cfb17fb001tpjUeG0WrzknLn`, directory
  `artifacts/motion_carrier_adc_diagnostic_deploy_20261011/`. User chose relayrepair/
  SWDavailable/repairedwire; purposeisdistinguishtargetcarrier corruption, not
  fanlatch clearing. Toolsbackup/exactUID/boot/options/preserveboundary/readback.
  DoNOTaccessUSB/SWD/reset/poll whileinstallruns. Waitcompletion. IfUSBREADtimeout
  aftercommit, no reupload/autorun: qualifiedindependenttwofullSWDreadsproveapp/
  e74/options/UID, thenseparatefreshHELLO/RUN onlyafterproof (samepriorworkflow).
  Noheating/motion/PID tests. ESP remains1e494 pendingfrozendisplay install.
- AfterverifiedappRUN: nativeM115/M503/M105/Q0/Q1/Q2 proveactualsupport/unchanged
  settings. Capturecoldraw observations (toolcapture_thermal_samples; read-only,
  no extraADCconversion) andbaselineQ2. Thenuser mayneedre-enterESP UART because
  abort/B0closesarm. Obtainfreshlocalentry, useNORMAL B1ifguard0, require
  --carrier-diagnostics onnextboundedtransfer/probe. Ifguardfanreturns don't
  automaticallyB2/clear/reset; scopedexceptions needactualcurrentauthorization.

Read `docs/PHYSICAL_AP_RECOVERY.md` first for latest auth/credential/hardware facts.
User explicitly rejects enterprise-style recovery authentication: **only printer
Wi-Fi authentication on physically armed AP**. Implemented source0.2.15-ap removes
separate OTA login/HMAC requirement from AP recovery, forcesAP-only/physicalentry,
retains unkeyedSHA/imageCRC/layout/readback/safety/timeout/exclusive/explicitreboot.
NormalLANweb auth and signedUART compatibility remain unchanged. No provenance
claim for unkeyedSHA. Source9sanitizer+8bridge+3relay/parser+20updater tests pass,
1rotationtestpasses. FirstAPonlybinary488624/RAM66384/b7d3f561b5318c1d5377b157f2dcbe8c7a86bcbddd1075bbb09221585562cd7c
audited, NOTinstalled. Runtime wording then corrected from SIGNEDOTA to RECOVERYAP.
Finalcrossbuild shell `sh_12cd62bea0018Msf9MKVIrt3rY`, phasewordingfinal shell
`sh_12cd62bdd001ktGQwV4tzXNv9Z`, stillpendingnotifications. Needfinalaudit/freeze.

**No hardware command/transfer active.** InstalledESP stilloutlined1e494; installed
MCUstill5ac3/e74boot/options. Both2ms/5ms pageUARTattempts signed-aborted, notcommitted.
User has **printerUSBdisconnected** forWiFitest, **SWDstillmainboardconnected**.
DoNOTprobeUSBport or use unqualifiedliveSWD/reset/halt toforceprogress.

UserphonejoinedprinterAP usingcorrectlowercase code andDHCP192.168.4.100. Legacy
maintenancefontuppercasingwasrealbug; fixedactualfontColumn raster/driver test.
Userpastedlegacysecret: donotrepeat, keepprivate andtreatasexposed. Pendingsecrets
rotated withshort12char APcode; currentrootprivateJSON now `ap_recovery_wifi_only=true`.
**FIRST upgrade of CURRENT1e494 MUST USE archived installed credentials** at
artifacts/installed_1e494_maintenance_credentials_20261011/installed_credentials.private.json
(0400), notpendingrootJSON. Oldwireprotocolhandledautomaticallyfortheone-time
transition; newAP requiresno signingsecret/OTApassword. Signingkey unchangedforUART.

UseraddedRalinkUSBadapter **wlan1 /rt2800usb**; keepmain **wlan0 /iwlwifi** connection
untouched. Helperqualify_ota_ap now --wifi-interface wlan1 andacceptsdisconnected
testadapter. Currentfreshcompletedscansseeother2.4networks (Intel4/Ralink7), noprinter
AP; directedSSIDscanRalinkalsono match. Channel1allowed. Reports
ap_adapter_completed_scan_20261011.json /ap_ralink_directed_scan_20261011.json;
directedcallbackhadlibnmfinishmethoderror butnewLastScan timestampconfirmedcompletion.
Ralink3inchesfromdisplaystillcan'tenumerate; otherCachyOSlaptopBCM43228sometimessees
butauthfails; phonejoins. Linux/ESPinteropplausibleNOTprovenkernelbug. Intelkernel
logs show unanswered802.11auth/assoc beforeWPAkeyhandshake. NoTXpower/regulatory/
kernelreload changes. Pendinghelpertemporaryprofileforcesbg/channel1/powersaveoff/
PMFoff(WPA2stillrequired), notyettried successfully. NoOTAinvitation/databytes sent.

Ethernetuserauthorizedrestore succeeded **b13b5a0b-f458-49d9-8498-a2b181d6010f**, DHCP
192.168.1.180/24 gateway/DNS192.168.1.1 preferreddefault100. PreserveUSERwiredprofile.
OriginalWiFiUUID12875dbd-01d9-413d-b3d9-846a108373a6 restored; allourtemporaryprofiles/
secretfilesremoved. Older notesaboutOTAtrialrunning orpermissionabsent arestale.

Nextphysicalroute: useknown-working phoneclient forone-timelegacy-compatibleimage
upgrade ifitcanrunuploader, orrepairdiagnoseUSBrelaywithqualifiedboot-heldSWD/native
USB (needuserreconnectUSB/localentry, noautomaticreset). Do notkeepblindlyretrying
Linuxassociation or claimallkernelstacksbroken. UIpage/splash/IP/OTAphysicalacceptance,
passwordShowHide/CWdirection andADCcause remainpending; Q1candidate309da SOURCEONLY.

### Newest continuation (supersedes candidate status in older entries)

**LATEST 2026-10-11 OTA qualification / host network:**

- Final tested display candidate is **c85f175b0c0e752e1fe625266834c252ba3b1238ae65ab5d550bb7aa9ec26941**,
  488096 bytes / RAM66276, 3424 bytes below unchanged480KiB cap. Frozen0400
  `artifacts/display_pages_c85f175b0c0e.private.bin`. Both builds/audits + phase
  `20261011T192940Z-pages-network-throttled-final` pass. Still NOT committed.
- Fresh user-rearmed5ms B2 transfer failed RELAY_PACKET after56736 bytes; signed
  abort acknowledged, no commit/reboot, no automatic retry. Report
  `artifacts/display_pages_5ms_fault_service_transfer_20261011.json`. Invalid hotend
  count49→50 during attempt, original raw64227/4.416C/ms1114138 still immutable,
  fanbit8192only; targets/output0. InstalledESP remains1e494; motion remains5ac3.
- User now **explicitly OTAarmed/allow-host-Wi-Fi-switch**, heaters off/SDremoved/
  noactuators. OTA/privateAP authentication password and update key confirmed
  byte-present in frozen INSTALLED1e494 image (no secret output). APscan identifies
  `MPSMV2-maintenance`, BSSID **5E:CF:7F:FD:30:6A**, channel1/2412MHz.
- Setup attempts: keyfile `nmcli connection load` access denied (no switch), then
  libnm RAM-only profile firstcouldnotfindAP; later APvisible butactivation
  requestedsecret again. All attempts **ota_attempted=false/noinvitation/data**;
  originalWiFi restored and our RAMprofiles/privatekeyfile removed. Reports
  `artifacts/pages_ota_trial_20261011/`, `pages_ota_ram_profile_trial_20261011/`,
  `pages_ota_identified_ap_trial_20261011/`.
- New reusable `tools/qualify_ota_ap.py` createsuser-owned RAM-only libnm profile
  with NOT_SAVEDsecret flag, private0600 `nmcli passwd-file` (never passwordargv),
  pinsidentifiedBSSID, requiresEthernetconnected, signs frozenhashvalidatedimage,
  recordsresult, restoresoriginalWiFi/deletesONLYourUUID/secretfile. SystemPython
  has gi/NM; projectvenvdoesnotnecessarily. It requiresoperator +localentry +idle
  +allow-host-wifi-switch +execute. NoMCUcommands/thermaloverride/reboot. Existing
  `ota_update.execute` retries ONLY pre-auth timed-out invitation, neverimagebytes.
- Initialhelper refused whenEthernetbecamedisconnected (no networkchange/OTA):
  `pages_ota_secret_agent_trial_20261011/report.json`. User saidsavednetworkscleared,
  **explicitly authorized fixing/reconnecting Ethernet**. CarrierwasON,no wired
  profile. `nmcli --wait45 deviceconnect enp0s31f6` creatednormalDHCPprofile UUID
  **b13b5a0b-f458-49d9-8498-a2b181d6010f**, now192.168.1.180/24 gateway/DNS192.168.1.1,
  preferreddefaultmetric100. Preserve this USER-AUTHORIZED wiredprofile, notour
  disposableOTAprofile. OriginalWiFiUUID12875dbd-01d9-413d-b3d9-846a108373a6 remains
  active beforetrial; itsdefaultmetric600, address192.168.1.15.
- **ONE signed OTA trial RUNNING**, timeout0 shell `sh_12c8989eb001bprclu8l2FTXC7`,
  directory `artifacts/pages_ota_after_ethernet_restore_20261011/`. Pins APabove,
  host192.168.4.1, localaddresslearnedDHCP, TCP3232, preservesEthernet. Do NOT
  changeinterfaces/accessprinter/rebuildfrozenimage whileit runs. Waitnotification,
  readreport for ota_attempted/committed/restore/profilecleanup; noautomaticretry
  orreboot. Successneedsuserclickexplicitreboot andphysicalpage/splash/IP acceptance.
- /tmp/opencodefull. OTAtool nowrespectsTMPDIR (workspace.build-tmp), and updater
  tests respectsameinsteadhardcoded/tmp. 20update tests PASS aftertmpfix (earlier
  failurewaslinkerENOSPC, notupdaterregression);14relaytransporttests pass.
- **Q1 diagnostic SOURCE ONLY:** native M995Q1 returns THERMAL_SAMPLE1,ms,rawHot,
  rawBed,processedHot,processedBed,targetHot,targetBed,bits,oversamples,ISRHz. Takes
  atomicexistingresults snapshot; NOnewADCread/conversion/calibration/control or
  faultclear. Raw/Celsius mayrepresentdifferentADC batches, explicitlydocumented.
  `tools/capture_thermal_samples.py` finitecold Q0/Q1/M105 readcapture permitsonly
  fanlatchforOBSERVATION (nevercontrol), stopsotherguards/targets/outputs;4parser
  tests pass.8sanitizer/8bridge/3relay/parser pass phase
  `20261011T193637Z-existing-adc-readonly-diagnostic-r2`. BothMCUbuilds pass;
  Q1 guided115104bytes /RAM11328 /7776headroom, auditedhash
  **309da886be163314ffc4b85f7e08f2dccd429bc5c96e80a74d9497ef4b0fbad3**.
  Notinstalled/notfrozen. Do notcallQ1oncurrent5ac3 andclaimavailability. NoADC
  acquisition/protection changes; cause unknown. Do notdeployMCU duringOTA trial.

- Page/splash/fixed-temperature/network diagnosis source is now implemented in
  `0.2.13-pages`; details and honest host counts are in
  `docs/PAGE_RENDERING_AND_NETWORK.md`. Main→Prepare windows 2716→681 (75% fewer),
  but pixel strobes 18330→77289 due ordered erasure/merging. No target speed claim.
- Eight sanitizer suites plus bridge/relay/parser tests passed phase
  `20261011T175448Z-page-network-final-r2`. Initial frozen dae09883 image 488064
  bytes was not committed: newly authorized B2/2ms session failed RELAY_PACKET
  after816bytes; signed abort acknowledged and guard/fault retained. Report
  `artifacts/display_pages_fault_service_transfer_20261011.json`.
- Offline actual target decoder accepts all10168 DATA carriers. No cause proof;
  no automatic transaction replay/reset. User **UARTmaintenanceactiveagainwhenready**
  authorizes a freshly locally armed continuation; next attempt uses standard5ms
  (not2ms). Do not extend15minute absoluteB2lease or actuate during transfer.
- Source now additionally caches heap/MAC diagnostics once/sec and formats MAC
  without `String` allocation. Current FINAL crossbuild passed: staticRAM66276,
  linkedflash483947; binary audit/hash/freeze pending phase completion. Background
  phase `pages-network-throttled-final` shell `sh_12c713b1a001AIuEzWdsw3dYgk`.
  Final crossbuild shell `sh_12c713b1f001eWtOn4O58ZK61u` completed. Wait for phase,
  audit/freeze to NEW private artifact, then one 5ms signed B2 transfer/report.
  Preserve dae09883 frozen artifact and failed report; do not overwrite them.
- Hardware still outline1e494 + motion5ac3 + e74/options unchanged. Diagnostic
  capture `temperature_instability_guard_20261011.json` shows first4.416C/raw64227/
  ms1114138, invalidcount22; failedtransfercount31, latch8192, targets/output0.
  No new ADC image or sampling/protection changes. UI doesnot smooth/hide negatives.
- OTA host Wi-Fi permission question was interrupted; **no permission granted**
  to switch wlan0, no network profile created, no OTA attempted. User chose UART.
  Current OTA privateAP path remains future physically unqualified priority.

- ONEauthorizedB2session completed fullsigned489856byte outlineimage1e494 commit,
  `artifacts/display_outline_fault_service_transfer_20261011.json`. Userclickedreboot.
  **Selection muchbetter** physically. Menu-switch transitions stillmishmashoftwo
  pages forupto3s. CurrentHW: outlinedESP0.2.12/1e494 + service-supportMCU5ac3 + e74
  loader/optionsunchanged. No transfertoolrunning, no heater/motor commands issued.
  ServiceexceptionwasONEsession, consumed; don't silentlyreuseB2fornewupdates.
- Usernewsteering: heavilyoptimizechangedregions; fixedoption slots evenwith<3
  entries; fixedXXX/XXX temperaturecolumns to avoidshiftingdigits/slash; faster
  page switching/refresh; earlysplash instead7–10sblack; **fix/qualify Wi-FiOTA**
  sofutureupdatesnot9minUART; connectionIPnotvisible andwebapparentlynotoperational.
  MustdiagnoseactualWiFi/DHCP/listener/memory, notclaimwebready fromhosttests.
- User says thermistorreadings rapidly/unrealisticallychanging, unplug/replug
  thermistors stabilized16C only5s; asksifADCtooquick ordebugbreakpoints. Treat as
  realunresolvedsensor/ADC issue, notjustUI smoothing. Keep protections. Debugger
  staysattached/chassisopen/on-side; userbelievesmotorareas safe but display/network
  work hasNOactuatorpermission duringupdates; sensorstablequalificationnotproven.
- No activeOpenOCD/GDBbreakpointssetinthissession; allboot-heldhaltreadsresumed,
  gdb/tcl/telnetports disabled. FailedrunningSWDread hadnohalt/reset/writehooks.
  **Pins:** actualMALYANM200 thermistorsPA0/PA1; SWDPA13/PA14 distinct. Original
  Timer overrides STEP1/TEMP3; don'tconfuse genericF0defaults16/17 withactualboard.
- **ADCsourcefinding:** Marlin HAL/STM32/HAL.h adc_start calls blockinganalogRead
  fromtemperatureISR (~1kHz). PinnedSTM32core1.9 analog.cpp adc_read_value REINITIALIZES
  ADC/configureschannel/calibrates/starts/polls/deinitializeseachread, acquisition
  default13.5cycles onF0. Thisis a diagnosticlead, notproof. Consideropt-in stable
  acquisitionlonger239.5cycles/one-timecalibration/sequentialnonblocking ADCdriver,
  capturecurrentrawpairs+conversionerrors BEFOREalteringdisplay filtering, and
  don'tweakenmin/max/fanfault. Preserveactualthermal/ISRtiming audits andqualifycold.
  Files under ~/.platformio/packages/framework-arduinoststm32/libraries/SrcWrapper/
  src/stm32/analog.cpp; **don'tedit externalpackage in-place**, useworkspacebuildflag/
  port. g_current_pin MSP paths andHALADCtimeouts deserve audit.
- **Just-made SOURCE changes notcrossbuilt/deployed**:
  1.app/approved_scene.cpp glyph reads onceper4sourcepixels thenstretches (rather
    thanre-readingflash peroutputpixel);4coveragecolors only; earlyyboundskip.
  2.Textmenubody drawsfixedcard slots evenempty; headerplainText nowblank; Footer
    renderssecondline evenfirstempty (wasdroppingWiFiconnect/failuremessage).
  3.app/approved_ui.cpp temperatureformat `%03d/%03d` preservingnegativeactual
    readings, fixed20px glyphcells forentiretemperaturefield (nohiddenclamping/
    smoothing). Slash/staticcharactersfixed; hot/bed/filament order unchanged.
  4.Networkfooter shows `IP <actualDHCPaddr>` whenavailable; else actualconnection
    message +NoDHCPaddressyet, notblankleadingline.
- Realphase `20261011T173905Z-fixed-slots-temperature` passed8native/8bridge/3relay+
  parser afterthosechanges. **No currentcrossbuild/hash** aftersourcechanges;
  sourceFWrevisionstill0.2.12-outline, mustbumpnextlogicalversionbeforedeploy.
- Remainingnext withinusersteering: orderederase-old-page/draw-new-page transitions
  withoutRGBframebuffer; earlysplash beforeblockingWiFi/profile work; measuredheap/
  WiFistatus/IP/MAC/web listenerreason onlocalreview; runtimeOTA usescompiletime
  WIFI_SSID(empty=>privateAP192.168.4.1), notRAMwizardcredentials, needsrealAP/LAN
  association andsignedOTA qualification. Don't exposeprivateOTA/web credentials.
  Currentremote onlystartswithfreeheap≥12000, stops<8000; staticRAM~66020leaves~15900
  beforestack/SDK, so measureheap ratherthanblindloweringguards. SourceMemorybudget
  remainingonly1664imagebytes under480KiBrepeatablecap; optimizeassets/code first.
  Headingfont currentlyall95ASCII44px2-bit; reducingUNUSEDheadingpunctuation could
  freeflash whilekeepingbody/keyboardASCII and '?'fallback, no framebuffer.
- WiFiIP/OTA files app/esp_network.hpp, network.hpp, esp_remote.hpp, update_manager.cpp,
  tools/ota_update.py. CoreconnectionneedsrealWL_CONNECTED+SSID+nonzeroIP; uiWifiReview
  currentlygenericReadybadge meansusercouldmisreadfailedconnection. Needdiagnostics.
  espUpdate.beginOta privateAP ifcompiletimeSSIDempty; ArduinoOTA.begin(false)
  intentionallynoMDNS, port8266, authenticated+signedimage, explicitrebootrequired.
  AlreadyqualifiedsignedUARTpath mustremain fallback, notremovefirmwareauth gates.
- Host readonlynmcli device status: **wlan0wifi connected +enp0s31f6ethernetconnected**.
  ForAPqualification askbeforetemporarilyreplacingwlan0connection; keepEthernet,
  useephemeralprivateprofile/restoreoriginal, avoidpassword argv/tooloutput. Don't
  scanarbitraryLAN targets; OTAneeds explicitdeviceIPv4 andoperator localentry.
  `/tmp`stillfull; useworkspace.build-tmp (shortsafe cachealias existsforbrowser).
- Usephasecompletionto continueallremaining queue; no fullcompletion claim. Fileowner
  unfinishedarchive remainspreserved/paused, updateractivation/Unicode/physical
  controls remainbacklog. Needrealdevicefeedback onpage/IP/OTA/splash, nothostonly.

### Newest physical feedback / outline update now transferring

### SUPERSEDING: outline entry refused, trigger captured, scoped service authorized

**Newest:** scopedservice finalphase20261011T163601Z-display-only-fault-service

**LATEST LIVE STATUS:** service-support motion5ac3 installedapp-only. AllDATA/
commitACKs, postcommitUSBREADtimeout stoppedwithoutRUN/re-upload. Independenttwo
fullSWDreads prove exactcandidate, unchangede74boot/options/UID; separateHELLO/RUN
succeededwithoutreset. Fullflash28154b8472b8e2cb79fe22555d4fd25aedb0ec3ae8ec5e54050fd4f2f7b5a001.
M115new13:34:44build/M503unchangedE411/E25/PIDs/M105coldtargets/output0/Q0mask0 pass,
evidence motion_display_fault_service_deploy_20261011/ andpost_boot/guard_before_session
reports. Servicelease wasNOTtest-opened: userauthorizedone actualsession only.

Userconfirmed **UARTactive/proceedonce**. ONE signedB2 outline-transfer RUNNING
timeout0 shell `sh_12bd9cc650016IVdqojpd0eFrA`, report
artifacts/display_outline_fault_service_transfer_20261011.json. Usesfrozenprivate
outline1e494, --cold-preflight --guard-diagnostics --fault-service,2msqualifiedcarriers.
Allnonfan/temperature/queue/owner/target/job/motion guardsretained; MCUmodeRAM-only/
15min andfan/thermalprotections unchanged. DoNOTaccessprinterport/poll whilerunning.
Oncompletionverifybytes/hash/commit+fault_service_granted; failureisnotauthorization
foranotherB2session/retry. Onsuccessaskclickonceforexplicitdisplayreboot, verify
selectionresponse/old-before-new/CW/password withNOactuation. AftertoolB0/expiry mode
disabled, normalB1 stillblocksfanlatch. UnderlyingADC/sensorissue remainsunresolved.
completed8native/8bridge/3relay+parser;14hosttransporttests pass. Frozenapp-only
114792byte candidate5ac3bf5f666a91aab834fe78b5a53accb1298e9f537e0b3dfcbfd4fa396567bb
in artifacts/motion_display_fault_service_5ac3bf5f666a.bin. Appinstallation RUNNING
timeout0 shell `sh_12bd50927001rKFIRkxzvtT1Qi`, directory
artifacts/motion_display_fault_service_deploy_20261011/. Noportaccess/pollinguntil
completion. It preservesloader/options viafreshbackup/exactUID/readback/SWD; on
USBreadbackfailure doNOTre-upload/automaticallyRUN, useindependentSWDfullproof then
separatefreshHELLO/RUN aspreviousqualifiedrecovery. No actuator/thermalprotection
changes; B2RAMmode defaultsfalse, onlyexception isfan-bit transportadmission.

AfterverifiedappRUN, readnativeM115/M503/M105/Q0 (doNOTprobeB2justtoshowitworks;
userauthorizedone actualsession). Askuserre-enterlocalUART ifneeded (M995B0/error
cleanup maycloseESP localarm). Then execute ONE signedfrozenoutline transfer with
`motion_relay_update.py artifacts/display_outline_1e494236bf00.private.bin ...
--cold-preflight --guard-diagnostics --fault-service --carrier-gap-ms2 --carrier-proof
artifacts/closed_relay_2ms_pacing_20261011.json --execute --report NEW`, timeout0.
Hostacceptsonlymask0/8192; recordsactualfault, nativeACKmustRELAY_ON_FAULT_SERVICE;
allotherguards/finite0..35 actualreadings enforced, fanfull/thermalchecks preserved.
Noautomaticretry/reboot. Readcommitreport, requestclickonce, physicallycheckoutline
latency/old-first order/CW/password whilecold. Heating/motion/PIDqualification not
authorizedbythisspecificexception, despiteuserstatingaxisworkareas safeon-side.

- Outlineattempt display_outline_transfer_20261011.json refusedbeforeB1/ESPHELLO/
  BEGIN/bytes. Q0captured **FanFault8192, causeinvalid_hotend_sample, raw64239,
  firstC4.078, ms2326458, count1**; currentM10520.83/11.00, targets/output0. Thermal
  minimum5°C explainslatch; underlyingelectrical/sensor/airflow causeunproved.
- Userroom~18°C, chassisdisassembled/on-side/debuggerattached, cannotreassemble;
  userasksbypass. Assistantclarified NOthermal/min/runaway/fan protection changes,
  noactuatorsduringupdate. User **explicitly authorizes ONE display-onlyfault-service
  session**, ignoringonlylatchedfanbitfortransport andretainingallotherguards.
  Thisisscopedexception, not permissiontoforcefanoff orheatunstable sensor.
- Implemented guided-onlynative M995B2 RAM15minabsolutelease, noautorenew/persist.
  Maskignoresonly8192; alltargets/jobs/motion/owners/stopped/killed/queuechecks stay.
  BothactualT finite0..35required. B1unchanged. Fanlatch/firstrecord/fulloutputnot
  cleared. ActualnativeACK RELAY_ON_FAULT_SERVICE; signedESP/localentry unchanged.
  Host explicit --fault-service additionallyrequirescoldpreflight+Q0diagnostics.
- Actualrelay/parser tests +14hosttransport tests pass. Sourcecrossbuild guided
 114792/RAM11328/8088headroom/hash5ac3bf5f666a91aab834fe78b5a53accb1298e9f537e0b3dfcbfd4fa396567bb
  validated; ordinary122? buildpassedbutfinalaudit notyetrecorded. **Notinstalledyet.**
  Finalphasebackgroundshell `sh_12bd23f8e001Uy1T0su8T8VtjH`, name
  display-only-fault-service; waitforcompletionbeforefreezing/deployingapp-only
  candidate. docs/DISPLAY_FAULT_SERVICE.md hasexactscope/tests andneededclaims.
- Currenthardware still diagnostic28ca + e306display (usercloser/responsivebut
  selectionlag). Frozenoutline1e494 remainsprivate/notinstalled. Nooutlinetransfer
  running; noheater/motion commands since userauthorizednormalfan0check.

- e306display correction **signedcommitted488400bytes and userrebooted**. User says
  layoutmuchcloser andmoreresponsive, butselecteditem redrawstillbad. Thisispartial
  physicalacceptance, notfullparity/performanceapproval. CW/passwordchecks not yet
  explicitlyreportedpassed. Report displayfix_transfer_r3_20261011.json iscomplete.
- User explicitlyrequested2pxoutline insteadfilledhighlight, and **old selection
  resetbefore drawingnew**. Source MPSM-UI1-0.2.12-outline nowdoes both. Text/icon
  font/color identicalselected/unselected; oldoutlinecompleteclear prioritized.
  Focus-onlymenu path skipsglyph/card rasterization, sends2pxborder spans only.
  Confirmationselection getsorderedold-clear/new-draw acrosssemanticbands aswell.
  Partialoutlinewrite recovery tested. Same2RGB565scanlines/no framebuffer.
- ActualHOSTnative raster+realdriver navigation: **6832changedpixels/268colorshifts**,
  old-before-new=true,160scanlinecalls; noframe draw orfont reraster onfocus-only path.
  Evidence artifacts/native_outline_selection_20261011/host_driver_counts.txt and
  main.png etal. Host counts areNOT physical selectionlatency. Bothdirection menu/
  confirmationordering exactpixel tests pass with8sanitizer suites,8bridgevariants,
 3relayvariants/parser phase20261011T160528Z-outline-ordering-final.
- Crossbuild/strict480KiB/fontflash/IRAM/preservation audits pass. Finaloutline
 489856bytes / RAM66020of81920 / **1664bytesrepeatableimageheadroom**, SHA256
 1e494236bf00975f08cb9bee66168b6c823c280049269e9f43f7ef102cb10d9b. Frozen0400 private
  artifacts/display_outline_1e494236bf00.private.bin. Do not rebuild/change that
  frozenartifact duringtransfer; upcoming features need genuinebudget savings.
- User explicitlyconfirmedUARTready/install; **signed outline transfer RUNNING**,
  timeout0 shell `sh_12bbe6aaa0012NHVTwOacQJeXM`, report
  artifacts/display_outline_transfer_20261011.json. Coldpreflight/Q0diagnostics/
  unchangedcontinuousguard andproved2mscarrierpacing; noheating/motiontests. No
  otherprinterportaccess/polling untilcompletion. Readfinalreport, thenaskuser
  clickonceforexplicitdisplayreboot andverifyhighlightlatency/no-double-selection,
  CWdirection/passwordShowHide. Thermalraretriggerstillunknown (donotweakenlatch).
- Motion diagnostic28ca/e74boot unchanged, SDphysicallyremoved. Heating/homing/E0/
  motionqualificationremain pending/blocked. Backlogsourcefile-ownerpause persists.

### Live blocker update — transfer is NOT running

### Diagnostic candidate installed; cold first-trigger capture running

**Newest:** both finite300s idle and localUART-entry captures completed, each295
Q0/M105samples, allmask0/firstfaultnull/invalidcount0/heaterscold/off. User confirmed
fanstopped and stayedstopped through8shold/release/UARTconfirmation. Triggerunresolved,
not a rare-fault fix. Summary motion_first_fault_two_observation_summary_20261011.json.
User **explicitly authorized proceeding with displaycorrection underunchanged
continuousguard**, while keepingheating/movementqualification blocked. This isnot
apost-reset race: therewasnoresetduringthetwo five-minuteobservations/localentry.

Signed frozen e306display488400byte TRANSFER NOW RUNNING, timeout0 shell
`sh_12b8cb59e001dZBzvh42K3Rvbp`, report
`artifacts/displayfix_transfer_r3_20261011.json`. New--guard-diagnostics requires
realnativeQ0mask0 beforeB1 and capturesimmutablefirstfault onfailure; coldpreflight
andguardremainmandatory, noreset/clear/override. Explicit2mscarrierproof retained.
13relaytransporthosttests pass. No otherprinterportaccess/pollingwhiletransferruns.
Atcompletioninspectcommit/bytes/hash; onfailureinspectguard_after_failure (no
automaticretry). Onverifiedcommit ask user to **clickwheeloncetoreboot**, then
physicallyconfirmmainmenu/CW direction/latency/passwordShowHide (noheat/motion).
Rarethermalfault firsttrigger stillpending evenifdisplayacceptancepasses.

- Extendedphase `20261011T145253Z-first-fault-diagnostics-final` passed8native
  sanitizer suites,8actualbridgevariants,3actualrelayvariants andparseroffset.
  Audited guided diagnostic114496/RAM11328/hash28ca4e6fb3599e4f565522c66a56eca4f07e7f0dc7372d44c3b127395be466d1
  frozen in artifacts/motion_first_fault_28ca4e6fb359.bin, installedapp-onlyunder
  earlieruser flashing/disposable firmware authorization, SDstillphysicallyremoved.
- `artifacts/motion_first_fault_deploy_20261011/report.json` hasallDATA/commitACKs,
  but postcommitUSBREAD timeout stoppedwithoutRUN/re-upload. Separate
  `swd_identification_after_usb_timeout/` proves twofullmatchingreads, exactcandidate,
  unchangedloader/options/UID. Fullflashhash5df00428793b736862471755efc8225eebbcc28f5cd0144cd4de478a8f96c044.
  Separate exactUIDHELLO/RUN succeeded **without extrareset**; noimage replay.
  `separate_run_after_swd_proof.json` + `motion_first_fault_post_boot_20261011.json`
  prove newOct11build11:51:06, unchangedE411/E25/PIDs, heaterscold/targets/output0.
- Actualdevice now diagnosticapp28ca, NOTolderstage10app3747. Retainedoldpinned
  preserved_guard_flags.py cannotinterpret newRAM; use nativeM995Q0 instead.
- Finite **read-only** 300s/1s nativeQ0/M105collector RUNNING, shell
  `sh_12b7c900c00118LyHmIq4BkXkM`, output
  `artifacts/motion_first_fault_cold_observation_20261011.json`. Stops/persistsfirst
  guard fault; noreset, clear, relayentry, fan/heat/movement orflash request. Wait
  completionevent, no otherportaccess/polling. Tools/capture_guard_status.py parses
  strictschema/masks/firstrecord andprivatelypersistsall samples.3parserunittests pass.
- Next inspect actual firstcause/raw/celsius/time/invalidcount fromQ0. **Do not**
  clear/relaxlatch or race displayuploadbeforetheconditionreturns. Displayfixe306
  remainsfrozen/notinstalled, userinterfaceacceptance stillfailed/pending. No heater,
  homing/E0/motionqualification until cooling/sensor issue is understood.

**Latest:** preservedflaginspection completed, exactboot/app/options unchanged,
UIDverified, residualfan_fault_latched=1. Otherkill/homing/op/runtimeleases/planner/
babystep/job flags0; unchangedRUNacknowledged. **fan_applied_pwm address0x200000c0
is insidebootBSS, so its0is not preserved appPWM evidence**. Nativepostreturncold/
off/SDidle report displayfix_after_preserved_guard_return_20261011.json. No further
displaytransfer attempted; fanlatch identifiedbutfirsttrigger stillunknown.

Diagnostic SOURCE nowimplemented, notinstalled: common/thermal_fault.hpp firstcause/
time/heater/raw/celsius +saturatedinvalidcount (20RAMbytes), neverclear/rewritefirst
record or weakenfan/thermalprotections. Actualthermalinvalid/_temp_error/kill paths
recordreason. Guided nativeUSBM995Q0 returnsGUARD schema/mask/firstrecord/count,
native-source-only and noESPforward/relayentry. Uses samebase admissionmask; old
queuequiescence logic retained. OrdinaryQ0UNSUPPORTED, FEATURESstill63/3; noSAFETY
display/webcontract negotiated yet. Existingwholeworkflowmutation gates retained.

Cross-build/audits pass guided114496bytes/RAM11328/8384headroom/hash
28ca4e6fb3599e4f565522c66a56eca4f07e7f0dc7372d44c3b127395be466d1; ordinary122224/
RAM10988/656headroom/hash8ee111f52dc8d6382bc0c771d5874bc61dee3aa298a469bc7de8510638dc56ab.
Eightactualbridge +3actualrelay +parseroffset +firstfaulttests pass. Firstphase
20261011T145036Z-first-fault-diagnostics completed; FINALextendedphase checker
nowalsoincludesrelay/parser and8nativeC++suites, backgroundshell
`sh_12b73d1570016GBjdANOkhP3rH`, phase first-fault-diagnostics-final. Waitforcompletion
beforefreezing/app-only diagnosticinstall. No appuploaded yet. NewSWDsymbol layouts
mean preserved_guard_flags.py remains pinnedtooldstage10; don't interpret newRAM
usingoldaddresses or itsoldcandidate check. Firstcompilewarning(enumcast) wasfixed.
Next: installonlyauditeddiagnosticcandidateunderexistingauthorizedappslot protocol,
freshbackups/exactUID/completeverification, coldQ0/M105monitoring; neverclearLatch
orrace displayupload inashortpostresetwindow beforetheproblemreturns.

- Both displayfix_transfer[_r2]_20261011.json refusedRELAY_UNSAFE with0imagebytes,
  noESPHELLO/BEGIN; no correction flashed. Originalstage10 UI remains rejected.
- Livecold/off/SDidle/drain checks pass. User reports hotendfan fullspeed/no warning.
  Read-onlyRUNNING SWD stillfailedDPIDR withallwritehooksdisabled; noreset/halt/write.
- User physicallyremovedSD andauthorized onecoldM997→UIDHELLO→RUN diagnosticrestart;
  no programming.13samplesover60s stayedcold/off, guardedrelaygrantedthenclosed.
  **M995B0 sends best-effort empty UPDATE_ABORT; ESP localarm mayclose evenwithout
  image traffic.** Do not describediagnosticclosure as literallynoESPpacket.
- Hotendfan stillfull peruser. Separateuser-authorized ordinaryM106P0S0acknowledged,
  but nofanslowing. Thermal/failsafeoverride retained. LaterM995B1againRELAY_UNSAFE.
  Consistentwith recurringlatch, exactcauseunproved. Noheaters ormotion requested.
- Userauthorized anotherSD-removedcold warmreset/HELLO-held **preservedflag inspection**.
  Backgroundshell `sh_12b658853001fPADGG5ERYqyzk` runs tools/preserved_guard_flags.py,
  output `artifacts/displayfix_preserved_guard_flags_20261011/`. Waitforcompletion,
  noportaccess/polling. It proves exactboot/app bytes/options viafreshSWD reads,
  thenreads residualguardRAM (loaderBSS ends0x470, fieldsabove0x500), returnsunchangedapp.
  Noflash/option/APPflagwrites, qualifieddebugclock/watchdoghaltfreezeonly.
- Nextinspect preservedflags/result, verify returnnativecoldreadings, diagnose
  trueunsafe predicate; do NOTforceupdate orclearflagstofinish. SAFETY_DIAGNOSTICS.md
  contains observations/followup proposals, **not negotiatednewdiagnosticcode**.

- Stage10 display cb32 image **fully signed/transferred/committed**, report
  `artifacts/display_stage10_transfer_r2_20261011.json`. User clicked reboot and
  reported menu loading but **design wrong, encoder backwards, updates abysmally
  slow**. This is a failed physical UI acceptance, not qualified deployment.
- User additionally requested usable password visibility during wheel entry.
  Source now adds Show/Hide Password in both launcher and scoped2s tools. Hidden
  by default, view-local, hides on exit/Done/Cancel and new entry; no web/log export.
  Real frontend/network tests verify reveal/hide without sending printer commands.
- Paused file-owner expansion. Unfinished source preserved in
  `artifacts/file_owner_unfinished_paused_for_display_fix_20261011.zip`;
  only those newly made edits were removed from live source. Features remain63,
  no actual FileOwner negotiation/lease/upload/delete implemented or deployed.
- Source correction **MPSM-UI1-0.2.11-displayfix** replaces5x7 font/incorrect bands
  with bounded flash-resident DejaVu sans glyphs, approved rounded cards/coordinates,
  status badge/header, four-row menus (print remains3), large numeric controls,
  confirmation layout and Hotend→Bed→Filament single-line footer. Uses the same
  controller and command gates. Two RGB565 scanlines, no framebuffer/font heap.
- Correct physical encoder sign once at V2Profile.encoder_direction=-1; electrical
  quadrature decoder and ISR bounds remain unchanged. Cross-ISR no-call audit passed.
- Driver reuses retained HC164 color for consecutive same-color pixels, preserving
  every strobe. HSPI idle fast-path avoids micros per ordinary word, stuck timeout
  retained. Main loops paint≤32rows until4ms, then UART/input/yield. SPI stays10MHz.
  Realdriver HOST main frame7543shiftedcolors vs409920pixels (98.16% fewer shifts),
  **not measured device latency**. Physical speed/CW check still mandatory.
- Original4bit fullfont image exceeded repeatable480KiB guard and was NOT deployed.
  Guard retained. Final font2bit coverage, full44px bold, compact regular/small,
  numeric reuse. Font bitmap30588bytes in flash, license docs/NATIVE_FONT_LICENSE.md.
  Currentdisplay488400bytes / staticRAM65928/81920, **3120bytes image headroom** under
  491520 repeatablelimit. Future features need asset/code savings, not removing guard.
  Hash `e306204459eba13bf45c61adc1b38f3f948d80dbce469a981e66f93470ee4119`.
  Fullstrictaudit: `artifacts/display_validation_e306204459eb.json`.
- Seven sanitizer suites+8actualbridgevariants passed finalphase
  `artifacts/implementation-phases/20261011T060727Z-displayfix-final-font/report.json`.
  Driver/HSPI/bitbang sanitizer tests +11relaytests passed, report
  `artifacts/display_fix_driver_checks_20261011/report.json`. Earlier failed phases
  are preserved; text-layout assertions now check actual numeric value/unit/hint.
- ActualC++controller/raster/driver HOST screenshots, including real rotary
  password path with dummyexample123: `artifacts/native_display_correction_final_20261011/`.
  Older high-resolution/intermediatefont previews remain evidence only, not finalimage.
- Closed motion relay (M995B0 ACK) tested32 maximum341byte carriers at explicit
 32byte/2ms fragments: all parsed and refused RELAY_OFF, no ESP/write/heat/motion.
  Evidence `artifacts/closed_relay_2ms_pacing_20261011.json`. Transfer tool defaults
  remain5ms; below5ms requires exactport proof, no retries or automatic speed change.
- User explicitly confirmed **UART maintenance active** after interrupted question.
  FIRST correction attempt refused **RELAY_UNSAFE** with relay_granted=false,
  acknowledged_bytes0/noESPHELLO/BEGIN/commit. Preserve failure report
  `artifacts/displayfix_transfer_20261011.json`; no correction flashed.
  Freshread-only M115/M503/M105: heaters16.1/15.2C, targets/output0, unchanged
  motion/settings. SD/position/endstops M27/M114/M119: noSDprint, XYZ/E0, stopsopen.
  Evidence `displayfix_relay_unsafe_cold_inspection_20261011.json` and
  `displayfix_relay_unsafe_sd_motion_20261011.json`. Cause remains unproved.
  Tool now supports explicit --cold-preflight: M27/M105 coldproof before M400
  plannerdrain (neverrequestsmotion), rechecks M27/M105 then guardedrelay. Owner/
  fault refusal or hot/activeSD forbidsdrain/relay.12hostrelaytests pass.
  **ONE distinct fresh attempt RUNNING**, timeout0 shell
  `sh_12b455056001Vj3FjiOjkarXBk`, report
  `artifacts/displayfix_transfer_r2_20261011.json`. User's localUART confirmation
  retained; no newESPBEGIN infailedattempt, noautoresume/uploadreplay. Ifrefused
  again STOPand diagnose realflags/safety, noreset/force/safetybypass.
  Frozen0400 private image
  `artifacts/displayfix_e306204459eb.private.bin`. No printer port access or polling
  while running. Use completion event, inspect final report then request explicit
  wheel click reboot. Require physical main-menu match/CW/password/latency feedback.
  Do NOT call correction physically qualified or expand motion tests before that.
- Motion stage10 remains installed/unchanged; loader/options preserved. No heaters,
  homing/extrusion or firmware-motion mutations requested in this correction work.

User on2026-10-11 authorizes flashing/testing, installed firmware disposable,
requests continuous work across phase boundaries / self-reprompt until full parity.
Retain boot/option boundaries, signed qualified display maintenance, safety caps,
no arbitrary remote G-code/maintenance, no false measured completion.

## Live state

- **Stage10 guided LTO motion candidate now running**, SHA37479a573954c73851c13a19a506ed7642c6804270fd8db795bba8ba819d5f65. e74 loader/options unchanged.
  No heaters/motors commanded. Display signed stage10 transfer currently running
  after user physically entered local UART maintenance (twice; first handshake/abort).
- Other agent SWD workflow recovered through OpenCode read-only session API:
  `reset_config none connect_deassert_srst`, HELLO-held MB1 boot context, DBGMCU
  RCC_APB2 bit22 then watchdog freeze bit12, one continuous halt/read session.
- Correct boot USB serial **2C003D001051524739393920** (memory-order UID bytes).
- Fresh two matching128KiB full reads, loader/app byte-match and options RDP0 / WRP
  disabled: `artifacts/motion_stage9_swd_boot_verified_20261011/`. Full SHA256
  `56d33b41422e95537cc57442d328385cbb8895a8eaa2d423183e0c239628273b`.
- Live post-return USB report `motion_stage9_post_verified_swd_20261011.json`:
  steps100/100/400/411, E max25, targets/output0. Boot options/loader must not be erased.

## Source milestone9 completed, compiled/audited, not deployed

- Guided LTO flag `MPSM_UI1_GUIDED_CONTROLS`, Features15: actual motor reports/setters
  and real PID session/abort/measured-result/RAM apply. Ordinary motion remains
  Features3, no new guided code; lacks flash room. Real EEPROM disabled, no fake Saved.
- Native Settings→Calibration→Motors/PID, no duplicate command owner.
- Seven ASan/UBSan suites + eight actual bridge variants +20updater/relay tests passed.
- Display latest440336bytes / RAM64316, SHA f17eceb64d270db6ef9e6e8a3c41a41ab44edc0f8ef146f5d28f069c805418ee.
- Guided LTO111092bytes / RAM11208, SHA0fcde8dfc5b7fb28a36bd10b82283a79e90b0ba64e37826fbc130301231b9d57.
- Source/artifacts/private credentials remain uncommitted; never publish credentials.

## Current phase10 source / validation

- `common/guided_controls.hpp` adds MotionReceipt16 + CalibrationOwner32.
- Actual motion bridge adds HOME_T token (G28 all), MOVE_T token,axis,delta and
  MOVE_STATUS token,result0unknown/1queued/2running/3done/4failed; source Features63.
  Home requires actual start hook + homed/trusted completion; move compares emitted
  endpoint after planner drain. Interrupts fail, no optimistic ACK completion.
- `app/ui.*` adds MotionSession + beginHomeReceipt/beginMoveReceipt/finish; matched
  ACK/status and sticky unknown, polls read-only, blocks ordinary actions while active.
- `bridge_client.hpp` identifies MOVE_STATUS as query.
- `motion_patch/bridge_host_tests.cpp` adds actual receipt tests and mock XYZ steps.
- Full E0 workflow source/native rotary pages implemented. CAL_BEGIN/CAL_CMD/
  CAL_END/CAL_STATUS reserve peer and UI across mark/measure waits. Absolute15min
  lease /5s matching heartbeat, owned hotend off on expiry, no bed mutation, scoped
  internal-only queuedG28, USB/web mutation exclusion, no unknown motion replay.
- Seven sanitizer suites +8actual bridge variants passed phase
  `artifacts/implementation-phases/20261011T051554Z-e0-guide-regression-r5/report.json`.
  Native Cancel-default entry/cancel and full calibrated proposal tests pass.
  Prior failed phase logs preserved (full system/tmp and host warning/assertion).
  tools/implementation_phase.py and motion_patch/run_bridge_tests.py now honor
  workspaceTMPDIR without deleting any unrelated files.
- Motion final114092bytes / RAM11308 /8788bytes app headroom, SHA256
  `37479a573954c73851c13a19a506ed7642c6804270fd8db795bba8ba819d5f65`.
  Approved display447248bytes / RAM65404, SHA256
  `b0be287431cc37c79b2cd4366e32025dbd7f52626b78946a6c2d039e499b4567`;
  tiny remote reserved-status correction is not rebuilt yet, so final hash changes.
  E0_CALIBRATION.md explains exact contract and pending physical proof.
- **Actual motion deployment** executed via new
  tools/deploy_motion_candidate.py: cold M27/M400/M105 → singleM997 → exactUID
  HELLO → fresh two matching128KiB SWD reads → app-only pacedMB1(retries1) → full
  USB readback → two matching full SWD reads and unchangedboot/options → RUN.
  Output directory `artifacts/motion_stage10_deploy_20261011/`. All DATA/commit ACKs
  passed, but post-commit USBREAD STALL(-9) stopped it **without RUN/re-upload**.
  Separate `swd_identification_after_usb_stall/` verified two matching full reads,
  entire candidate exactbytes, boot/options unchanged. First separate HELLO also
  stalled, no RUN; controlled SYSRESETREQ fixed USB, fresh HELLO/RUN acknowledged.
  `motion_stage10_post_boot_20261011.json` independently verifies newOct11Marlin,
  E411/E25 and unchangedPIDs/targets0. Failed reports remain failures, not rewritten.
  No heater/motor operation in that deployment; M400 only drained existing planner.
- remote_api.cpp now makes reserved truthful for calibration/motion. Rebuilt final
  approveddisplay447264bytes / RAM65404 / hash
  `cb32e0390951eec33809021c0f0a1e8aee7800f1459654ba4a59c1ac1d4f23d1`.
  Final phase `20261011T052259Z-stage10-final-display` passes7suites+8bridgevariants.
- Native M995 relay granted on newmotion. Initial unarmed HELLO had **no response**,
  not a provedLOCAL_REQUIRED reply: `motion_stage10_recovery_relay_probe_20261011.json`.
  User subsequently physically armedUART; real signed BEGIN/ABORT passed at
  `display_stage10_handshake_20261011.json`, noimagechunks/write/reboot. Abort closed
  localentry, user re-entered and confirmed actualtransfer. Background shell running
  `tools/motion_relay_update.py` with report `artifacts/display_stage10_transfer_20261011.json`.
  The FIRST actualtransfer was killed by harness because I set120000ms timeout:
  last observedACK65664/447264, noEND/reboot. Originalreport wasn't written (process
  killed beforefinally); failure preserved in display_stage10_transfer_timeout_20261011.json,
  M995B0 explicitlyclosed and ACKRELAY_OFF. Source tool now has private atomic
  DurableReport progress checkpoints plus SIGTERM cleanup;10relay tests pass.
  Archived audited image `artifacts/display_stage10_cb32e0390951.private.bin` (0400)
  prevents source/rebuild drift while transferring.
  User physically re-armedUART again. **Fresh actualtransfer running with timeout0**,
  shell `sh_1296f5196001PLq6PJN1NN8NXb`, report
  `artifacts/display_stage10_transfer_r2_20261011.json`. This is not a resume/replay.
  Do NOT openprinterUSB, poll output, touchcredentials, rebuildthatarchivedimage or
  alterupdateguards. Completionwillarrive automatically. At verifiedcommit ask
  user to click wheel once
  for **explicit display reboot**, then verify nativeUI/recovery gate. Do not infer
  success from olddisplayresponse or useexternal Winbond programmer. Private credentials
  are build_credentials.private.json; never print/publish them or compiledESPbinary.
  Next remaining queue starts owned file operations / remote shared cache preflight.
  LCD flashing requires physical local wheel maintenance entry; do not remove gate.

## Stage11 shared remote preflight source is now implemented (not deployed)

- ApprovedUi.prepareRemoteFile/launchRemoteFile/cancelRemoteFile share the one
  actual PrintCache. Remote commands prepare_file→file(ticket) replace raw file
  launch for non-directory entries. Directorynavigation staysgeneration-bound.
- Ticket binds cache selection token/index/generation + fresh job binding/revision,
  expires180s, replacedselection/networkinvalidate/printing/staleguard refuses it.
  LocalFiles/FileReview/Preview ownership is not stolen. launch is PSTART_T; no
  automaticprint onmetadata Ready. Unsupported binaries/archives stay disabled.
- /api/preflight reports cached slicer ETA/mono bitmap; nativeweb adds Prepare/
  review/StartPrint/Cancel. Newbitmap is32x32 only, no RAM framebuffer/PNGdecoder.
- Seven sanitizer suites +8actual bridge variants pass phase
  `20261011T053258Z-remote-shared-preflight-r2`. Full realbrowser→C++nativeAPI/cache
  worker flow passed, with explicit **simulated** SD/motion, nohardware. Evidence
  `native_shared_preflight_browser_20261011.json/.png/_launched.png`.
- HEADLESS test scripttools/verify_preflight_browser.cjs uses installed Playwright
  and chromium; /tmpfull and Unixsocketlength preventedinitiallaunch, solvedby
  shortsafe symlink `/home/gadorach/.cache/mpsm-ui-tmp`→workspace.build-tmp. Never
  broaddelete /tmp. Browser review server8767 uses hostreview/host-only credentials,
  **not private device credentials**, worker native-web-worker-preflight.
- Source revision now MPSM-UI1-0.2.10-stage11; tools/validate_build expectsmilestone11.
  PIO display_approved/display_v2 rebuild and strictimage/IRAM audits passed.
  Lateststage11display449648bytes / RAM65576 (16344staticfree), hash
  `f2b27909090d3d739ef2f6fc010c2250eec4d2d9810af5b4ab298ac075c5f70c`;
  latestbaseline373984bytes hash29653ab86601918648e873f087509ee04517293f37833d5711527336fd7678dc.
  Source packages
  neverchange the currentlytransferring frozenstage10cb32 image.
- **File-owner protocol/upload/delete/globaldates/sorting still unimplemented.**
  Next gate FILE_OWNER_CONTRACT.md proposes real motion handle/lease & native host
  exclusion acrossread/review, followed by bounded write/delete receipts and
  inertupdate/localactivation. Do not claim currentpreflight provides that exclusion.
- Active user requests continuousobjectives, meaningful realphasecompletion
  self-steering untilfullparity; don't stop merelybecause source phase passed.

## Remaining objectives

See IMPLEMENTATION_BACKLOG.md: supported settings persistence, Linear Advance,
relative override, screw helper/probe conditionals, owned upload/delete/global dates/
sort/remote preflight, inert motion staging + local UPDATE.BIN activation/CUR collision,
signed display transfer, UTF-8/glyph/schema migration, host arbitration, qualification.
No installed probe: don't fabricate ABL. Browser/host PNG/ZIP prep exists; native
cache128-byte mono preview and tagged LCD launch exists; full web preflight pending.

## Commands and qualifications

Build UI: `.venv/bin/pio run -d <firmware> -e display_approved -e display_v2`.
Motion extends ini/stm32f0.ini: ordinary STM32F070CB_malyan_ui2; guided `_ui2_lto`.
Use TMPDIR absolute workspace .build-tmp (host /tmp had filled); never broad cleanup.
Tests `cmake --build tests/ui/build-approved-sanitize`, `ctest ... --output-on-failure`;
actual bridge `python3 -B motion_patch/run_bridge_tests.py`.
Validate tools/validate_build.py, validate_motion_build.py; package e74 UPDATE.BIN
workspace-only. Root UPDATE.BIN is BOOT ACTIVE, not staging. No option/boot edits.
Qualified USB updater `motion_bootloader/tools/usb_update.py`, Reader(retries=1)
for mutations, actual pacing80ms/page DATA,10ms other,150ms END; exact UID + full
readback before RUN. Native by-id CDC `...MALYANM200_F070CB_CDC_in_FS_Mode_207639654752-if00`.
Current backup helper `tools/motion_boot_swd_probe.py --execute --output-dir NEW` is
read-only/reset/RUN, not flasher. It creates fresh snapshot and refuses overwrites.
Display protected signed local-arm updater remains; don't remove it to automate.
Use meaningful phase completions / durable continuation, not fabricated heartbeat loops.
