# Native networking and minimal web UI

This is ESP8266 C++ firmware integration, **not** the Python/Node display demo.
No hardware/radio/device write or deployment occurred while implementing it.
Current source revision: **MPSM-UI1-0.2.7-stage8**. It remains a partial,
unqualified build. Milestone6 job/risk contracts and latest evidence: `JOB_GUARD.md`.
Milestone7 local storage recovery/current build evidence: `PROFILE_STORAGE.md`.
Storage recovery/restoration is not exposed by HTTP. Milestone8 cached metadata/
monochrome preview Overview and the remaining remote-ingestion limits are in
`PRINT_METADATA.md`. All incomplete items remain tracked in `IMPLEMENTATION_BACKLOG.md`.

## Local network setup and ownership

Normal boot still disables Wi-Fi. There is no automatic connection or restored
radio state. Use Settings → Wi-Fi Setup on the display: asynchronous scan, separate
results, hidden SSID/password entry, saved networks, explicit Connect, review and
disconnect. Scanning/connecting have bounded10/20second deadlines and cancellation.
Failure/link loss requires explicit retry; SDK auto-connect/reconnect is disabled.

At most five successful SSID/password records live in **RAM only**, replacing
the least-recently-successfully-used sixth network. Deletion clears saved/draft
password data without disconnecting the current link. Changing an SSID clears
the old draft password so it is not inadvertently sent to a different network.
Passwords are masked in native entry, never put in status/HTTP/profile records or
request logs. The keyboard/SSID intake currently supports English printable ASCII;
Unicode/locale extensions are pending. WEP/unsupported scan reports cannot connect.

DHCP is default. Primary/secondary DNS are editable RAM connection policy, with
strict IPv4 validation. ESP core3.1.2 config() ignores DNS arguments on its DHCP
early-return path, so the adapter applies manual DNS after the actual DHCP bind
and renewals. DNS edits apply on the next explicit connection, not via hidden
disconnect/reconnect. Normal SDK RF/configuration activity may touch its own
system sectors; the application's Wi-Fi credential persistence remains disabled.

The normal HTTP listener is enabled only after an explicitly requested station
connection. mDNS advertises **mpsm.local** only if initialization succeeds. The
display reports actual station IP and listener availability; no fake Ready label.
Network scan/disconnect stops ordinary HTTP access. Before locally enabled OTA,
UART or independent recovery maintenance, the normal server/network is suspended;
the updater alone owns its AP/radio. Exiting does **not** silently reconnect.

## Authentication and limits

`tools/create_web_secrets.py` creates a separate96-bit private password, default
username **operator**, in `app/web_secrets.hpp` and `web_credentials.private.json`.
Existing update credentials are neither changed nor reused. Values are never
printed by the generator, returned in status or included in web assets. Keep these
private files and binaries out of public source archives. The display's local
Web Access page shows the login deliberately; the retained JSON is another way
to obtain it. The public `reprap` mock password is never a firmware web credential.

This initial server uses **HTTP Basic on a trusted LAN**, not TLS or Internet-safe
authentication. Do not port-forward it. A separately secured LAN/TLS reverse proxy
is a future deployment option, not an ESP TLS-memory qualification. An open Wi-Fi
network does not protect HTTP credentials against on-path observation.

All routes require Basic authentication, including gzip assets, state and session.
Host is limited to the actual station IP or mpsm.local, optionally :80. Foreign
Origin is rejected and no wildcard CORS is sent. POST additionally requires the
exact same Origin and a128-bit random CSRF token generated per listener lifetime.
There is no credential/query-string logging, filesystem upload, arbitrary G-code,
remote maintenance entry, reboot, flash address or bootloader-write route.

The custom socket parser caps headers at1024bytes and bodies at192bytes **before
allocation/dispatch**; it does not use an unbounded framework POST-body parser.
Duplicate/empty recognized headers, bad framing/control bytes, chunking, oversized
lengths and wrong content type are rejected. One connection is serviced with
256-byte RX /512-byte TX cooperative budgets and an absolute5second deadline;
additional clients are closed. Responses are bounded2048-byte buffers. Asset
bytes stay in flash and are sent incrementally. A12KiB startup and8KiB running
free-heap guard can refuse/suspend the listener; the display reports that state.
These guards are not a denial-of-service or runtime-heap qualification guarantee.

## Shared command/state layer

`remote_api.*` delegates to the **same UiController → Application::submit →
BridgeClient** as native menus; no second UART sender or independently imported
browser model exists. HTTP202 means accepted for dispatch, not physical completion.
All command safety/capability/pending/exclusive gates are rechecked by the owner.
Recent sixteen-hex request IDs cache four exact bodies for five minutes; conflicting
reuse rejects. This is bounded recent deduplication, not unlimited exactly-once
history. Browser mutations are never automatically retried, especially after
ambiguous transport. Every deliberate new action uses a fresh browser random ID.

Implemented web actions: individual/paired heater targets, current-preset preheat
bound to the same ID/library revision, reported print/flow/fan settings, ordinary
bounded home/jog/extrude, Pause/Resume, confirmed job-scoped motion-SD Stop,
warning-gated job-scoped live Z and cached generation-bound SD navigation / launch.
New capability-dependent actions remain disabled on old motion firmware.
Web listing cannot replace the page while the display is browsing Files; stale
browser generation/index pairs are rejected. No listing runs during active print.

**Explicitly pending/disabled:** file upload/delete/global sort/date, complete remote
preflight/PNG/ZIP ingestion, remote profile CRUD, native calibration/PID workflow and firmware
transfer/activation. Overview can consume an LCD-tagged job's already cached preview/
slicer estimate; it performs no SD reread. Remote Stop never falls back to legacy empty PSTOP or
an observed filename epoch. Host-streamed jobs must still be stopped by their host.
UPDATE.BIN remains a boot-active motion trigger, never “inert staging.” No unsupported
feature is simulated as success by this firmware server.

GET `/api/state` returns bounded reported values/capabilities/permissions, active
profile and firmware/network info, never credentials. Stale temperatures/positions
and unknown rates are null, not guessed values. GET `/api/files` returns the current
page only. GET `/api/session` exposes CSRF only after auth. POST `/api/command`
accepts a bounded URL-encoded whitelist, with X-CSRF-Token and X-Request-ID headers.
POST `/api/approval` uses the same auth/Origin/CSRF admission, and returns a bounded
current-job Stop/live-Z ticket; expiry and confirmation rules are in `JOB_GUARD.md`.

## Frontend and archived milestone-5 evidence

Overview / Controls / Files / Settings are mobile-friendly, with light/dark themes,
dirty-input preservation, one-second state polling and changed-job metadata shown
only when fresh. No remote GUI does its own motion simulation. Deferred controls
are clearly disabled; ETA is not guessed from size. `web/native.html` compresses
with no framework/CDN/font dependencies; rebuild with
`tools/package_native_web.py`. Exact manifest: `artifacts/native_web_assets.json`.

Five C++ suites pass ASan/UBSan, including native scan/password entry/connect,
RAM LRU/deletion/DNS/timeouts/no reconnect, header/body/auth/Host/Origin/CSRF,
one-owner command/deduplication/pending/stale/unsupported gates and credential
exclusion. Host browser checks cover eight page/width combinations at390/320px,
with no horizontal overflow, and real native-parser/API Pause state transition.
The host adapter uses **public test-only review / host-only** credentials and fake
telemetry; it cannot connect a radio, device, motion UART or flash programmer.
It is not production authentication/ESP socket or physical evidence.

The native build is **416688bytes**, static RAM **60240/81920bytes**; SHA256
`fdc582761fe20eab5aa09781b90f5c97cd732da0e8518c141471e58bcf9324e8`.
`artifacts/display_validation_fdc582761fe2.json` validates image/ISR/preservation
and flash-resident web/icon assets. **Live Wi-Fi/socket heap, watchdog latency,
scan cancellation, DHCP/DNS/mDNS and concurrent interaction remain physically
unqualified.** Static build headroom alone is not sufficient for deployment,
especially before adding an8KiB print-preview cache. Motion flash remains tight
at3208bytes free; this milestone does not enlarge its image or change the bootloader.

The figures/tests above retain milestone5 history. Current images/assets and
additional guarded-control tests are recorded in `JOB_GUARD.md`; milestone6
motion application headroom is1960bytes. The bootloader is still unchanged.

Cancelled scans have deferred SDK-result cleanup, including during maintenance,
without changing updater radio ownership. A new scan/connect is refused until
the old SDK scan finishes; it is never mistaken for a new successful request.
