# MFDIG demo for the original Select Mini V2 panel

This standalone application is for HW1 and HW1.5 only. Every value and
action is simulated. No connection to a digitizer is needed. No Wi-Fi
service, updater, persistent settings or printer controls are included.
The upstream GPL and DejaVu notices in LICENSING.md still apply.

## Offline rebuild

On the Linux workstation with Python 3, uv, Git, Make, GCC/G++ with
ASan/UBSan and GNU sha256sum, run from the display fork root

~~~sh
python3 tools/export_mfdig.py HEAD
~~~

Supply a commit ID in place of HEAD to pin the build. The exporter uses
a temporary clean local checkout, a virtual environment from requirements.txt
and CMake 3.31.10. Initial dependency and PlatformIO package installation
requires access to package registries or a populated cache. No secret
headers are needed. The exporter writes the image, logs, native PNGs and
verified checksums under ../evidence/HW1.5-MPSMV2-POC-<shortsha>/ and
preserves prior runs. There is no upload step.

To iterate in a prepared virtual environment, run

~~~sh
python3 tools/test.py
python3 tools/mfdig_host.py
python3 -m platformio run -e mfdig_poc
python3 tools/validate_mfdig.py
~~~

## Controls and simulated data

The panel starts idle for two seconds and then counts one tile per second
to 100. Turn the encoder to move the 2 px outline. Press once to activate.
Start skips the idle delay. Pause and Resume stop and continue progress.
Show fault displays simulated high TH0 and selects Restart demo. Restart
returns to idle at zero. Run again starts immediately from zero.

The application UART is receive-only at 115200 8N1. The host fixture feeds
bytes through stdin only. DN-MFDIG-17 section 7 JOB lines have a decimal
sequence (0 to 65535), a space before the asterisk and four uppercase
CRC-16/CCITT-FALSE hex digits over the preceding body excluding that space.
The 200-byte limit includes LF. The accepted fields in any order are

- state of idle, capturing, paused, complete or fault
- fiche in double quotes, 1 to 10 printable ASCII characters excluding
  spaces, quotes, equals signs and asterisks
- done and total as decimal counts with 0 <= done <= total <= 99999 and total positive
- optional elapsed as unsigned 32-bit seconds and pause as an unquoted token,
  both ignored for display

A valid JOB replaces local progress. UART SIM becomes STALE after three
seconds without another valid JOB. Local demo or Restart demo restores the
local example until the next valid line. Thermal, blower and light values
always come from the example state. No actions are transmitted.

The V2 profile is assumed for compilation only. Stop before hardware access.
Phase 0 must establish board identity, supply, pinout, serial levels, verified
factory flash backup and recovery. Panel boot, orientation, physical detents,
button behavior and UART timing need a separate isolated bench run.
