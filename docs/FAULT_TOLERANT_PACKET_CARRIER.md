# Fault-tolerant updater packets (latest user policy)

The user explicitly requests ordered packet IDs and retransmission of missing
packets instead of stopping at the first lost receipt. This supersedes the older
stop-on-first-carrier-timeout policy **only for these duplicate-safe updater RAM
packets**. It does not authorize replaying ordinary printer controls, restarting
an image, clearing faults, re-entering maintenance or rebooting automatically.

## Wire format and ordering

`M995 Ppacket,frame,offset,total,HEX,CRC16` forwards a completed updater frame.
`Z` uses the same packet format for CRC validation without any UART/flash/lease.
16 raw bytes per packet; even the largest65535 IDs fit one64-byte USB command.
Packet IDs1..65535 are independent of the existing UI1 frame sequence and wrap
without zero. CRC16 covers the mode and every packet field/data byte. The original
complete UI1 CRC/update-only validation remains mandatory before UART forwarding.

The receiver holds one expected packet ID and one exact last-packet cache, reusing
the legacy178-byte frame buffer. It accepts only the expected ID/offset, emits
`CARRIER_NACK` with the expected ID/cursor for gaps, and retains its cursor. Receiving
223 then225 therefore requests224, without accepting225. Exact duplicates are
acknowledged without appending, forwarding or writing again. Reusing an ID with
different bytes is a terminal conflict, not a successful receipt.

`CARRIER_ACK` payload: `2,packet,next_packet,frame,end,total,packet_crc`.
`CARRIER_NACK`: `1,reason,expected_packet,frame,offset,total` (gap1/format2/offset3/
conflict4/whole-frame CRC5). These are **RAM receipts, not flash progress**.

`M995 Rpacket` is a tagged read-only RAM-cursor query. `CARRIER_STATE` payload:
`1,mode,expected_packet,frame,offset,total,last_packet,last_frame,last_end,last_total,last_crc`.
Modes are0=no test/update,1=active guarded relay,2=RAM-only test. No lease renewal.
`Z0` explicitly starts/resets only a cold/unlocked RAM-only test session; it cannot
enter or interrupt real maintenance. Actual Q2 bit64 advertises support (modes95
with the existing traced/PMA baseline). Old firmware is not silently assumed to
support the new carrier. Legacy D/F/V remain supported in separate sessions.

## Recovery and safety

Sender uses stop-and-wait (one outstanding packet), ACK/NACK and1-second receipt
deadlines. Missing receipt or CRC rejection causes a newline to end only the known
P/Z line, followed by a tagged cursor query. If the receiver already accepted it,
the sender recognizes its exact cached ID/frame/end/CRC and proceeds **without
resending**. Otherwise it resends the same missing packet. Six bounded retries,
with a20-second recovery budget, stay below the unchanged30-second ESP idle timeout.

Truncated prefixes`M`, `M9`, `M99`, `M995` from these carrier lines are discarded
with a NACK, never executed as printer commands. They do not abort the transport
lease. All other source/injected-command, queue, emergency, thermal, idle and job
guards remain. Unsafe/off/expired ownership is terminal: no automatic re-entry.

A complete frame is cached/acknowledged only after forwarding gates pass. Lost
final-packet ACK cannot cause a second UART forwarding. A whole-frame CRC failure
may restart bounded **RAM assembly** of that frame because nothing was forwarded;
it never restarts flash/image admission. Image authentication, CRC/SHA/readback,
boot/options boundaries, explicit post-display-commit wheel reboot remain unchanged.

## Evidence and qualification

Actual C++ receiver/relay tests cover223→225→224, duplicates including final,
CRC/wrap/bounds, read-only no-forward behavior and partial-prefix no-execution.
Host fault injection covers lost packets, lost ACKs, truncated lines, CRC failures,
short writes and persistent-loss bounded termination. Initial build added40 bytes
RAM (11620 total); final image audit/freeze remains required.

`stress_carrier_validation.py --carrier-arq --usb-evidence` distinguishes
**physical wire loss** from **successful logical delivery**. Expected wire hashes
include retransmissions and can differ when a packet was dropped. Logical success
still requires every ordered/CRC frame receipt, matching actual RX/dequeue/parser
stages, unchanged initialization and guards. Report recovered/retransmitted counts;
do not claim the underlying MCU byte-loss defect disappeared.

The further HAL receive-retirement experiment is paused/opt-in only, not bundled
with this qualification. Existing NULL-arm, single-bank and volatile-PMA corrections
are retained. ARQ motion6ba402 is now installed with verified app/boot/options/UID
proof and one RUN;118936 bytes/RAM11620. Real2048-frame synthetic qualification is
passed:2048 frames/12928 receipts/765188 exact wire bytes, guards clear. No loss
occurred in that run, so real retransmission is now being qualified with explicit
synthetic-only drop/truncation/gap/badCRC/lostACK hooks:all five recovered on hardware,
2048/2048 completed,4 retransmissions +1 cursor-based lostACK recovery, guards clear.
An additional12000-frame/full-image-sized test passed85047 logical packets, all6
injected faults including lostACK65535 and packet-ID wrap, plus one genuine44-byte
MCU loss recovered automatically. Guards stayed clear; no image/UART/actuators in
qualification. Hook use for real forwarding is rejected.
User confirmed local UART entry and approved installing the frozen display2a149;
that guarded real transfer is now active. Bootloader e74 remains untouched. Display
commit/boot/new-credential ownership are not yet verified; explicit reboot remains.
ADC/actuator work stays blocked. No image transfer is justified solely by host tests.
