# Authenticated display application updates

**Authorized data-storage addition (native milestone4):** the profile writer owns
only `[0x3F8000,0x3FA000)` within an evidence-backed erased region. See
`PROFILE_STORAGE.md`. This is a separate data writer, not a changed firmware
updater boundary: OTA/UART still preserve everything outside the first1MiB,
including that journal. No whole filesystem formatting or EEPROM use is added.

> **0.1.2 supersedes earlier timing descriptions:** production UART-ready and OTA-listening modes wait for explicit local exit, with continuing safety checks but no waiting-time expiry. Active transfers retain bounded inactivity/total deadlines. UART HELLO can choose UART from locally armed, inactive OTA maintenance, not ordinary production operation. See `DISPLAY_0.1.2_RECOVERY.md`. Prompt before any CH341 access.

Implemented in `app/update_manager.hpp/.cpp`, with an offline-first packager /
UART uploader in `tools/uart_update.py` and OTA wrapper in `tools/ota_update.py`.
This is the **ESP8266 display** updater,
not the motion MCU updater. No hardware/UART/network-target actions were taken
by this implementation agent. Hardware qualification and initial programmer
installation remain parent/operator responsibilities.

## Integration API and safety ownership

```cpp
// Normal mode: fresh motion telemetry even inside ArduinoOTA.handle().
// Explicit physical recovery: parent-controlled, bounded operator attestation.
bool poll(void* context, uint32_t now);
void reply(void* context, uint16_t seq, const char* verb, const char* payload);
mpsm::EspUpdateService updates(poll, reply, context);

// ONLY explicit local UI selection, never a remotely requested maintenance verb:
updates.beginUart(millis());
// OR updates.beginOta(millis(), showOtaInfo);

updates.feed(packet.verb, packet.payload, packet.seq, millis());
updates.tick(millis());
```

`reply` receives bounded UI1 fields; encode using
`ui1::encode(seq,verb,payload,buffer,capacity)`. `feed` returns true when the
portable manager handles an UPDATE verb; non-update verbs return false. In OTA
mode the service returns false for UART packets: the parent must reject updater
requests there, not forward them to motion. `uart()` exposes portable manager
status, byte counters and error code. `exclusive()` means maintenance owns the
link; `commitPending()` means the validated image has an RTC eboot copy command.
The service **never calls restart**. Parent may drain ACK/UI output and explicitly
schedule reboot after successful commit. ACK is not a boot-success claim.

Required parent rules:

- The poll must return false unless motion is **freshly confirmed idle**, no
  SD/host job, pause, fault or movement, and hotend/bed targets exactly zero.
  Unknown/stale state fails closed. Actual temperatures can be cooling; zero
  targets are mandatory. Define/enforce telemetry freshness in the parent.
  The only separately authorized exception is the explicit local operator
  recovery path below; it never invents an idle motion STATE.
- Normal heating, movement and print-start actions are inhibited for the entire
  maintenance session. UI entry must acquire one exclusive maintenance owner
  before calling the updater, and release it only on failure/cancellation;
  after commit it remains locked until reboot.
- UART0 GPIO1/3, **115200 8N1**. Direct USB-UART requires electrical isolation
  from motion's UART TX, correct voltage/GND and explicit named physical port.
  A motion relay must grant exclusive ownership, refrain from interpreting
  updater bytes as commands, and continue safely monitoring printer state.
  Do not attach two TX drivers to the ESP RX pin. Never auto-discover a device.
- A stale cached idle snapshot cannot authorize a whole upload. The poll must
  actually pump/check telemetry or consult an independently maintained monitor.
  ArduinoOTA's transfer loop blocks the ordinary UI loop, so this callback is
  essential. It must be bounded, must not recursively call `tick`/`cancel`, and
  must never issue a heat/motion command. UI-only state checks do not replace
  the motion MCU's independent interlocks. In explicit recovery, the documented
  operator confirmation replaces unavailable UI1 telemetry, not the motion
  MCU's own thermal/interlock protections.
- Call `cancel()` for local cancellation before commit. After successful
  `Update.end(false)` cancellation is deliberately refused: RTC copy is already
  committed. Do not resume ordinary operation then accidentally reboot later.

Failures close maintenance and discard Update state; re-entry requires a new
explicit UI action. UART inactivity is 30 seconds; total session limit is 15
minutes. OTA may await connection for the bounded 15-minute session, permitting
the operator to associate even without an LCD; once an authenticated transfer
starts, its inactivity limit is 30 seconds. Timers use unsigned subtraction and
tolerate `millis()` wraparound.

### Local recovery without a UI1 motion link or working display

Software updating must remain reachable **before initial installation** even
while the motion board still speaks the old protocol. A missing companion
motion upgrade or blank LCD is not a reason to require chip removal. Parent
implements the separately authorized physical gesture: **after normal boot**,
hold the GPIO0 knob for 12 seconds, then release to explicitly enable OTA.
Do not hold GPIO0 during reset/power-on: that selects the ROM boot strap, not
this software recovery path. The service itself does not interpret GPIOs or
activate radio at boot.

Before that gesture the operator must independently verify, through the motion
board's USB interface, that the printer is idle/no job and both heater targets
are zero. Keep it idle with targets zero throughout the update. The parent's
documented `localOperatorRecovery` flag is bounded to at most 15 minutes and is
accepted by its SafetyPoll without fabricating idle STATE telemetry. Recovery
sends **no motion commands or queries**, does not replay actions and does not
automatically reboot. No remote message can set this flag. Normal connected
OTA still requires fresh telemetry checks on every poll.

`beginOta(now, info)` and authentication are unchanged. With the intended empty
station configuration, connect the operator computer to **MPSMV2-maintenance**,
using the retained current build's private `ota_password`, then address
**192.168.4.1:8266**. AP IP/netmask are explicitly configured as 192.168.4.1/24.
The same private password authenticates ArduinoOTA; the current installed
build's `update_key_hex` signs the application package. Both remain mandatory
even during recovery. AP entry does not require a working render callback;
`OtaInfo` is optional and credentials are independently available in the private
retained JSON. The AP disappears on cancellation/error/session expiry, or after
successful commit. Parent controls the subsequent explicit reboot.

Keep `WIFI_SSID` empty in the intended recovery-capable build. A nonempty private
station configuration selects station mode instead of this fixed-address AP.
Keep credentials securely **before initial flashing** and qualify this physical
gesture/software OTA path separately; chip removal is emergency recovery only,
not the primary update procedure. This source implementation does not claim
hardware qualification.

## Images and preservation boundary

Accept only the **current build's uncompressed Arduino ESP8266 3.1.2 elf2bin
combined binary**: E9 eboot at 0, E9 application at 0x1000. The image contains
modern full-image length and CRC fields at 0x1010/0x1014. Boot has two segments;
application has five. Validator checks header mode/capacity/frequency, segment
bounds/overlap, mapped IROM, loaded IRAM entry, boot XOR, padding, exact end and
modern CRC. Modern ELF segment lengths need not be word-aligned; transport
writes are. The post-link CRC patches change app XOR, so **do not reuse the
stock-image XOR/SHA-pinned offline validator**. No stock loader fingerprint is
accepted as proof of compatibility with this build.

- Physical flash must be 4 MiB, header capacity must be 4 MiB, flash mode must
  match the currently running image. Reject gzip, app-only, zero length, stock
  containers, ROM/SLIP, assets, filesystems and full-chip images.
- Linker/SDK `FS_start - 0x40200000` must equal **0x100000**. The parent's
  `eagle.flash.4m3m.ld` layout supplies this boundary. The code checks it at
  runtime before staging, not just at compile time.
- Image size is a multiple of 16 and below 1 MiB. Actual maximum is smaller:
  `stageStart = 0x100000 - sectorRound(updateSize)` must be at least
  `sectorRound(currentSketchSize)`. Check all begin/write/end returns.
  Staging and rounded eboot copy remain in `[0,0x100000)`.
- Preserve LCD assets `[0x100000,0x200000)`, web/other data
  `[0x200000,0x3fb000)`, and configuration tail `[0x3fb000,0x400000)` from
  updater erases/copy. No SPIFFS/LittleFS mount, erase, format, U_FS update,
  EEPROM commit or raw asset upload is implemented. WiFi credential persistence
  is disabled. This is an updater-boundary guarantee, **not** proof that the
  ESP SDK never touches its system sectors during normal boot/network use.

Initial parent programmer installation may assemble a separate full 4 MiB
preservation composite. That composite is **never** input to this updater.
In-system update rewrites eboot too; there is no A/B, rollback or power-loss
guarantee. Qualified physical recovery is required before deployment.

## UART authenticated manifest and chunks

Use `docs/PROTOCOL_V1.md` framing and CRC16; these verbs are consumed by the ESP,
never motion. Requests use nonzero seq; replies echo it; seq0 is an asynchronous
error. Standard padded base64 is strict/canonical. Hex is lowercase. No secrets
appear in wire payloads, UI telemetry or logs.

| Request | Payload | Success response |
|---|---|---|
| `UPDATE_HELLO` | `1` | `UPDATE_HELLO`: `1,MPSMV2,1,<noncehex32>,48` |
| `UPDATE_BEGIN` | `MPSMV2,1,<decimal-size>,<sha256hex64>,<tag-base64>` | `UPDATE_ACK`: `UPDATE_BEGIN,0` |
| `UPDATE_DATA` | `<decimal-offset>,<bytes-base64>` | `UPDATE_ACK`: `UPDATE_DATA,<next-offset>` |
| `UPDATE_END` | `<end-tag-base64>` | `UPDATE_ACK`: `UPDATE_END,<exact-size>` |
| `UPDATE_ABORT` | `<abort-tag-base64>` | `UPDATE_ACK`: `UPDATE_ABORT,0` |

Errors use `UPDATE_ERROR` and a bounded uppercase error code. Begin authenticates
metadata but does **not** call Update.begin yet. The first DATA must contain at
least the boot header and first segment header (16 bytes); the manager validates
them before begin/write. Header/segment/CRC validation continues as data arrives.

HMAC-SHA256 uses the build key, with these exact ASCII strings, **no trailing LF**:

```text
UI1-UPDATE-BEGIN\n<noncehex32>\nMPSMV2\n1\n<size>\n<sha256hex64>
UI1-UPDATE-END\n<noncehex32>\nMPSMV2\n1\n<size>\n<sha256hex64>
UI1-UPDATE-ABORT\n<noncehex32>
```

Each HMAC is 32 bytes, encoded as standard base64 (44 characters). Begin's
board/layout/size/hash/tag payload is below 140 characters. The nonce is 16
cryptographically generated bytes per local session; repeated HELLO returns
the same session nonce. Board, layout, size and hash are authenticated together.
END has a distinct domain to prevent BEGIN-as-END replay. Chunks have framing
CRC; the authenticated full-image SHA detects modification before commit.

DATA decodes to **1..48 bytes, multiple of four**; offsets are contiguous and
implicit staging-relative offsets, not caller-selected flash addresses. The
host uses 48-byte chunks except the aligned final chunk. Cache the last accepted
chunk's sequence, offset, length and exact bytes. An exactly identical retry
returns its ACK without hashing/writing twice; different content or seq at that
offset aborts. Only the immediately last chunk is retryable. BEGIN and committed
END likewise cache their exact payload and sequence. Never pipeline requests.

END requires exact byte count, complete modern-image validation, authenticated
end manifest and matching streaming SHA-256. Embedded `Update` then reads back
staging through its verification interface, rechecks SHA/image/safety, and uses
**`Update.end(false)`**, never permissive `end(true)`. Abort is safe even at EOF:
ESP core 3.1.2 lacks public abort, and `end(false)` would commit a finished
image. The adapter deliberately invokes Update's checked overflow error/reset
path using a size greater than its reservation; no buffer is accessed/written.
This dependency must be re-audited before upgrading ESP core.

## OTA: locally enabled, authenticated, signed applications only

`beginOta(now, info)` enables the local classic-protocol `MPSMArduinoOTA` fork
with `OTA_PASSWORD`, no mDNS
advertisement and no Web UI. Local UI selection uses the normal fresh idle gate;
the separately authorized physical recovery gesture uses the bounded independent
operator confirmation above.
This is an alternative to UART, not a concurrent maintenance owner.

An OTA package is:

```text
<modern combined image> || <32-byte HMAC> || <LE32 value 32>
```

HMAC input, no trailing LF:

```text
UI1-OTA-IMAGE\nMPSMV2\n1\n<raw-image-size>\n<raw-image-sha256hex64>
```

Use classic `espota.py` with the **currently installed OTA password** and this
signed file, not the raw `.bin`, when separately authorized by the parent. Its
standard password challenge authenticates the transport; Update's installed
SHA-256/HMAC verifier authenticates the whole application and fixed board/layout
domain from flash readback before RTC commit. Unsigned uploads have no fallback.
The verifier validates the modern embedded CRC/header/segments as well.

The local fork retains the 3.1.2 Update signature interface and calls
Update.begin **before** `onStart`; begin allocates but
does not erase. `onStart` rejects non-U_FLASH, invalid size/alignment/layout,
or unsafe state before the first write. The classic API does not expose the
first incoming image bytes to this callback: OTA structural header validation
is consequently at authenticated readback before commit, unlike UART's
pre-write first-header check. All OTA staging remains bounded below 1 MiB even
for rejected authenticated uploads. Readback signature verification is mandatory.
Progress and readback callbacks poll safety; in normal mode new job/heat/stale
telemetry aborts. In recovery the parent checks its local authorization expiry
and cancellation; unavailable UI1 telemetry is not falsified or required.
The fork polls safety while waiting for data as well as after each bounded
write. Numeric-IP connection/write waits are bounded to 5 seconds, inactivity
to 30 seconds, transfer total to 15 minutes, and flush/stop to 1 second per call.
These are cooperative bounds, not hard real-time guarantees; the ESP SDK's
flash calls and motion-board independent interlocks must still be qualified.

`onEnd` sets commit-pending only; automatic ArduinoOTA reboot is disabled.
Errors/auth failures close OTA maintenance and do not reboot. Classic protocol
MD5 is not treated as cryptographic authenticity. No anti-rollback version
counter is implemented; local authorization and per-build key rotation are the
current policy.

`app/build_secrets.hpp` is parent-generated/private, with:

```cpp
#define UPDATE_KEY_HEX "<64 lowercase hex characters; 32 random bytes>"
#define OTA_PASSWORD "<random per-build password; e.g. 24 lowercase hex characters>"
#define WIFI_SSID ""      // Optional private station credentials
#define WIFI_PASSWORD ""
```

Missing secret headers/macros fail the build; no fallback key/password exists.
Invalid/zero keys or weak password provisioning disable updating. Password
sanity checks require 24..63 printable non-space ASCII characters with at least
eight distinct characters; these checks do not replace CSPRNG generation.
Do not publish that header, credentials JSON or built binaries containing the
key. UART/OTA authorization uses the key of the **currently installed build**,
not necessarily the replacement image's newly generated key. Keep old build
credentials privately until replacement succeeds.

Empty station SSID selects a maintenance AP **only on explicit local OTA
selection/recovery gesture**. AP SSID is `MPSMV2-maintenance`, IP is 192.168.4.1,
and password is the stable private per-build `OTA_PASSWORD`. An optional
`OtaInfo(context,ssid,password,address)` callback may display it directly to
the local operator; never send credentials over motion UART or logs. A blank
LCD or missing callback does not prevent AP creation. With station credentials, association is
nonblocking; info reports `connecting` without a password, and parent UI can
show localIP when connected. Cancellation/error disables the network service.

## Host commands and offline evidence

Safe local validation (no serial module import/port access):

```sh
python3 tools/uart_update.py .pio/build/display_v2/firmware.bin
```

Offline OTA packaging, using the currently installed build's private key file
(plain hex, mode0600), refuses output overwrite:

```sh
python3 tools/uart_update.py firmware.bin --key-file CURRENT.private.key \
  --ota-package replacement.signed.bin
```

The preferred OTA wrapper accepts the retained parent credentials JSON directly:

```sh
python3 tools/ota_update.py firmware.bin \
  --credentials CURRENT.build_credentials.private.json --output replacement.signed.bin
```

This defaults to **offline packaging only**. Credential JSON fields are
`update_key_hex` and `ota_password`; mode0600 is required. The signed output is
mode0600 and refuses overwrite. Host validation independently verifies the
entire signed package, including modern CRC and full SHA/HMAC. To execute only
under separate parent/operator authorization, append `--execute`,
`--host <physically-identified-ESP-IPv4>`, `--operator <operator-name>`,
`--idle-heaters-zero`, and `--local-maintenance-enabled`; use a new output file.
The latter confirmations attest independent printer checks and physical local
entry. There is no default host, discovery or DNS lookup. Optional
`--espota-script <installed-core3.1.2-tools/espota.py>` selects the local client.
The wrapper imports that client and invokes `serve(..., password, ..., FLASH)`
**in process** only after authorization; it does not put a password in command
arguments, environment variables, debug option logs or stdout. The private
temporary package prevents espota's `.signed` sidecar auto-substitution. It
never selects U_FS and never requests a reboot. No real espota/network execution
was performed by this agent; the invocation is tested using a socket-free mock.

UART execution requires **all** of `--execute`, `--key-file`, `--operator`,
`--isolated-exclusive` and an individually physically identified
`--port /dev/serial/by-id/<exact-device-id>`. There is no default port or
discovery. These flags are operator attestations, not proof of electrical
isolation. Driver libraries may briefly affect DTR/RTS on open despite initial
false values: use a verified non-resetting isolated adapter. No authorized
device execution or device action was run by this agent. Host retries reuse exactly the
same sequence/frame; ACK sequence/verb/offset must match. Failures issue a best-
effort authenticated abort and never reboot.

Offline tests:

```sh
python3 -m unittest discover -s tests -p 'update_tests.py' -v
```

20 Python tests pass, including 37 portable C++ FSM cases compiled with ASan/
UBSan and OpenSSL HMAC/SHA256. They cover modern odd-sized ELF segments, bounds,
E9/CRC, wrong board/layout/key/nonce domains, exact retries/conflicts, offsets,
malformed chunks, timeout/wraparound, abort-at-EOF, hash mismatch and no commit
on failure. Extended coverage tests credential sanity/weak password rejection,
private JSON/output permissions, offline-default OTA packaging, signature and
staged-readback tampering, explicit execution gates and in-process espota using
a socket-free mock. Another 18 Arduino-style stack cases execute the actual
vendored transfer-loop template, and 15 cases test the actual dedicated
maintenance monitor. All native tests use ASan/UBSan. Host tests use mocked
transports only. ESP8266 platform4.2.1 /
core3.1.2 cross-compilation succeeds, and an actual compiler-produced combined
binary passes both Python validation and native FSM cases. Embedded OTA callbacks and physical updating
are **not hardware-tested**; no working/power-safe update claim is made.

## Local receiver fork and dedicated maintenance candidate

`lib/MPSMArduinoOTA` is a local fork of core3.1.2 ArduinoOTA, with original source
snapshots, unchanged LGPL license and SHA-256 provenance in `SOURCES.md`. No
framework-global file was modified. The class/global callback API remains
`ArduinoOTAClass` / `ArduinoOTA`; include `MPSMArduinoOTA.h` to select it
unambiguously. `update_manager.cpp` now uses that include. **Parent must add
`lib_ignore = ArduinoOTA`** to applicable PlatformIO environments; the local
`MPSMArduinoOTA` library is discovered from `lib/`, and its manifest depends on
ESP8266WiFi. The standard `ArduinoOTA.h` compatibility shim is also provided.

Receiver corrections:

- Replace the upstream `waited--` timeout/underflow and error fallthrough with
  bounded 512-byte reads and explicit return paths. Zero reads advance a bounded
  timer; zero/short Update writes, disconnected peers and Update reset/errors
  immediately leave the loop. A reset Update object's `isFinished()==true` is
  never mistaken for successful reception.
- Account for exact declared bytes, reservation and running/error-free state.
  Only that complete case reaches `Update.end(false)` and its mandatory staged
  SHA/HMAC verification. Never call `end(true)`, and never use end as an abort
  after EOF. The existing checked-overflow abort cannot commit a partial image.
- Keep connect, inactivity, total, ACK write, flush and stop waits finite; poll
  owner safety every 50ms while waiting and after writes. Stream failure returns
  to the foreground rather than looping forever. No unconditional restart or
  automatic restart is implemented, even through the compatibility setter.
- Reject filesystem/no-password invitations, bound string/integer parsing,
  use a random authentication nonce, bind auth to the inviting peer, and expire
  auth wait state. Preserve existing SDK flash errors through the error callback.

`EspUpdateService` keeps its existing API and adds `otaErrorCode()` (transport
error enum as int, initial -1) and `otaUpdateError()` (retained Update SDK/error
byte, initial0) for the parent's GUI/status display. Neither exposes credentials.
Successful commit is recorded before sending final TCP OK, because loss of that
ACK cannot undo the already committed RTC command. A transport-success reply is
not proof of successful subsequent boot.

### Dedicated bootstrap scope and parent environment

`app/maintenance_main.cpp` is **NOT PRODUCTION UI FIRMWARE**. Installation of this
separately authorized image is the local operator arming action. It deliberately
starts the private AP at boot for at most 15 minutes, with retained credentials,
without LCD initialization/drawing, an encoder/GPIO reader, motion actions,
relay queue, background repaint, unsolicited command replay or automatic reboot.
It yields WiFi/foreground work on each loop. Normal full UI production entry
rules are not changed into an always-on radio or remote maintenance bypass.

The bootstrap safety monitor parses real UI1 STATE/JOB at1152008N1. An already
known peer receives only STATE queries every500ms. Idle, targets0 and no movement
must stay fresh within1500ms once a peer is known; peer loss/stale telemetry never
falls back to invented idle state. A known job/nonzero target/busy/movement or
malformed/nonfinite state latches refusal. If no compatible peer exists, only
the independently confirmed operator authorization embodied by this dedicated
image is used; no STATE is fabricated and **no queries/actions are sent** to the
absent/legacy peer. UART queries are suppressed during exclusive UART uploading.
Expiry is measured from bootstrap startup and cannot be extended by retries or
switching transports.

Both software transports are available, but never own Update simultaneously:
OTA starts locally armed; an authenticated UART session may be initiated by
`UPDATE_HELLO`, which selects UART and closes the waiting OTA service. BEGIN/END
still require nonce HMAC and signed metadata. In this dedicated build only, a
HELLO can also arm UART after an OTA failure, within the original15-minute
authorization. Production `feed()` does not implement that entry shortcut.
The relay must still provide explicit exclusive ownership/electrical isolation;
this bootstrap does not implement a motion relay. After commit, explicitly reset
only under parent/operator control; there is no knob reader or auto-reset here.

Parent-owned PlatformIO plan (not edited by this agent):

```ini
; Apply lib_ignore = ArduinoOTA to display_v2 too; source selects the local fork.
[env:maintenance]
extends = env:display_v2
build_src_filter = -<*> +<maintenance_main.cpp> +<update_manager.cpp>
build_flags =
  ${env:display_v2.build_flags}
  -DMPSM_MAINTENANCE_BOOTSTRAP
  -DNO_GLOBAL_MDNS
lib_ignore = ArduinoOTA
lib_deps =
```

The parent's `MPSM_MAINTENANCE_BOOTSTRAP` flag is supported as shorthand for
`MPSM_MAINTENANCE_IMAGE=1` plus `MPSM_MAINTENANCE_OPERATOR_ARMED=1`; never set
these in production. Exclude main.cpp/UI/display sources to avoid duplicate
entry points. Empty maintenance lib_deps drops the inherited SPI requirement;
the local fork and ESP8266WiFi remain detected automatically. Keep the same
4MiB/FS_start0x100000/DIO layout and unchanged private build secrets.

Verification used a separate `/tmp/opencode/mpsm-maintenance-candidate.ini`, not
the parent project config. Both the maintenance and full UI/fork candidates
cross-compile. Initial candidate artifacts (mode0600):

| Candidate | Raw bytes | Raw SHA-256 |
|---|---:|---|
| maintenance_candidate | 312832 | 6c53799c3e97c6ea3697c41658e70ee26d75b9cae3ced0e69e654eddbc2c6894 |
| display_v2_forkcheck | 361888 | 0c5937a12596d00e918c46efb09a05a0a908394e4c958a4ffc456d36e215fb7b |

Artifacts are under `/tmp/opencode/mpsm-maintenance-candidate-build/<candidate>/`:
`firmware.bin`, `firmware.elf`, and offline-verified `firmware.signed.bin`, signed
using the unchanged retained private key. The maintenance signed file is312868
bytes, SHA-256 `dbbf3574c0380da74ebaf0d6a56ca64a185cc5f22cdc580ec11c905f7f4f8836`.
The parent must recheck these against any subsequent source/build changes.
Smaller/raw-valid/signed-valid **does not guarantee acceptance by the deployed
old 0.1.0 receiver**; installing this candidate does not retroactively fix that
receiver's frozen transfer loop. Hardware boot/OTA qualification is still
separate. This implementation agent performed no device/UART/network-target
action and does not claim an observed primary-image commit or successful boot.
