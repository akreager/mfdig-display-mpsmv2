# MFDIG operator panel for the original Select Mini V2 panel

The `mfdig_panel` target is the HW1.5 operator panel. It speaks protocol 2 with
the supervisor's Pi bridge at 115200 8N1, full duplex. It renders the
supervisor's state and sends operator intents. It never decides machine policy,
readiness, position or progress. No Wi-Fi service, updater, persistent settings,
credentials or printer controls are included. The upstream GPL and DejaVu notices
in LICENSING.md still apply. The `mfdig_poc` demo stays separate and unchanged
as the recovery image.

## Sources

- `app/mfdig/panel_main.cpp`: target glue only (UART, encoder, button, display).
- `app/mfdig/panel/`: protocol 2 framing (`wire`), panel state (`model`), link,
  operator input policy and screens (`ui`), the native renderer (`render`) and the
  generated font (`font.hpp`, from `tools/build_panel_font.py`). The host tests
  and the preview simulator compile the same files.
- `tests/panel_*.cpp`: link, UI and raster checks and the deterministic previews.

## Offline rebuild

From the display fork root, with the same prerequisites as docs/MFDIG.md:

~~~sh
python3 tools/export_panel.py HEAD
~~~

Supply a commit ID in place of HEAD to pin the build. The exporter does the
following in a clean temporary checkout:

1. Runs the fork's host suite, the panel checks and previews, and the demo checks.
2. Builds and validates the panel image.
3. Rebuilds the demo and confirms that it still matches the recovery image.
4. Writes everything with checksums under
   ../evidence/HW1.5-MPSMV2-PANEL-<shortsha>/. Earlier runs are preserved.

There is no upload step.

To iterate in a prepared virtual environment, run

~~~sh
python3 tools/test.py
python3 tools/panel_host.py
python3 -m platformio run -e mfdig_panel
python3 tools/validate_panel.py
~~~

`validate_panel.py` checks the image itself:

- an E9 eboot at offset 0 and the application at 4096;
- DIO, 4 MiB and 40 MHz in both headers;
- the 491,520-byte guard;
- the panel marker, with no demo or upstream marker.

It also checks the source selection of every PlatformIO env. Write the combined
image at flash offset 0x0 with the flash parameters kept.

## Behaviour on the target

- **Boot:** the splash shows the firmware label, protocol and a random boot
  identity. It stays up to 2.5 s and ends early on input, supervisor state or a
  version mismatch. The panel then shows CONNECTING until the supervisor
  completes HELLO and sends a full state group.
- **Bootloader entry:** pressing the encoder at boot (GPIO0 low) is never
  counted as a press.
- **Link output:** the panel sends HELLO every second until it is bound, then a
  heartbeat every second. Requests carry the state revision. Stop goes out
  before any queued frame, from a 0.8 s knob hold on any screen or from the
  Stop button.
- **Boot noise:** the ESP8266 ROM prints at 74880 baud on TX at reset. The
  supervisor's parser must drop it like any frame with a bad CRC.

Protocol, field and timing details are in the supervisor handoff
(handoffs/handoff-hw15-mpsmv2-supervisor.md in the design workspace).

## Loader-test branch (`claude/hw15-panel-loader-test`)

A test fork of this target, firmware label `hw15p-ldr-t1`, for flashing the
panel without a knob hold or EN cycle. It is not the approved panel image.

- **`LDR seq pb=<this boot> k=FLASH`** (Pi → panel) asks for a reboot into the
  ESP8266 ROM serial loader (`ESP.rebootIntoUartDownloadMode()`, core 3.1.2).
  It needs no HELLO session. The panel answers on the urgent queue with
  `LDR seq pb=... r=ok`, or with `r=err` and `e=pb` (another boot), `e=key` or
  `e=busy`.
- **Refused while busy:** any supervisor phase other than nothomed, noagent,
  ready, offline, complete, unloaded, stopped, incomplete or fault, including
  an unrecognised phase. With no supervisor state this boot, it is allowed.
  This guard is advisory; the supervisor stays authoritative.
- **Before rebooting**, the panel sends its reply, then display-off (0x28),
  so a stale screen cannot look live while flashing. Watch the glass at this
  moment: it is also a cheap backlight observation.
- **`tools/panel_loader.py`** runs on the bench Pi in `~/mpsm/venv`. It stays
  separate from the supervisor and bridge, which must be stopped first.
  - `probe`: enter the loader, read the flash ID, return with an esptool
    software reset and confirm a HELLO from a new boot. It writes nothing.
  - `flash IMAGE --sha256 HEX [--expect-fw LABEL]`: write-flash plus a separate
    verify-flash.
  - `return`: recovers a panel left in the loader.

  It uses the same UART, power and GPIO14 guards as the bench procedure.
- **Bench result, 2026-12-19:**
  - **Entry works without hands.** `probe` sent `LDR`, the panel answered `r=ok`, and esptool read the flash ID with no knob or EN.
  - **The return to the application does not.** esptool's stub ignored run-user-code. ROM run-user-code left the stub, but the application never spoke at 115200, 74880 or 177231 baud. esptool's watchdog reset is unsupported on the ESP8266.
  - **After software entry esptool reports a 40 MHz crystal** instead of 26 MHz: the core's download mode keeps the running chip's clock setup instead of doing a real reset.
  - Until the return is fixed, each flash ends with a manual EN cycle with the knob released. A stuck panel is safe in the loader, and a normal power-on starts the flashed image.
