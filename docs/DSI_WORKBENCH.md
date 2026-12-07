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
