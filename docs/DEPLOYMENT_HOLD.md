# Current deployment hold

The user now intends to reinstall the unchanged Winbond chip and attach the
printer to recover live settings, then use stock web updating if possible.
Accordingly, **CH341 writes are paused**, despite earlier authorization.

- Two fresh4MiB reads in `acquisition/` match each other and the protected
  original hash `0909ea1f1b4f0c4f20f6cea592ae6673ee297bfc8c7790c1356b42aeb4dcaafb`.
- Live **M503** (report, not M500 save) is now captured in
  `acquisition/live_motion_settings_hostready.json` from the identified native
  F070CB CDC device, with M115/M105. Required CDC host-ready DTR asserted.
- Running motion is Marlinbugfix2.1.xSep2023; EEPROM/probe/level/baby disabled;
  steps X100/Y100/Z400/E411, complete rates/accelerations/PID in that capture.
- Also obtain M115 firmware identity and M105 current/target temperatures.
- Do not reset EEPROM or send homing/movement/heating/print-start commands as
  part of that readout. Opening an unidentified FTDI port is not permitted.
- Actual printer is STM32F070CBT6; motion build targets that exact variant.
- Source calibration `{93,93,1097.5,97}` is provisional, not proof of the running
  BMG/leadscrew/GT6 calibration. Live settings must be reconciled before release.
- User confirms PB8 combined part/heatbreak fan; implement >=40% floor at50°C
  with higher user/slicer demand taking precedence. Chassis is always powered,
  not PB3 controlled. This supersedes oldsource255°C and Fan1 assumptions.
- Probe header is wired but no probe installed: do not enable probe homing/G29.
- User confirms the upstream firmware.bin/update.bin/fcupdate.flg image-bearing
  aliases for the existing SD bootloader. The build only emits firmware.bin;
  prepare aliases after the revised live-calibration build is verified.

## First display installation via stock web endpoint

Requires user-supplied/verified stock display IP, network reachability and
idle/nonheating printer state. Use GET /firmware to verify endpoint identity,
then a single multipart POST /update, field `update`, containing the validated
modern combined raw binary (eboot at0, app at0x1000). Not the full4MiB preservation
image, ZIP, signed replacement-OTA envelope, assets or SLIP containers.

Stock POST staging is below0x100000. Recompute from the running stock sketch,
check upload against its maximum reservation and prove stage/copy ranges. The
new eboot replaces old eboot too; interrupted copying has no proven rollback.
HTTP200/OK is not post-reboot validation. Retain original backups and CH341
recovery. Live web upload is not yet performed.

New display UI1/115200 requires the matching companion motion bridge. The old
motion parser will not suddenly support true babysteps or new telemetry; the UI
keeps mutations disabled until fresh valid capabilities/state arrive. Paired
installation needs an explicit order and post-boot validation.

Before first display write, the user requires software updating to be available
without Winbond removal. The build now contains signed, password-authenticated
OTA with stable retained private credentials and a post-boot12-second local
gesture independent of the UI1 link/display. Offline signing, target compilation
and tests are complete; actual live OTA remains to be qualified after boot. No
claim of hardware-qualified OTA is made before that first installation.
