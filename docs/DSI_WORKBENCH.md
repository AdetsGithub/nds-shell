# DSi workbench

The workbench is a collection of small terminal tools with ordinary file input
and output. Keep storage, launch policy, terminal presentation and network
probes separate. The native SD filesystem remains accessible from the shell.

## Work sequence

1. Collect a metadata-only native SD inventory before moving files. Preserve
   loader paths, game/save relationships, and a reversible migration journal.
2. Group games, homebrew, documents and tool outputs by purpose. Keep private
   agent configuration and immutable development releases separate.
3. Expand filesystem commands and launch selected games/homebrew locally.
4. Add useful security field tools: file integrity manifests and comparisons,
   binary inspection, and explicit-target network diagnostics. Use the DSi's
   portable, dual-screen interface for a compact field notebook and dashboard.
5. Test portable logic natively, build the production ROM, then verify SD and
   radio behavior on the physical DSi. Commit each coherent change.

## Inventory

In the development edition, the named `inventory` test writes metadata only to
`sd:/DSiDev/work/results/inventory.jsonl`. Each JSON line contains a full path,
type, and regular-file size. No file contents are read. Traversal never follows
symlinks, has entry/depth limits, and returns an error instead of claiming a
partial report is complete. The host retrieves the report with `scripts/dsidev
get results/inventory.jsonl local/inventory.jsonl`.

This diagnostic is intentionally read-only. Remote deployment continues to be
restricted to its existing workspace. Filesystem migration needs a separate,
reviewable plan based on the actual inventory.

## Native SD layout, migration 001

| Location | Purpose |
| --- | --- |
| `NDS/` and `NDS/saves/` | Existing DS games and their saves |
| `GBA/` | Existing GBA games and adjacent saves |
| `apps/DSiSSH/`, `apps/DSiWiFi/`, `apps/nds-shell/` | Stable homebrew ROMs |
| `archive/nds-shell/` | Original baseline ROM |
| `archive/development/` | Earlier probe artifacts |
| `Workbench/notes/`, `reports/`, `manifests/` | Field notes and security-tool output |
| `Workbench/migrations/` | Immutable path and SHA-256 receipts for moves |
| `DSiDev/work/apps/` | Immutable wireless development releases |
| `DSiSSH/`, `DSiWiFi/` | Existing per-application configuration and data |

`BOOT.NDS`, `_nds/`, `_gba/`, `private/`, `UNLAUNCH.DSI` and
`NDS/dsidev-launcher.nds` retain their existing paths. Games and saves are not
split apart. OS metadata and trash are retained; this migration does not purge
anything.

The development test `organize` runs only the five moves listed in
`src/WorkbenchLayout.cpp`. Each receipt records the original relative path,
destination, and SHA-256 before the rename. A retry verifies the destination
against that receipt; a collision or changed file stops the migration. Individual
moves are resumable, so a later failure can leave earlier moves complete. To
roll back, move each verified destination to the original path in its receipt,
refusing any existing original. Keep the receipts as the audit trail.

`sha256sum <files...>` uses bounded buffers and services development networking
between chunks. It prints conventional SHA-256 lines suitable for redirection
into a manifest. Filenames containing backslashes or newlines use escaped output.

## Binary triage

The portable implementation in `BinaryTools.cpp` has no console or radio
coupling. Command wrappers supply the shell streams and a cooperative service
hook. This keeps file parsing reusable in native tests and future UI views.

- `hexdump [-n bytes] file`: offset, hexadecimal bytes and printable ASCII;
  defaults to the first 256 bytes to fit small-screen inspection. `-n` is decimal.
- `strings [-n minimum] file`: printable ASCII runs, default minimum four and
  supported range 1–256. Memory use does not grow with printable-run length.
- `wc files...`: newline, ASCII whitespace-delimited word, and byte counts.

These commands currently take file arguments; stdin pipelines and Unicode word
segmentation are not implemented. Output can be redirected to ordinary SD files.
