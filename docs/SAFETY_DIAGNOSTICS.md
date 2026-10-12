# Guard refusal / full-speed cold fan investigation

This issue is not resolved and correctiondisplay is **not installed**.

## Preserved flags and diagnostic source now available

`artifacts/displayfix_preserved_guard_flags_20261011/report.json` proves exact
installedstage10boot/app/UID/options throughfreshSWD backup. Residualfan_fault_latched
is1; killed/homing/op/PID/calibration/Eowners, plannerblocks, babysteps and timerstate
are0. The fanlatch is a contributingrelayblocker, not merely a suspectedmanualrequest.
Rawfan_applied_pwm at0x200000c0 is **not** preserved applicationevidence: it lies in
the loaderBSS and wascleared there. Do not interpret its0 as pre-resetphysicalPWM.
UnchangedRUNacknowledged; postreturnnativeM105/M27cold/off/idlepass.

Newdiagnostic SOURCE (notinstalled yet) records the firstfault in20boundedRAMbytes:
<!-- The newer installation update below supersedes that source-only status. -->
cause/time/heater/raw/celsius plus saturatedinvalidhotend count. None0, invalidhotend
sample1, _temp_error2, kill/minkill3, unknown255. Firstrecord isimmutable; no clear
method, filesystem/persistence, heap or fan/heater action is added. Thermalinvalid
sample/temperatureerror/kill callers keep their original fullfan fail-safe behavior.

Guided LTO nativeUSB **M995 Q0** reads a CRC-framed `GUARD` payload without relay
entry or ESP forwarding, even while a runtimeowner blocks mutations:

`schema1,blockMask,cause,heater,firstMs,firstRaw,firstCelsiusOrInvalid,invalidCount`

Maskbits: stopped1, calibration2, extrusion4, PID8, killed16, homing32, operation64,
job128, planner moving256, babysteps512, openfile1024, hotendtarget2048, bedtarget4096,
fan fault8192, queuebusy16384. Guided relay admission uses the **same mask** (queue
quiescence stays the existing current-command-aware separatecheck). Q0 doesn't
clear/refuse a faultor authorize B1, doesnot exposekeys, and is native-source-only.
Ordinary nonguided Q0 rejectsUNSUPPORTED; wireFeatures remains63/3, no invented
SAFETY/UI feature negotiation. Display/webdiagnosticintegration below remainspending.

Guidedcandidate114496bytes / RAM11328 /8384byte appheadroom, hash
`28ca4e6fb3599e4f565522c66a56eca4f07e7f0dc7372d44c3b127395be466d1`.
Ordinary122224bytes /656byte headroom also passesstrictboot/app/RAM/no-option-writer
audit. Actualbridge8variants, relay3variants +parseroffset and immutable/saturated/
nonfinitefirst-fault hosttests pass. Physicalfirst-trigger observation remainspending;
the newcandidate is not a claim that the underlying sensor/softwareproblem is fixed.

### Installed diagnostic update

Candidate28ca installed app-only, allDATA/commit ACKs. USBREAD timedout, so no
automaticRUN/re-upload. SeparatetwofullSWDreads prove exactcandidate and unchanged
e74boot/options/UID; separatefreshHELLO/RUN succeeded withoutanotherreset. Live
M115new11:51:06build/M503unchangedE411/E25/PIDs/M105coldtargets/output0 pass.
Evidence artifacts/motion_first_fault_deploy_20261011/ and
motion_first_fault_post_boot_20261011.json. Fullflashafterhash
5df00428793b736862471755efc8225eebbcc28f5cd0144cd4de478a8f96c044.

Finite300s nativeQ0/M105 monitoring in motion_first_fault_cold_observation_20261011.json
will record actualtrigger ifobserved; collector neverresets/clears/opensrelay or
requestsheat/motion/fan/flash. Diagnosticinstall/coldboot doesn'tqualify safeheating,
coolingGPIO response orprove sensorstability. Displaycorrection remains pending.

## Observed hardware evidence

- Two localUART-authorized correction attempts refusedRELAY_UNSAFE before relay
  grant/ESPHELLO/BEGIN/data: displayfix_transfer[_r2]_20261011.json. Fresh M105/M27,
  acknowledgedM400 drain and rechecks show heaters cold/targets/output0, noSDprint.
- User reports hotend/carriage fan full-speed, no useful displaywarning. Basefan
  is electrically always-powered on this machine; do not inferPB3fancontrol.
- Running-app read-only SWD still fails DPIDR; no reset/halt/write in that attempt.
- User removedSD to prevent boot-activeUPDATE.BIN and authorized onecoldrestart.
  M997→exactUIDHELLO→RUN unchangedapp passed.13M105samples over60s stayedcold/off;
  relayprobe then granted and wasclosed. ClosingM995B0 can send best-effort empty
  UPDATE_ABORT, so localESP maintenance may close even withoutimage traffic.
- User says hotendfan stillfull. A separately authorized ordinaryM106P0S0 request
  acknowledged undercold/idleproof, thermal/failsafe overrides retained; noheater/
  motion/image action. Fan didnotchange, and laterrelayprobe againRELAY_UNSAFE.
  This is consistent with recurringlatched safety, **not proof of its exactflag
  or of defectivefanhardware**. Valid currenttemperature doesn't prove every ADC
  sample was valid betweenqueries. Never forcefanGPIOlow or clearfaultflags.
- User authorized anotherSD-removed warmreset/HELLO-held preservedflag read using
  qualified SWD. Installede74 loader BSS ends0x20000470; relevant appflags at0x200005xx+
  are outsideit. M997HALreset doesnot intentionally changeguardflags. Reads remain
  **residual values, not atomic running-state snapshots**, and fullboot/app identity
  mustmatch beforeinterpreting them. tools/preserved_guard_flags.py and newevidence
  artifacts/displayfix_preserved_guard_flags_20261011/ recordoutcome. No code/options
  write; debugclock/watchdog haltfreeze only perqualifiedboot workflow.

## Required follow-up, not implemented/negotiated yet

1. NativeUSB read-only guardeddiagnostic (e.g.M995Q0), independent ofrelay admission,
   reporting a schema and everycontributingpredicate from one authoritative mask.
   Queries mustnotenablemaintenance/relay, changefan/heaters/motion or clearfaults.
2. Versioned UI1SAFETY feature/report for display/web: explicit thermal/fanfault,
   stoppedstate and exclusivity reason, withfreshness. CurrentSTATE13 only exposes
   killed/jobs/moving; a hiddenlatched fanfault can leave anunhelpful idlepage.
3. Preserve actualjob/epoch and confirmedStop availability when reportingfaults;
   don't pretend a fanfault itself means SDjobclosed or replace activejob ownership.
4. Positiveheater/motion/PID/update admission mustfailclosed on actualfaults. Heater
   off, emergencyshutdown, status/diagnosis and scopedcancel remain available.
   The corethermostatic/fail-safe fanarbitration remains authoritative, not UI writes.
5. Recordfirstinvalidthermal reason/raw sample andelapsedtime boundedly, without
   replacing thermalprotections. Do notweaken a latchedsafety condition merelyto
   make updatesfinish; establish whether sensor/wiring/ADC/timing or source is causal.

Physicalfanresponse and sensor stability are gates before heating/homing/extrusion.
Image fit/host tests cannot qualify cooling safety orthermistor wiring.
