# MPSM UI1 wire contract

Default replacement link: ESP UART0 GPIO1/3, **115200 8N1**, dedicated motion
LCD UART. Requires the new companion Marlin bridge; old Malyan is not presumed
compatible. No Web UI is required. No action is generated automatically on boot.

Wire line: `UI1|seq|verb|payload|HHHH\n`. Maximum line (including LF)192 bytes.
seq decimal0..65535. verb uppercase ASCII/underscore, 1..20 characters.
payload printable ASCII, at most140 characters; no raw `|`, CR/LF or control.
HHHH is uppercase hexadecimal CRC16-CCITT-FALSE (poly1021, initFFFF, no xor),
computed over `UI1|seq|verb|payload` (not the final separator/CRC/LF).
Comma-separated payload arguments; text arguments percent-encode `%,|,comma`
and controls as uppercase `%HH`. Reject malformed fields/overflow/nonfinite
numeric values. Sequence0 is unsolicited telemetry; replies echo request seq.

Requests/replies:

| Request | Payload | Response |
|---|---|---|
| HELLO | 1 | CAPS |
| INFO | empty | INFO |
| STATE | empty | STATE |
| HOME | A or X/Y/Z | ACK or ERROR |
| JOG | X/Y/Z/E,signed-mm | ACK or ERROR |
| BABYSTEP | X/Y/Z,signed-mm | ACK or ERROR |
| TRAM | corner-index0..3 | ACK or ERROR |
| TEMP | E/B,target-celsius | ACK or ERROR |
| FEED | percent | ACK or ERROR |
| LIST | page0-based | FILE lines followed by LIST_END |
| CD | UP or ROOT | ACK or ERROR |
| PSTART | motion-file-index,list-generation | ACK or ERROR |
| JOB | empty | JOB |
| FAN | 0,requested-percent0..100 | ACK or ERROR |
| PSTOP | empty | ACK or ERROR |
| PAUSE / RESUME | empty | ACK or ERROR |

CAPS: `1,mask,xmax,ymax,zmax,minextrude,maxhotend,maxbed`. Capability bits:
state1, jog2, truebabystep4, tram8, revision16, SD32, temperature64, print128,
fan256. INFO: percent-encoded revision (bounded140).
FILE: `index,isdir,generation,escaped-name`; LIST_END: `page,total,generation`.
Nonzero16-bit generation changes for each listing request. PSTART must match
the current listing generation and a cached displayed short filename/type;
reject changed/reordered entries rather than printing a stale index.
JOB: `escaped-name,total-bytes,read-position`.
FANS: `requested-percent,effective-percent` for the confirmed combined PB8 fan.
Thermostatic floor40% (raw102/255) at >=50°C; higher slicer/UI requests win.
Requested0 is not physicalOFF while hot. Chassis fan is independently always
powered, not GPIO PB3 controlled. No fan-index1 command is supported.
STATE: `state,progress,elapsed,hot,hotTarget,bed,bedTarget,x,y,z,e,homed,moving`.
state idle0/printing1/paused2/fault3. homed maskX1Y2Z4. ACK payload identifies
the accepted verb only; it is **not** proof of completion. ERROR: `code,text`.

Safety: request only capabilities/info/state automatically; never restore heat,
move, home or print state. Reject manual XYZ/home/tram while printing; require
axes homed for ordinary moves and true babysteps. Guard cold E moves and targets
against actual thermal limits. Babysteps permitted printing/idle only if enabled
and homed. Tram lifts Z5, moves to inset15 corners of actual bed, then lowers to
paper height0.20 asynchronously, without changing G90/G91/extrusion modes.

One pending UI action at a time. No automatic retries of non-idempotent actions.
Motion caches the most recent accepted request seq+content fingerprint so an
exact duplicate can return ACK without repeating the action; conflicting reuse
is an error. No claimed A/B or power-loss safety. Motion upload/flashing is not
authorized by the display Winbond flash request.

UART firmware update verbs reserved for ESP, not motion: UPDATE_HELLO,
UPDATE_BEGIN, UPDATE_DATA, UPDATE_END, UPDATE_ABORT. Their authenticated manifest
and chunk contract is defined by the update implementation. They are accepted
only in an explicit locally enabled maintenance state, never during printing
or a heating job. Normal motion packets and firmware-update bytes have one
explicit UART owner. OTA must authenticate and enforce the same idle-state gate.

## Optional controls-v2 capabilities (source candidate, 2026-10-10)

The opt-in `STM32F070CB_malyan_ui2` build retains all v1 payloads and advertises
additional capability bits defined once in `common/controls_v2.hpp`:

| Bit | Meaning |
|---|---|
| 512 | Validation-atomic paired heater targets, `TEMP_PAIR` |
| 1024 | E0 flow control, `FLOW` |
| 2048 | Axis-specific homed/trusted gating for ordinary XYZ `JOG` |
| 4096 | Read-only actual configured feed/flow percentages, `RATES` |
| 8192 | E `JOG` is nominal unscaled filament mm, independent of flow/volumetric factor |

Full supported mask with the existing combined fan is **16383** (16127 without
the fan). No probe, motor configuration, persistent settings, file writer/delete,
PID command or authenticated firmware update capability is implied by these bits.
Clients must test each bit, not infer features from a version/name or guessed mask.
Older bridges are never sent these mutations as a two-request fallback.

| Request | Payload | Reply |
|---|---|---|
| TEMP_PAIR | integer-nozzle-target,integer-bed-target | ACK/ERROR; STATE after acceptance |
| FLOW | integer-E0-percent,10..200 | ACK/ERROR; RATES after acceptance |
| RATES | empty | RATES: feed-percent,flow-percent |

Both heater targets are validated before either setter is called, including the
controller's reported limits and conservative 260/100C ceilings. Homing/bridge
operations, idle queued host work, PID ownership and a latched fan fault refuse
the pair without partial changes. This is validation atomicity in one handler,
not physically simultaneous PWM switching or a power-loss transaction.

Reported rates are bounded nonnegative integers; host-set rates outside the UI's
editable range are reported truthfully rather than replaced with 100. The client
does not assign the requested rate optimistically on ACK. Fresh rates are required
before opening new rate controls on a rates-capable peer; pending drafts survive
new reports. Legacy FEED-only peers retain the explicit-new-target interface.

Per-axis readiness never marks an unhomed axis trusted, disables software endstops,
permits relative-home overrides or relaxes XYZ trust for print/tramming/babystep.
Nonfinite runtime positions/limits fail closed before a JOG is admitted.

The new E JOG path owns one idle planner block: it temporarily sets the block's
E factor to 1, buffers the requested nominal filament-mm displacement, then restores
the factor before replying. M221, volumetric mode, G90/G91, M82/M83 and coordinate
origins are not reset. Tests prove factor restoration and no duplicate E movement;
actual extrusion distance/step calibration still requires physical qualification.
A peer advertising FLOW without RawEJog cannot enable manual E through this client.

`STATE.moving` remains a coarse unavailable/busy flag (already covering queued
work). On controls-v2 it also covers the actual M303 execution scope. Targets zero
are not proof that PID PWM is off. A scope guard holds PID ownership across early
returns, errors and the final PID_DONE callback, releasing when the function exits.
Mutations return PID_BUSY and M995 relay entry fails while owned. This does
**not** implement UI1 PID start/abort/results; that remains a separate milestone.

## Completion-aware extrusion session (milestone 3, source only)

Capability **16384** adds a bounded extrusion lease; the full current mask is
32767 (32511 without the fan). Constants/validation live in
`common/extruder_session.hpp`. Older peers cannot enable load/unload sequences.

| Request | Payload | Response |
|---|---|---|
| E_LIMITS | empty | E_LIMITS: `1,actual-E-max-feed-mm/s,20` |
| E_BEGIN | fresh32-lowerhex-token | ACK/ERROR, E_STATUS |
| E_MOVE | token,nonzero-segment-ordinal,signed-mm,requested-mm/s | ACK/ERROR, E_STATUS |
| E_STATUS | token,segment-ordinal | E_STATUS |
| E_CANCEL | token | ACK/ERROR, E_STATUS |
| E_END | token | ACK/ERROR, E_STATUS |

E_STATUS: `token,ordinal,result,effective-mm/s,lease-held`. Result codes are
unknown0, ready1, running2, done3, cancelling4, cancelled5, failed6, closed7.
Only the current token/ordinal can produce a known receipt. Queries do not renew
the lease; a lost/reset/overwritten record returns unknown, not success. Fresh
128-bit client intents come from the existing ESP SDK random API. Tokens are
correlation identities, **not authentication**. No zero/counter fallback is used.

Admission requires fresh idle/hot extrusion conditions and no file/queued work.
The controller holds ownership between segments. Other UI1 mutations are refused;
native G-code dispatch permits read-only M105/M114/M115/M119/M27/M503 and explicit
M108/M112/M410 safety exceptions. Prohibited queued commands are refused, not
deferred for later execution. A normal UI restart/unknown outcome never resumes
the extrusion sequence automatically.

Each E_MOVE is0.1..20 nominal filament mm with requested speed0.1..100mm/s.
The real planner E limit caps effective execution speed, without modifying M203.
Durations over60seconds and unrepresentable/insufficiently precise coordinates
are rejected. The existing unscaled-E block semantics preserve flow/volumetric
settings. ACK means accepted only. Done requires planner drain **and matching
emitted E-step counter endpoint**. This is not proof of mechanical filament travel
or absence of skipped steps. Quickstop/kill, faults, cold extrusion, ownership
takeover or mismatched counts fail the operation rather than reporting Done.

Idle lease expiry is30seconds; segment supervision is65seconds. On Cancel, the
current bounded block finishes before a Cancelled receipt; no next block is sent
and motion is never undone. A safety interrupt can stop it sooner and reports
Failed instead. A segment received twice with the same identity/parameters cannot
move twice; changed parameters/ordinal/owner are refused. The retained latest
receipt is bounded RAM, not a durable execution history or power-loss rollback.

The UI requires matched ACK plus completion, does not assign progress on ACK,
and performs read-only status reconciliation. Transport uncertainty remains
sticky: even a later Done receipt does not automatically continue the sequence.
Release/cancel/inspection are explicit operator actions. No command is resent
automatically after an ambiguous write or missing ACK. Cold starts do not heat,
home, create a lease or replay a previous operation.

## Optional authoritative job guard (capability32768)

No existing v1 payload changes. Full mask with fan65535, without fan65279.
See `JOB_GUARD.md` for event hooks, expiry, reboot challenges and limitations.

| Request | Payload | Response |
|---|---|---|
| JOB_GUARD | fresh32-lowerhex-client-value | JOB_REKEY echo on unbound/new client, otherwise JOB_GUARD |
| JOB_BIND | echoed-challenge,new-fresh32-lowerhex-client | JOB_GUARD or ERROR |
| PSTOP_G | bound-client,nonzero-uint32-job-epoch | ACK/ERROR; motion-SD owner only |
| ZSTEP_G | bound-client,nonzero-uint32-job-epoch,signed-mm | ACK/ERROR; existing babystep limits |

JOB_GUARD telemetry is `client,epoch,state,media-owner,stopping-or-changing`;
state uses the existing0..3 enum. Pauses/resumes preserve identity, but stop/reset,
open/replacement/start/end/media changes invalidate it. Epoch saturates fail-closed.
Every new MCU binding first challenges the ESP to generate a second fresh client
value, so even a fast lost-BOOT restart cannot accept the old epoch+binding pair.
Queries/identical binding retries are read-only; guarded mutations never retry
automatically. Tokens are not authentication; acceptance is not physical completion.

## Extended feature negotiation / bounded preflight (controls-v5)

The original16-bit word and existing payloads remain unchanged. FEATURES with an
empty request returns `1,mask`: bit1=FileRead, bit2=TaggedLaunch. Unknown versions /
unadvertised operations stay disabled. F_READ is a read-only query with
`token,index,generation,offset`; F_DATA echoes `token,offset,total,hex` for up to32bytes.
Reads use a separate handle only during idle/no-active-file/exclusive-safe conditions.

PSTART_T adds `token,index,generation` to the existing one-use generation-bound
G-code selection rules. JOB_TAG accompanies unchanged JOB_GUARD telemetry with
`bound-client,epoch,file-token` (empty when absent/pending/unsafe). It is correlation
for pre-launch metadata, not cryptographic authentication or physical completion.
The client waits for actual printing/paused STATE and final matching job identity;
the media-start/timer-reset transient is not an attachment epoch. Replacement,
reboot/unknown binding, stop or ownership loss disables the old cache. Raw3MF /
archive / firmware binaries are not print inputs. See `PRINT_METADATA.md`.

User correction: fast extrusion targets now use fresh firmware E limits, slow
5/10mm/s bounds are capped too, and wire precision is floored. The old requested
100mm/s stage policy is superseded; the parser's compatibility ceiling does not
claim hotend capability or authorize raising M203.

## Guided controls (explicit LTO profile feature bits4/8)

MOTION_CFG returns `1,revision,stepsXYZE,maxFeedXYZE,maxAccelXYZE`; MOTOR_SET takes
`fresh-token,expected-revision,field0..11,value`. Motion refreshes the revision
against actual planner settings before apply. Steps are bounded, XYZ geometric
changes invalidate homed/trusted state, feed/acceleration increases are refused,
and no persistence/coordinate/mode reset is implied by ACK.

PID_START takes `fresh-token,E-or-B,target`. PID_STATUS token returns
`token,result,heater,target,actual-cycle,P,I,D,lease`. Result codes: unknown0,
pending1, running2, measured-done3, cancelled4, failed5, closed6. PID_CANCEL,
PID_APPLY and PID_END take only that token. Cooldown requires both actual readings
≤35°C and targets off. Tuning is deferred/reentrant for abort/status, uses the real
core with auto-apply disabled, and only its successful measured-gain branch creates
a Done result. Apply is separate, explicit, RAM-only; no M500/flash/option operation.
See `GUIDED_CONTROLS.md` for ownership, timeouts, abort and no-replay rules.
