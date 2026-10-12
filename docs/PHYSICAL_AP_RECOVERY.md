# Physically armed AP recovery — latest operator policy

## Current hardware status (2026-10-12; supersedes old snapshots below)

Native printer USB is connected. Motion now runs verified fault-tolerant ARQ
candidate `6ba402db...`; bootloader e74/options are unchanged. Q0/Q1/Q2/Q3 are
installed, not source-only. Real12000-frame qualification completed85047 logical
packets, recovering all6 injected faults plus one genuine44-byte MCU loss, with
packet-ID wrap and clear guards. The user then approved the frozen display update
after local UART entry; its guarded signed UART transfer is active, not yet
commit/boot-verified. No OTA invitation, heating or movement qualification occurred.
ADC instability still blocks actuator qualification.
See `ACTIVE_IMPLEMENTATION_HANDOFF.md` for exact evidence and next steps.

The display still runs outlined `1e494`. Pending `MPSM-UI1-0.2.16-clear` image
`2a1490fa...` is frozen and unchanged; Wi-Fi-only recovery policy is **not yet
installed**. Use the archived installed credential manifest for its first upgrade;
do not reveal its code or switch CURRENT credential ownership prematurely.

The user explicitly requires **the printer Wi-Fi code to be the only recovery
authentication**. This supersedes earlier signed-OTA / separate OTA-password
requirements for this AP, not for the normal LAN web UI or legacy UART updater.

## Pending `MPSM-UI1-0.2.15-ap` behavior

- Recovery is AP-only at 192.168.4.1, enabled by the existing local physical
  gesture/confirmation. It cannot silently open a no-password station/LAN server.
- A random 12-character, unambiguous Wi-Fi code protects the AP. There is no
  additional ArduinoOTA login, signing key, certificate, or user authentication.
- The transfer carries an unkeyed SHA256 integrity trailer. Modern image format,
  image CRC, exact length, flash boundaries, staged readback, idle/heat-off gates,
  transfer timeouts, exclusive ownership and explicit wheel reboot remain.
  These checks establish integrity/layout, **not firmware provenance**. An AP
  client knowing its Wi-Fi code can supply a structurally valid replacement image.
- The callback API retains its `signature` name because that is the core Updater
  API; the AP callback now compares a plain digest, not a secret HMAC.
- The vendored OTA transport requires explicit AP-only owner setup, enforces
  AP-only radio mode, and accepts only AP-subnet clients. It has no automatic
  unauthenticated fallback if normal password configuration fails.
- `ota_update.py --ap-recovery` packages integrity automatically, without a
  credentials file or signing secret. `qualify_ota_ap.py` chooses this policy
  from the CURRENT installed credential manifest's `ap_recovery_wifi_only` flag.
- Normal authenticated LAN web controls are unchanged. Signed UART compatibility
  and thermal/fan protections are unchanged. No automatic reboot/unknown replay.

## Case and credential correction

The old recovery font mapped lowercase to uppercase, including Wi-Fi passwords.
User confirmed a phone could connect with the actual lowercase credential and
obtained **192.168.4.100**. The supplied credential is exposed; do not repeat it,
publish it, or use it for future maintenance after replacement.

Recovery text now uses actual-case/punctuation glyphs, tested through the real
painter and display driver. Pending-build secrets were rotated privately, with
the signing key preserved only for UART/first-upgrade compatibility. The installed
credential backup is immutable and private:

`artifacts/installed_1e494_maintenance_credentials_20261011/installed_credentials.private.json`

**Important:** the running display is still outlined **1e494**, not the new build.
Its already-installed protocol still requires the old exchange and signed image
for the one-time upgrade. Use that archived installed manifest for the initial
transfer, not the pending root `build_credentials.private.json`. The pending
manifest marks Wi-Fi-only recovery and contains the new AP code. Do not switch
credential ownership claims until commit/reboot/installed revision is verified.

## Current hardware/network evidence

- Phone joins and obtains DHCP. Intel `iwlwifi`, Ralink `rt2800usb`, and a second
  laptop using BCM43228 show inconsistent visibility/association. This is a lead
  toward ESP8266/Linux interoperability, **not proof of a Linux kernel defect**.
- Intel kernel logs show unanswered open-system 802.11 authentication and
  association requests, usually before the WPA key handshake. The private
  credential was confirmed byte-present in the frozen installed display image.
- Both laptop adapters completed fresh scans and saw other 2.4 GHz APs, but no
  printer AP. A directed SSID scan on Ralink also completed with no printer match.
  Channel 1 is permitted by the current regulatory settings. No regulatory,
  transmit-power, kernel-module or system-wide Wi-Fi changes were made.
- Ralink within roughly three inches of the display still did not enumerate it;
  another Linux laptop can sometimes see it but fails association. Phone can join.
- User disconnected **printer USB** for these tests. **SWD remains connected to
  the mainboard**, not the ESP display. No serial/SWD reset, halt, upload or
  fault-clearing operation is running. Do not try a missing USB port or claim
  running-app SWD is qualified; the verified route remains boot-held inspection.
- No OTA invitation or image bytes have yet been sent. Host setup attempts all
  stopped before OTA; original Wi-Fi/profiles/temporary secret files were restored
  or removed. Existing page candidates' UART attempts both aborted without commit.
- User authorized Ethernet reconnection after clearing profiles: normal DHCP now
  uses 192.168.1.180, gateway/DNS 192.168.1.1, profile
  b13b5a0b-f458-49d9-8498-a2b181d6010f. Preserve it. Original wlan0 remains on its
  original connection; the disconnected Ralink is wlan1.
- `qualify_ota_ap.py --wifi-interface wlan1` now targets only that adapter and
  leaves wlan0 alone. It supports an initially disconnected test adapter and
  creates/removes only its user-owned RAM profile/temporary password-agent file.

## Qualification status

AP-only source passed nine sanitizer suites, eight bridge variants, three relay
variants/parser regression and twenty updater tests (including unkeyed checksum
readback, corrupt checksum rejection, AP-mode/peer bounds). One synthetic private
rotation test also passes. First AP-only binary audit: 488624 bytes/RAM66384,
hash b7d3f561b5318c1d5377b157f2dcbe8c7a86bcbddd1075bbb09221585562cd7c.

Runtime wording was then corrected from “signed OTA” to “recovery AP”; final build
and phase `wifi-only-ap-wording-final` are pending. Final audit/hash/freeze must
supersede the earlier hash before deployment. No source-level pass establishes
physical installation, new AP compatibility, page speed, splash time or web/ADC
stability. Heating/movement qualification remains blocked by the unresolved
thermistor/fan-fault issue. Q1 diagnostics are still source-only.
