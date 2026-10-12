# Firmware-derived MPSM V2 board drivers

Small C++14 drivers, without vendor menus, Wi-Fi, a framebuffer, motion logic or
flashing code. **Nothing here has been uploaded or run on the printer.**

Supported specimen: user-identified V2 dump SHA-256
`0909ea1f1b4f0c4f20f6cea592ae6673ee297bfc8c7790c1356b42aeb4dcaafb`.
Do not apply this profile to V3 Pro or another PCB without evidence.

## Modules

| File | Purpose |
|---|---|
| `include/mpsm/board_profile.hpp` | Firmware-derived GPIO assignments, logical 854×480 geometry and baud rate |
| `include/mpsm/display.hpp` | Reset/init, indexed window, RGB565 fill/pixel spans, display on/off |
| `include/mpsm/stock_init.hpp` | Generated, instruction-checked stock initialization sequence |
| `include/mpsm/io.hpp` | Abstract runtime display bus with error propagation and exclusive ownership |
| `include/mpsm/bitbang.hpp` | Slow software MODE0 fallback; raw 16-bit values serialize low byte first |
| `include/mpsm/hspi_words.hpp` | Testable HSPI register/word engine, masks and bounded transfer waits |
| `include/mpsm/input.hpp` | Stock encoder vote classifier plus reusable button policy |
| `include/mpsm/uart.hpp` | UART transport and high-bit legacy ASCII output; no printer action policy |
| `ports/esp8266_arduino.hpp` | ESP8266 runtime adapters, IRAM encoder sampling and GPIO0 button polling |

`Display::begin()` defaults to a conservative **1 MHz request**, not stock's
40 MHz request. The bitbang backend rounds whole-microsecond delays down in
frequency (a 1 MHz request gives at most 500 kHz before software overhead).
Stock initialization ends display-off. Call `setEnabled(true)` explicitly after
rendering. That is not a separately recovered backlight-brightness control.

`fill({x,y,width,height}, color)` and `writePixels(rect, pixels, count)` use
top-left plus sizes, validate the complete rectangle, and do not silently clip
or reverse endpoints. `writePixels` takes aligned `uint16_t` arrays;
`writePixelsLE` takes byte buffers at any alignment and decodes little-endian
RGB565 safely. No full framebuffer is needed: render strips or spans.

The ESP port deliberately does not use `SPI.begin()` or mux GPIO12 to MISO.
It configures only GPIO14/13 for HSPI. Explicit MODE0 is a replacement setting;
stock CPHA-like bit zero is recovered, but stock CPOL has not been proved.

Initialization preserves **pair-by-pair GPIO15 transitions**, while ordinary
indexed register writes preserve six-byte continuous GPIO15-low transactions.
Colors are written as unswapped raw 16-bit FIFO values, followed by a GPIO12
low/high acceptance pulse. Solid fills retain the shifted color and only repeat
the pulse. This is not a 74HC595 storage-latch driver.

## Offline tests

From the handoff root:

```sh
cmake -S work/mpsm_v2_drivers/drivers -B work/mpsm_v2_drivers/build
cmake --build work/mpsm_v2_drivers/build
ctest --test-dir work/mpsm_v2_drivers/build --output-on-failure
python3 -B work/mpsm_v2_drivers/verify_driver_trace.py
```

The last check compares initialization GPIO/byte/delay events against the
decoded firmware's call-site oracle, independently of the generated C++ table.
Host tests also cover rectangle bounds, complete screen fills, pixel order,
timeouts, rollover, failed operations, bus contention and no UART replay.
The HSPI engine is simulated; no MMIO addresses are dereferenced on the host.

## Future ESP8266 integration (source only)

Use a **modern ESP8266 Arduino core** that exposes `attachInterruptArg`, with
`drivers/include` and `drivers/ports` on the include path. The old core 2.3.0
source snapshot is a matching reference, not a dependency requirement.

```cpp
#include "esp8266_arduino.hpp"
// Constructors do not initialize hardware. No automatic example setup/loop.
mpsm::Esp8266DisplayIo bus;
mpsm::Display panel(bus);
mpsm::Esp8266Inputs controls;
// Later, in explicitly authorized target firmware:
// panel.begin();
// panel.fill({0, 0, 854, 480}, mpsm::Display::rgb565(0, 0, 0));
// panel.setEnabled(true);
// controls.begin();
// auto events = controls.poll();
```

For slow waveform qualification, replace the bus with
`Esp8266BitBangPins pins; BitBangDisplayIo<Esp8266BitBangPins> bus(pins);`.

No firmware image, PlatformIO upload target or programmer operation is supplied
by this driver package. The ESP port passed a **host syntax check using stubs**,
not an actual LX106/Arduino build. Target compile, link/map inspection and
hardware qualification remain required.

## Ownership and failure behavior

- One HSPI adapter instance owns the display bus; ESP leases are exclusive across
  adapter instances as well. Do not use another SPI client
  or call display methods from ISR callbacks. `service()` must not reenter it.
- Transfer timeout invalidates display readiness; cleanup attempts GPIO15/12
  high and 8-bit width. Explicit `begin()` is required afterward. No automatic
  replay or reset loop occurs.
- The encoder ISR samples GPIO4 on GPIO5 falling edges; main-loop `poll()` takes
  a protected accumulated signed count. Overflow is reported rather than wrapped.
- A second ESP input instance cannot steal the GPIO5 interrupt owner.
  Keep `Esp8266Inputs` alive while its interrupt is attached; call `end()` before
  destroying it. Direction is firmware-relative, not yet a measured clockwise
  convention. Button polling is a deliberate reusable policy, not the vendor UI
  state machine or its global input-event gating.
- Do not share UART0 with debug logging or multiple parsers. GPIO1/3 are UART0 at
  the recovered **512000** 8N1 request (`0x7d000`, not 500000); the adapter does
  not swap to GPIO15/13. Legacy output sets bit7.
  `LegacyCodec` returns separate Frame/PlainByte/error events; it does not execute
  them. Its safe field capacities are key9/value63, unlike unchecked stock
  writes. Copy completed frames before feeding more bytes. Exclusive binary
  transfer is a different mode and is deliberately not interpreted by this codec.
- No actions are issued on construction or UART connection. There are no heat,
  movement, file-start, update-trigger or reconnect commands in these drivers.

## Hardware limits

GPIO6–11 belong to flash and are never driven by these adapters. GPIO0/2/15 are
boot straps; this code configures them **after boot**, not during reset straps.
GPIO12 is not a usable MISO return path in the recovered display operation.
No read-ID, touch, buzzer, PWM backlight, GPIO16 peripheral, 1.8 V mode, or
LCD/HC164 connector pin assignments have been established. Unknowns are not
declared unused physical nets.

Before target use, confirm PCB identity and trace/control the known destinations
and voltage levels. Verify the actual clock, GPIO12 acceptance edge, GPIO15
framing, reset timing, corners/colors and encoder/button polarity using captures.
The firmware logical map is not an electrically measured PCB netlist.
