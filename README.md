# MPSM display firmware

> **INCOMPLETE · EXPERIMENTAL · UNDER TESTING — NOT A PRODUCTION RELEASE**
> Source builds and host tests do not establish safe heating, motion or printing.
> Features and firmware pairings remain unfinished; do not infer persistent-save,
> physical ROM-DFU, or new-image deployment success from a compiled prototype.

Start with [TESTING_STATUS.md](TESTING_STATUS.md). Companions:
[Marlin port](https://github.com/Gadorach/MPSM-Marlin) ·
[bootloader](https://github.com/Gadorach/MPSM-Bootloader).

Native LCD/encoder UI and bounded authenticated web UI for the original ESP8266
display (26 MHz crystal, 4 MiB flash), paired with the custom Marlin UI1 motion
firmware. Drivers, protocol headers, generated font/icon/web assets and host
tests are included: no sibling checkout is needed to build or test.

## Build and test (no hardware)

Prerequisites: Python 3, CMake, host GCC/G++ and PlatformIO **6.2.0**.

```sh
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
python3 tools/create_build_secrets.py
python3 tools/create_web_secrets.py
.venv/bin/python tools/build.py
python3 tools/test.py
```

**Existing device users:** retain your current private headers/manifests; do not
generate replacement credentials or assume a newly generated key can update an
installed device. The installed printer's current credentials were copied locally
without rotation and are ignored by Git. Clone users generate their own credentials
for their own devices. Neither headers nor manifests nor binaries belong in Git.

The default build is `display_approved`; `display_v2` is an explicit recovery
baseline and `maintenance` is the separately operator-armed bootstrap environment.
`tools/build.py` uses a local TMPDIR, restricts the output directory and runs the
target ELF/image audit. Manual PlatformIO builds retain the same environments.
The unchanged approved-image guard is **491520 bytes (480 KiB)**. The build uses
ESP8266 Arduino **3.1.2**, 80 MHz CPU, DIO/40 MHz flash and the current 40 MHz HSPI
trial. There is no WPA3/SAE backport or station-driver change.

`tools/test.py` configures native ASan/UBSan UI tests, drivers, input/link tests and
synthetic updater/network/storage tests. It never touches hardware or opens a
network listener. Output goes to ignored `build/`, `.build-tmp/` and `artifacts/`.

## Source layout

- `app/`: UI controller, bounded renderer, network/storage and updater integration.
- `drivers/`: original-display HSPI/GPIO/input contracts and host driver tests.
- `common/`: shared UI1 protocol/ownership/safety snapshots.
- `lib/MPSMArduinoOTA/`: source-owned OTA fork with upstream/license/provenance.
- `web/`, `assets/`: web source and icon-generation input.
- `tests/`, `tools/`: offline verification, asset/package tools, explicit updaters.
- `docs/`: approved UI contract, design and qualification limitations.

Generated headers are included to make normal builds independent of font packages
and the old UI demo. Optional regeneration requires Pillow, DejaVu Sans fonts and
retaining `docs/NATIVE_FONT_LICENSE.md`. Historical handoff notes retain their old
paths as evidence; this README and `docs/STATUS.md` are current entry points.

## USB-led display maintenance

Use `tools/motion_relay_update.py` with `--computer-led --cold-preflight
--guard-diagnostics --carrier-diagnostics --fragment-carrier --carrier-arq`, the
exact printer by-id port, operator, idle confirmation, image and **current** private
credentials. `--handshake-only` tests actual entry plus signed BEGIN/ABORT without
image DATA. All updaters are offline unless explicitly executed. After a real
display image commit the wheel must explicitly reboot; the host does not do so.

Physical USB entry is qualified with motion capabilities223 and the actual
`UPDATE_ENTER_ACK` from the installed display. It does not activate recovery AP or
permit LAN/web maintenance entry. Existing image authentication/readback and the
physical recovery-AP Wi-Fi-code policy remain intact.

## Current status / privacy / license

See [docs/STATUS.md](docs/STATUS.md) for installed hashes and remaining work.
The keyboard viewport correction is tested source but has not been deployed;
Wi-Fi association diagnosis and explicit five-record flash credential persistence
remain pending. Startup must not automatically connect. ADC instability still
blocks heating/mechanical tests. A successful build is not full qualification.

Do not publish private headers, credential JSON, frozen binaries, chip captures or
hardware-session reports. `.gitignore` excludes them; retained evidence lives in
the private local archive. Original application code is licensed
**GPL-3.0-or-later**; third-party licenses/notices remain unchanged. Read
[LICENSING.md](LICENSING.md) and [LICENSE](LICENSE).

The optional pre-commit guard is enabled locally via
`git config core.hooksPath tools/git-hooks`; manually run
`python3 tools/audit_repository.py` before any source publication.
