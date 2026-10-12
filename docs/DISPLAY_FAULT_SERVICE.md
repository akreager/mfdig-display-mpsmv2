# Explicitly authorized display-only fault-service session

User2026-10-11 confirmsroom~18°C, exposed/on-side chassis withdebugger attached,
cannotreassemble now, and **explicitly authorizes one display-only fault-service
session** after clarification. This supersedes the earlier no-exception decision
only for update-transport admission. It doesNOTauthorize disabling min/max/runaway
protections, suppressing invalidADC evidence, changingfansafety or actuating while
the lease is active. Sourcecause is oneinvalidhotend4.078°C/raw64239 sample, not
evidence that airflow orMCUtemperature caused it.

## Narrow mode

- NormalM995B1 remainsunchanged andrejectsfanfault.
- Guided-only native **M995B2** uses aRAM-only15minute absolutelease; noauto renewal
  orpersistedactive flag. Native actualsource/queue proof remains mandatory.
- Ignores **only FanFault8192 for relay transport admission**. Allstopped/killed,
  PID/E/calibration ownership, homing/op/planner/babystep/job/file and nonzeroheater
  target guards remain enforced. Bothactualreadings mustbefinite0..35°C as an
  additional service bound. Zero targets/output/coldpreflight/operatorlocalUART
  entry required onhost; the firmware doesnot pretend the diagnosticmask is clear.
- Fan fault flag/firstrecord staylatched andfull-fan override remainsauthoritative.
  No min/max/runaway/ADC threshold changes. No heater/motor/PID commands admitted
  duringlocked transport; emergencies remainreachable.
- OnlyUPDATE_ packets forward toESP. B2 doesnot remotely entermaintenance, bypass
  thedisplay’s localhold or bypass nonce/HMAC/imagevalidation. No arbitraryG-code
  orweb endpoint is added. NativeACK isdistinct RELAY_ON_FAULT_SERVICE.
- Exit, timeout, emergency oranyotherunsafe condition disablesmode; ordinary
  mutationlock remainsuntil explicitB0. Loader/options/storageboundaries unchanged.

Host --fault-service requires --cold-preflight and --guard-diagnostics plus existing
operator/idle/localentry attestations. It accepts onlymask0 or8192, records theactual
mask/firstfault andexplicitrequested/grantedexception. Otherbitsalwaysrefuse. It
doesnot silentlyfall back toservice orretry anupload. This invocation is for the
frozen signedoutlineimage489856bytes/hash1e494236bf00975f08cb9bee66168b6c823c280049269e9f43f7ef102cb10d9b.

## Qualification status

Source actualrelay/parser testscoverfanlatch retained, normalB1blocked, coldB2
transport only, no heater/motion/owner/job/open-file/stopped/killed bypass, finite
temperature bounds, exit/timeout release.14hosttransport tests prove exactone-bit
admission. Crossbuild guided114792bytes/RAM11328/8088appheadroom; audit hash
5ac3bf5f666a91aab834fe78b5a53accb1298e9f537e0b3dfcbfd4fa396567bb. Notinstalled yet;
finalphase/actualappverification/sessionlog governs physicalclaims. Heating,
motion/E0/PID andunderlying sensor stability remain separatelyunqualified.

### Installation and authorized invocation

Serviceapp5ac3 installedapp-only. USBREADtimeout afterallDATA/commitACKs stopped
withoutRUN/replay; independenttwofullSWDreads verify exactapp andunchangede74/
options/UID, separatefreshHELLO/RUN succeeds. Fullflashhash
28154b8472b8e2cb79fe22555d4fd25aedb0ec3ae8ec5e54050fd4f2f7b5a001.
NativeM115new13:34:44build/settingsunchanged/coldtargets/output0/Q0mask0 pass.
NoB2testlease wasopened. UserexplicitlyconfirmedUARTactive/proceedonce, and
theONEactualtransfer isrecorded in display_outline_fault_service_transfer_20261011.json.
Itscompletedreport governscommit, scope andfailureclaims; noautomaticreboot/retry.
