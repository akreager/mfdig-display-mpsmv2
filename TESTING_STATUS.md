# Incomplete / experimental testing snapshot

**This is unfinished firmware under testing, not a production release.**

Included source covers the ESP8266 LCD/encoder frontend, native/web blue themes,
changed-region renderer, motor-menu refresh, cold/unhomed G-code selection,
tramming Home All offer, M206 print-zero controls and verified persistent-save
request/results. It also includes the original display drivers, shared UI1
contracts, maintenance/update logic and native/synthetic tests.

## Important limits

- Recent UI fixes and blue themes are source/test results, not verified deployment
  or physical acceptance of a new image on every printer.
- Persistent Save requires a matching motion capability, actual verified result
  and ACK. RAM application, ACK alone and an unsupported peer are not a save.
  The default/current motion pairing does not enable the new persistent backend.
- On-chip persistence currently fits only the companion's relocated ROM-shim
  prototype. That layout is incompatible with the installed8KiB-loader updater
  and remains blocked on ROM safety, migration and recovery qualification.
- ADC instability blocks heating, motion, extrusion, PID, homing and print
  qualification. Host mocks do not prove electrical or mechanical safety.
- Wi-Fi association diagnosis and explicit five-record **flash** credential
  persistence remain pending; existing RAM records are not persistent saving.
  Boot must not automatically connect. No WPA3/SAE/radio-driver backport was made.
- Owned SD/import/sorting/time metadata, richer features, endurance, peak memory
  and power-cut behavior are incomplete. No unsupported feature is certified by
  its presence in a menu. Image integrity does not imply trusted provenance.

Read `docs/STATUS.md` and `docs/ACTIVE_UI_FIXES.md`; historical notes may reference
private local evidence that is intentionally absent from this public repository.

## Build/test and secrets

Use the README's offline build/test commands. Keep the491520-byte image guard;
do not raise it or remove safety features to make a prototype fit. Do not upload,
reset or heat/move hardware merely because a build succeeds.

Fresh users generate **their own** ignored credentials. Existing installations
must retain their current keys separately; newly generated credentials cannot
authenticate an update to another installation. No secrets, generated firmware,
flash dumps, virtualenvs or raw hardware-session data are published. GPL-3.0-or-later
applies to original code; vendored OTA/font/framework notices remain in force.

The publication host run passed12 display checks, including16 native suites, and
the independent ELF-function-audit regressions. The companion's18 motion checks
also passed. No hardware or new firmware deployment was performed for publication.
