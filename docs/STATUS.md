# Current baseline and remaining work — 2026-10-12

- Installed display: Net40 `MPSM-UI1-0.2.17-net40`, 491184 bytes/RAM66668;
  SHA256 `df5f2628b94b8a9cbe89216a8b0742a3a01b7c5b2a9552c00fb0f4cea6ea7bb3`.
- Installed motion: U1/ARQ capabilities223;
  SHA256 `94aa2390291e88fd452aef1e67c88d9459b4cd8b09d6795c528db5cbe301e6f1`.
- Installed 8 KiB loader:
  SHA256 `e74fad4e0c7b0110995deab58bdb6558a77f26df9264d52232296523b454e034`.
- Native USB-triggered UART maintenance entry, real ESP acknowledgment, signed
  BEGIN/ABORT with zero DATA, relay release and follow-up idle/cold/guard0 passed.
- This repository migration performs **no hardware operations**. Fresh output
  binaries are not automatically installed and may have different hashes.

Pending: explicit five-record flash credentials with preservation/readback/size
tests; source-tested keyboard viewport fix deployment; Wi-Fi diagnosis (confirmed
station reaches authentication without recorded association/WPA completion;
reported antenna scratch is a possible, unproved RF issue); remaining SD/import,
memory/endurance/power-loss and thermal/mechanical qualification. No WPA3 or SDK
radio modifications. No boot auto-connect. Do not raise the 491520-byte guard.

Physical evidence and current private credentials remain in the preserved local
handoff archive and ignored local files, not repository history. Historical
`ACTIVE_IMPLEMENTATION_HANDOFF.md` is a chronological ledger with pre-split paths;
use this status page and root README for current navigation.
