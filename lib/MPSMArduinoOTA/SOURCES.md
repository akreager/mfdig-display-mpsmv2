# Local ArduinoOTA fork provenance

Upstream: https://github.com/esp8266/Arduino/tree/3.1.2/libraries/ArduinoOTA
Installed package: `framework-arduinoespressif8266` 3.30102.0 (Arduino 3.1.2).
Copied from the installed package; originals under `upstream/` are unchanged.
The upstream ArduinoOTA files contain no separate copyright/license header;
the framework's original LGPL-2.1 license is copied verbatim as `LICENSE`.

| Original file | SHA-256 |
|---|---|
| ArduinoOTA.cpp | 9921d95d773a7087170680bac25f1e61085bde7e0af1561e9cf576fdd197ba32 |
| ArduinoOTA.h | 65ae791d87542d612854545a77fecb51773e403e1041dbcc472178d8da75d369 |
| Framework LICENSE | a1a33180d02960ab1c5de36cf20b1a2f0fe9888d83826ad263da5db52f1b183b |

Modified 2026-10-07 for MPSM maintenance application updates. No framework-global
files were changed. `src/MPSMArduinoOTA.h/.cpp` retain the class/global API;
`src/ArduinoOTA.h` is an include compatibility shim. Parent must ignore builtin
`ArduinoOTA` and select local library `MPSMArduinoOTA`.

Changes: authenticated app-only invitations, bounded integer/string parsing,
random nonce and auth-peer binding/expiry, no unauthenticated branch, no automatic
restart; finite connect/write/flush/stop waits; bounded 512-byte reads with
exact-length accounting, periodic safety polls, idle/total deadlines, immediate
disconnect/read/short-or-zero-write/error exits; checked non-committing abort;
`Update.end(false)` only after exact complete error-free reservation. Existing
ESP core 3.1.2 Update signature readback remains responsible for SHA/HMAC.

`MPSMOtaTransfer.h` contains the actual receiver loop exercised by the socket-free
Arduino-style Client/Updater/Clock tests, not a separate model of that loop.
It fixes the upstream `waited--` underflow, zero-progress/reset-isFinished trap,
and receive/connect error fallthrough. Existing SDK flash errors are preserved
for the owner's OTA error callback. This is a source-tested candidate, not
evidence that the currently deployed old receiver will accept it or that it
boots/updates reliably on hardware.
