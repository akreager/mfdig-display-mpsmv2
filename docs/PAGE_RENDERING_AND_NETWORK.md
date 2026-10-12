# Page rendering and network qualification — 2026-10-11

The installed outline build improved selection responsiveness according to the
user. Whole-page changes still mixed old/new content for up to three seconds.
The next candidate is `MPSM-UI1-0.2.13-pages`.

## Candidate behavior

- Ordinary menus retain four structural card slots, including empty slots. Print
  retains its separate three-row geometry. Empty slots are not selectable actions.
- Semantic page changes erase departing content before drawing arriving content.
  This is **not atomic presentation**: empty cards are visible during the transition.
  There is no RGB framebuffer. New input coalesces; in-flight band writes remain
  immutable. Partial writes are repaired before another transaction is started.
- Nearby changed spans merge across at most 64 unchanged pixels (four in the
  temperature footer). A window programs 52 byte transfers, so minimizing windows
  is often more useful than minimizing pixels alone. Selection remains strictly
  border-only, old-first, and does not use the wider gap policy.
- Glyph coverage is read once per four source pixels, stretched in RAM, using
  only four blended coverage colors. All text-entry/body ASCII glyphs remain.
  Unused heading punctuation explicitly aliases `?`, preserving the image cap.
- Temperature fields use zero-padded three-digit numbers and fixed 20-pixel
  character cells. Negative readings remain visible; values are not smoothed or
  clamped to hide faults. The slash and degree/unit positions do not move.
- A solid-fill/semantic header splash runs before radio shutdown and journal
  inspection. The renderer adopts the actual filled background rather than
  repeating a full-frame boot raster. Boot time still needs device measurement.

## Network diagnosis changes

- Review shows actual DHCP IPv4, SDK status, heap/largest free block and MAC.
  Measurements are sampled once per second, without MAC `String` allocations.
- Connection status replaces the misleading generic printer `Ready` badge on
  network pages. Failures clear stale address, SSID and web/mDNS readiness.
- HTTP readiness requires the actual socket to be in `LISTEN`, not simply a call
  to `begin()`. One pending-client backlog is used. The existing 12 KiB start and
  8 KiB stop heap thresholds remain unchanged.
- Listener errors distinguish low heap, invalid credentials, entropy failure and
  bind failure. Empty first footer lines no longer discard the second line.
- No network credentials, arbitrary commands, or remote maintenance entry added.
  Wi-Fi/HTTP/OTA are **not physically qualified yet**. Existing signed OTA uses
  the locally armed private maintenance AP when compiled station SSID is empty.
  Temporary changes to the host Wi-Fi require separate operator permission.

## Host evidence and deployment history

Main→Prepare, actual native raster and actual display driver:

| Work | Before | Candidate |
|---|---:|---:|
| LCD windows | 2,716 | 681 |
| Register-byte shifts | 141,232 | 35,412 |
| Pixel acceptance strobes | 18,330 | 77,289 |
| Color-word shifts | 5,329 | 7,220 |

The deliberate erase pass and span merging increase strobes while reducing
window overhead by about 75%. These counts are **not a device latency result**.
Menu selection still uses 6,832 pixels/268 color shifts. Evidence is in
`artifacts/native_page_cost_before_20261011/` and
`artifacts/native_page_cost_final_20261011/`.

Tests include all-old-content retirement before any new-only foreground pixel,
rapid page changes during erase/draw, partial I/O repair, Light/Print transitions,
fixed temperature columns, splash-only header writes, DHCP/link failure cleanup,
web status/diagnostics and diagnostic sampling rate.

The first frozen candidate `dae09883...` passed the host/build audits but its
explicitly authorized 2 ms UART session failed `RELAY_PACKET` after 816 bytes.
Signed abort was acknowledged; no commit or reboot. Actual target decoder offline
accepted all 10,168 DATA carriers, including that offset. This does not establish
the cause of the hardware packet error. Reports:

- `artifacts/display_pages_fault_service_transfer_20261011.json`
- `artifacts/display_pages_carrier_offline_check_20261011.json`

User re-entered UART maintenance for another attempt. Standard 5 ms pacing is
planned; no automatic retry, safety weakening or actuator test is authorized.
Final throttled-diagnostics image/hash and transfer outcome must be recorded
before claiming installation or acceptance.

Final throttled diagnostic candidate is 488096 bytes/RAM66276, SHA256
`c85f175b0c0e752e1fe625266834c252ba3b1238ae65ab5d550bb7aa9ec26941`.
It passed both display builds, image/IRAM/preservation audit and phase
`20261011T192940Z-pages-network-throttled-final`. A freshly rearmed **5 ms** UART
attempt also failed `RELAY_PACKET`, after 56736 bytes. Signed abort acknowledged;
no commit/reboot. Slowing alone did not fix the carrier. Both reports retained.

User authorized local signed OTA and temporary host Wi-Fi switch/restoration.
AP is physically visible, `MPSMV2-maintenance` / BSSID `5E:CF:7F:FD:30:6A`.
Initial host setup failed before any OTA invitation; original Wi-Fi/profile
cleanup was verified. `qualify_ota_ap.py` now uses a user-owned RAM-only libnm
profile and a private short-lived `nmcli passwd-file`, never password argv.
Ethernet profile was missing after user cleared saved networks; user explicitly
authorized reconnecting it. Standard DHCP restored 192.168.1.180/24 with gateway
192.168.1.1. The wired profile is intentional user configuration, not disposable.
`artifacts/pages_ota_after_ethernet_restore_20261011/report.json` governs the
ongoing signed OTA trial/commit and host restoration; no boot acceptance yet.

Native read-only `M995 Q1` and `capture_thermal_samples.py` are additionally built
and tested **source-only**, not installed. They expose existing raw sums alongside
processed Celsius without starting conversions or changing protection. They
explicitly do not claim both values belong to the same ADC batch.

## Separate thermal issue

`artifacts/temperature_instability_guard_20261011.json` records fan latch 8192,
first hotend sample raw 64227 / 4.416°C, and 22 invalid samples, later 31. Heaters
remain off. A physically unstable sensor/ADC reading is not a rendering defect.
Thermal/fan protection and first-fault evidence are unchanged by this candidate.

Source review confirms 12-bit sampling, 16-sample unsigned accumulation (maximum
65520, within uint16), table 11 scaled by 64, and separate PA0/PA1 ADC versus
PA13/PA14 SWD pins. The ~1 kHz thermal ISR alternates prepare/measure states;
it does **not** sample each sensor 1,000 times per second. The pinned STM32 core
initializes/configures/calibrates/starts/polls/stops/deinitializes on each
`analogRead`, with default 13.5-cycle F0 acquisition. These are diagnostic leads,
not proof of corruption or an ADC fix. HAL conversion failures return zero
(opposite direction to the recorded near-full-scale cold sample). No active
debugger breakpoints were set by this session. Further raw-pair/timing evidence
is needed before changing acquisition or doing any heating qualification.
