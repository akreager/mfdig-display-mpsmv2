# UI/motion bridge v1 initial proposal (superseded)

The user authorized choosing a cleaner interface. This initial Malyan extension
proposal is retained for history only; implement `PROTOCOL_V1.md` instead.

This extension supplements existing Malyan high-bit-tagged brace messages. It is
not implemented by an unmodified stock/legacy motion parser. No automatic heat,
move, print or mode-change actions occur on connection. Values use slash separators
(not colon/comma, which the legacy framing grammar cannot carry).

ESP -> motion, key `UI`:

| Value | Meaning |
|---|---|
| `Q` | Capabilities and geometry/thermal limits query |
| `S` | State/position/homing query |
| `I` | Firmware revision query |
| `H/A`, `H/X`, `H/Y`, `H/Z` | Home all or one axis |
| `J/X/+1.00`, similarly Y/Z/E | Relative jog in millimeters, explicit signed finite amount |
| `B/Z/+0.01`, similarly X/Y | True babystep in mm; requires configured babystepping capability |
| `L/0` .. `L/3` | Assisted screw-leveling corner; safe lift, XY, then paper height; not during a job |

Motion -> ESP:

- `UC:1/mask/xsize/ysize/zmax/minextrude/maxhotend/maxbed`
- `UP:x/y/z/e` positions in millimeters, decimal.
- `UH:homedmask` (X1, Y2, Z4).
- `US:state/progress/elapsed_seconds/moving` (idle0, printing1, paused2, fault3).
- `UV:firmware-revision` (printable, bounded; slash allowed).
- `UA:action` acceptance only, **never physical completion**.
- `UE:error/message` refusal/error; printable and bounded.

Capability bits: position/homing state1; native relative jog2; true babystep4;
corner-tram8; identity16. Normal temperature, SD, print and feedrate operations
remain the confirmed existing Malyan commands. Query-only UI boot may also use
V:0, S:I and B:0; no automatic heating, homing, travel or print-start.

Motion side must reject unsupported/nonfinite/out-of-range requests, dangerous
busy/printing changes, cold E moves, and unknown/unhomed XYZ moves. Babystepping
may be used printing or idle, but only with the required axes homed. Do not fake
babystepping by an ordinary jog. Tram points derive from the actual bed geometry
and are performed asynchronously without altering global G90/G91/extrusion modes.
UI checks state/capability freshness and requires deliberate confirmations for
homing, print start/stop, heating, filament actions and beginning screw leveling.

Legacy mode without `UC` exposes only supported actions and explicitly labels
missing capabilities. Flashing the ESP cannot enable a motion-MCU feature that
is absent from its installed firmware. Motion binary installation requires
separate authorization; this task authorizes only the Winbond display flash.
