# Next implementation gate — motion-owned file sessions

This is a proposed source contract, **not implemented or negotiated yet**. Current
source stage11 shared preflight does not qualify upload/delete/global date sorting
or exclusion of native file mutation across all SD reads.

## Read/preflight/launch owner

- New negotiated FileOwner bit64, ordinary/guided old feature masks unchanged
  until the actual implementation exists and fits the app slot.
- F_BEGIN(fresh128-bit token,index,generation) validates the actual listed entry and
  opens one bounded separate MediaFile handle. Freeze shortname, workdir cluster,
  size and available FAT creation/modification identity. Never use the printer's
  active file handle or change coordinate/extrusion modes.
- F_STATUS(token) returns ownership/result/size; heartbeat≤5s and absolute lease
  bound. F_READ must use the same token/selection/handle and offsets≤size,32bytes.
- Native host mutations/SD writers, ordinary UI actions, update/PID/E admissions
  and other file owners stay excluded throughout read **and review** waits. Reads
  may report state/settings/identity, never activate a boot update. Emergencies
  remain reachable; media removal/read fault/lease loss close the handle.
- F_START(token) validates stopped/trusted/capability gates, frozen actual entry
  and complete preflight; consumes the owner, tags the launched job with the same
  cache token. No filename-only cache acceptance or automatic launch on Ready.
- F_END(token) releases without launch/write. Lost ACK/session takeover remains
  unknown; never silently open a replacement owner or resume reads/mutations.
- Application controller owns the session. LCD/web share one PrintCache/broker;
  every command still routes UiController→Application→BridgeClient. No web sender.

## Upload/delete and motion updates

- Separate fresh token/ordinal write receipts, expected size/hash, exclusive SD
  owner, bounded32byte wire chunks and idempotent exact repeats only.
- Inert staged temporary file under an explicit namespace, O_EXCL/no overwrites,
  atomicity/power-cut limits documented; partial files must not be listed/printed.
- Validate file identity before delete acceptance; generation alone is insufficient
  across host writes. Do not broaden a confirmed deletion on refreshed listings.
- Initial writer must honestly expose its 8.3-name limit; current LFN_WRITE=0.
  Preserve untouched card/files and measured RAM/flash margins; no formatting.
- G-code/host-normalized already-sliced3MF imports only; never raw archives to
  interpreter, no slicing on ESP/motion, no arbitrary remote G-code endpoint.
- Motion image staging is separate from printable uploads. Root UPDATE.BIN is
  active; stage inertly, validate target/vectors/CRC/hash and require **local**
  activation. Detect/resolve UPDATE.CUR collisions before any activation mutation.
  Never expose boot/options addresses or remote M997/maintenance bypass.

Acceptance: strict source/actual-bridge variants, malformed/stale/token/lease/
replacement/media-removal/unknown tests, full cross-build/slot/RAM audit and SD
hardware receipts. Host mocks and browser screenshots are not physical SD proof.
