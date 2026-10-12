# Shared contract snapshots

To keep exactly three independently buildable repositories, the original shared
`common/` headers and eight host UI1 codec/transport helpers are checked in to both
motion and display repositories. No symlink, submodule or parent-directory build
dependency is used. `SHARED_SOURCES.json` records their reviewed SHA256 values.

Run `python3 tools/check_shared_sources.py` to verify this checkout, or append
`--companion /path/to/other-repo` to also check byte equality. The companion is
optional and is never required by a normal standalone build/test.

When intentionally changing a shared contract/helper, review the paired behavior,
update both snapshots and both manifests, and rerun their tests. Do not silently
change the other checkout or regenerate credentials. No additional license grant
is introduced by vendoring; preserve file-level notices and repository licensing.
