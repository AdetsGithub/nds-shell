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

## Physical results, 7 December 2026

Migration `001` completed on DSi build `3f1e9f8`, then passed an idempotent second
run. A fresh native SD inventory verified all five destinations and absent
original paths; 1,007 protected entries retained identical path/type/size
metadata. Five SHA-256 receipts were created on-card. This metadata comparison
is not a byte-for-byte audit of every unrelated game or save. Per-move hashing
and the second-run receipt checks ran on the console itself.

Local evidence is retained under ignored `local/workbench/`: before/after
inventories, deployment records, both migration test replies and
`layout-verification.json`. The later binary-tool build `e09b3ab` also launched
and reported ready wirelessly. Native tests use ASan/UBSan; no emulator radio or
native-SD result is claimed.

The named `triage` development test writes a fixed binary fixture to native SD,
checks its SHA-256 against a known value, runs the portable binary tools, and
writes `results/triage.txt` inside the deployment workspace for host readback.
It does not inspect personal files or terminal history.

## Local launching (development edition)

`rominfo file.nds` validates ARM9/ARM7 file extents and prints title, game code,
unit code and executable sizes. This is structural validation, not a signature
or trust check. `run file.nds` chainloads homebrew from the native SD filesystem.
Local launching does not change the remote deployment workspace boundary or
record games as healthy development releases.

`play --plan file.nds` validates a DS/DSi-enhanced card image and selects its
existing nonempty save, either alongside the ROM or in the sibling `saves/`
directory. Two saves are treated as ambiguous. DSiWare, missing saves, and save
creation require further policies; GBA launching is also separate work.

`play file.nds` stores a hash-named verified backup of the current
`_nds/nds-bootstrap.ini` under `Workbench/launch/`, installs a minimal launch
configuration using recoverable FAT replacement, then chainloads the installed
release bootstrap. It uses conservative DS-mode defaults. It does not reproduce
all TWiLight Menu++ per-game options or AP-fix selection, so game compatibility
needs physical verification. Original game and save data are not copied or
modified during planning/configuration.

The bootstrap integration follows the upstream [configuration documentation](https://github.com/DS-Homebrew/nds-bootstrap/blob/master/DOCUMENTATION.md).
`QUIT_PATH` asks supported bootstrap versions to return to
`NDS/dsidev-launcher.nds`; older installed versions may ignore it. Once a game or
uninstrumented homebrew takes over, the development agent is no longer running.
It must return to an instrumented application before the laptop can communicate
again. Do not treat an acknowledged chainload as a verified game boot.

## Pocket visual fingerprints

`fingerprint file` combines the existing streaming hash implementation with a
17×9 ASCII visualisation. It uses a bounded two-bit walk over all 32 digest bytes
and marks the starting/ending positions. The full digest is always printed.
The picture is intentionally lossy and does not replace digest verification.
This gives the small upper display a useful visual comparison view while the
touch keyboard remains available below. Rendering is a separate portable
module (`HashArt.cpp`), independent of storage and input handling.

Build `be694f3` passed native-SD binary triage on the physical DSi: 28 bytes,
three words and one newline; the downloaded fixture independently matched the
laptop's SHA-256 calculation. Both display captures were inspected. The
`play-plan` test successfully selected `NDS/Mario Kart.nds` and its existing
`NDS/saves/Mario Kart.sav`, without installing any bootstrap configuration.
Actual game boot has not been verified.

Build `bde4365` subsequently booted wirelessly, passed triage again, and rendered
the compact visual fingerprint correctly on the physical upper screen. The full
ASCII art and digest were read back in `results/triage.txt`. Evidence is under
`local/workbench/fingerprint-*`. The normal `blocksds-dsi` ROM also compiled and
passed its recorded checksum verification at the same source revision. The
native suite now covers the real command wrappers as well as portable parsing,
hashing, migration, save policy and configuration-backup behavior.

## Next work

- Publish a clear stable workbench entry with a verified previous-version archive.
- Verify game save behavior, audio and the return route on hardware.
- Expand the field-report workflow around the existing explicit-target diagnostics.
- Extend composable file tools and command help as those workflows require them.

## Short game selection

`games` lists validated DS/DSi-enhanced card images directly under `sd:/NDS`.
Entries are sorted by case-insensitive ASCII filename, with an explicit path
fallback for ties. The compact table uses ROM titles and game codes. Hidden
files, malformed images, homebrew and DSiWare are omitted; symlinks are not
followed. Scanning and result counts are bounded, and errors reject incomplete
catalogs.

Use `games @1` to inspect a selected path, `play --plan @1` to preview, or
`play @1` to launch. These are current-list indexes, not persistent identifiers:
run `games` again after changing the folder. Files outside the default folder
remain accessible by full path. The catalog and launcher share the same card
classification policy, while catalog discovery stays read-only.

The named `catalog` hardware test writes a metadata-only table to
`results/games.tsv` inside the development workspace.

## Portable TCP field checks

`netcheck [-t milliseconds] IPv4 port...` makes one nonblocking TCP connection
attempt per supplied port and closes it without sending or reading application
data. It prints `address`, `port`, `state`, elapsed `ms`, and platform `errno` as
TSV. States distinguish open, refused, reset, timeout, cancelled, and other errors.
The DSi stack can report a connect reset for a non-listening port; this is
retained separately from a refusal, with the original errno.
Elapsed connect time includes scheduling; it is not an ICMP round-trip measure.

Targets use strict decimal dotted IPv4. There are no DNS lookups, automatic
subnet discovery, port ranges, retries, or implicit targets. A request contains
1–16 ports and a 1–5000 ms deadline per port (1500 ms default). The command keeps
the development agent serviced between polls, yields to the SDK, and lets B
cancel remaining attempts. Parsing, socket lifetime and deadline handling live
in `NetworkProbe.cpp`; the command supplies clock/input hooks. Native tests use
local listeners and deterministic syscall wrappers for timeout/cancellation,
including 32-bit clock wrap. A real listener confirms no application bytes are
sent.

This provides a portable endpoint for checking a service from the DSi's physical
location and network route. Save snapshots alongside field notes:

```sh
ipinfo > sd:/Workbench/reports/location-ip.txt
netcheck -t 1000 10.42.0.1 2224 8001 > sd:/Workbench/reports/location-tcp.tsv
sha256sum sd:/Workbench/reports/location-tcp.tsv > sd:/Workbench/manifests/location-tcp.sha256
```

The fixed `network` hardware fixture tests only the laptop's disposable SSH
listener (`10.42.0.1:2224`) and a verified non-listening laptop port (`:1`). It
writes `results/network.tsv`. It avoids reentering the agent from a test hook.

## Catalog and network acceptance, 7 December 2026

Build `83ba411` completed a managed wireless deployment and enumerated 12 DS
card images on native SD. Readback of `results/games.tsv` verified contiguous
indexes, filename ordering, and omission of metadata/homebrew entries. Mario
Kart is currently index 4; indexes can change when files are renamed or added.
Evidence is under `local/workbench/catalog-*` and `games.tsv`.

Build `919b45f` connected to the laptop's fixed SSH fixture in 17 ms. Its closed
port test exposed a platform difference: the DSi returned `ECONNRESET` (104),
where native loopback returned `ECONNREFUSED`. Build `b3bfbe6` added a distinct
`reset` state and a regression test. The repeated physical fixture passed with
`2224: open / 16 ms / errno 0` and `1: reset / 17 ms / errno 104`. These are
individual observations, not a performance benchmark. The original errno is
retained for interpretation. Evidence is in `local/workbench/network-reset*`.
The full native suite, including 14 Python cases, completed successfully; its
explicit completion witness is `local/workbench-network-reset-check.status`.

The new managed deployment helper was exercised against the real DSi. It read
the build revision, validated the ROM checksum, created an immutable snapshot,
and retained a successful matching-build deployment result. Completed transient
units can be stopped after recording their results; `dsidev.service` stays on.

## GBA integration findings

The existing ARM7-DLDI runner requires a separate storage handoff from the
native-SD-only shell. The pinned hbmenu loader disables DLDI patching for `sd:`
launches, and the runner forwards disk operations to an ARM7 DLDI driver. A raw
chainload with a filename argument alone is therefore insufficient as a general
native-SD launch policy. Evaluate the installed homebrew bootstrap as that
bridge rather than re-enabling the inherited flashcart driver.

The runner's [startup code](https://github.com/Gericom/GBARunner2/blob/master/arm9/source/setup.s)
copies a ROM argument, and its [SD startup](https://github.com/Gericom/GBARunner2/blob/master/arm9/source/sd_access.cpp)
strips a device prefix before opening it. Its [save loader](https://github.com/Gericom/GBARunner2/blob/master/arm9/source/gbaBoot.vram.cpp)
derives an adjacent `.sav` path and detects save type/size. Preserve that
responsibility in the runner; the shell should validate the plan, protect
existing saves and configure the handoff. The installed runner/bootstrap
combination was subsequently verified to open Emerald on physical build `aacc8fe`.

Shell review also found pre-existing lexer bounds issues around incomplete
quotes, escapes, variables, and leading whitespace. Harden these with bounded
string-view regression tests before expanding the command language further.

## GBA handoff policy

`gba --plan "sd:/GBA/game.gba"` validates the fixed GBA header byte, complement
checksum and supported size (192 bytes to 32 MiB), then checks both installed
NDS executables. These are structural checks, not authenticity or compatibility
proof. `.gba` and `.agb` extensions are accepted without case sensitivity.

The plan selects `_nds/GBARunner2_arm7dldi_nodsp_dsi.nds` and
`_nds/nds-bootstrap-hb-release.nds`. The no-DSP variant avoids depending on
unconfirmed DSP/DSi-WRAM access. The homebrew bootstrap supplies the legacy
DLDI SD interface. Configuration uses the ROM path as `HOMEBREW_ARG`, no RAM
drive, DS mode and CPU boost, following the upstream
[TWiLight Menu++ GBA bootstrap route](https://github.com/DS-Homebrew/TWiLightMenu/blob/master/universal/source/launch/launchPlanner.cpp).
The runner retains responsibility for save type detection and creation. Planning
never creates a save; an existing adjacent save must be a nonempty regular file.
A competing file under `saves/` is rejected so it cannot silently be replaced by
new progress. Do not relocate GBA saves into DS-style save folders.

`gba game.gba` installs the plan with the same verified configuration backup and
recoverable replacement used for DS games, then chainloads the homebrew
bootstrap. It does not rewrite the ROM or an existing save before handoff.
Runtime BIOS choice, sound, compatibility, saving and return behavior remain
properties to verify with the installed runner. `QUIT_PATH` requests a return
route where supported; it is not a verified GBA return guarantee.

The fixed `gba-plan` fixture plans the existing Emerald ROM. It hashes the
existing save and global bootstrap configuration before and after planning to
verify both remain unchanged, then writes only `results/gba-plan.ini` in the
workspace. Actual game boot remains a separate physical test.

## Input and execution hardening

The lexer now bounds every quote/escape/operator lookahead and handles empty
and whitespace-only input without invalid buffer access. Expected syntax errors
propagate correctly from dollar-quoted forms. Native tests exercise exact-size
non-terminated buffers, short combinations of control characters/high bytes,
and the real shell entry point. The original lexer fails the new sanitizer
regression; the fixed version passes. Native insertion uses equivalent iterator
ranges so the real shell can also be tested with the host C++23 standard library.

Redirected streams belong to an execution scope. They close and restore the
caller's streams on all exits, including nested script calls. Failed redirects
prevent command execution; error diagnostics follow stderr. Unsupported
redirection descriptors and control operators are rejected before files are
opened, instead of silently merging multiple commands into one argument list.
This is a temporary grammar limit until command graphs/pipelines are implemented.
Native real-shell tests cover failed opens, input/output/stderr routing,
nested scripts, restoration, unchanged files and resource cleanup. The fixed
`syntax` device fixture exercises bounded input and operator rejection without
executing supplied commands or reading personal shell history.

## GBA planning and shell acceptance, 7 December 2026

Build `507f59e` completed a managed wireless deployment and reconnected as a
fresh session. Its fixed `syntax` fixture passed on the physical DSi, including
an exact-size unterminated quoted buffer, incomplete escape/quote rejection,
indexed game arguments and unsupported-control rejection. Both screen captures
were inspected; terminal text and the lower-screen keyboard rendered correctly.
Evidence is under ignored `local/workbench/syntax-device-*`.

The physical `gba-plan` fixture successfully read the installed no-DSP runner,
homebrew bootstrap, Emerald ROM and its existing adjacent save. It produced the
expected `HOMEBREW_ARG`/bootstrap configuration. SHA-256 comparisons before and
after planning confirmed the existing save and global bootstrap configuration
were unchanged. Evidence is `local/workbench/gba-plan-test.json` and
`gba-plan.ini`. This proves native-SD planning, not actual game boot, gameplay,
saving, audio, or return behavior.

The native suite completed with ASan/UBSan and 14 Python cases. Focused tests
also exercised the GBA command's read-only preview and mocked handoff, retaining
save contents and selecting the homebrew bootstrap. The completion witness is
`local/workbench-gba-shell-check.status`. The older lexer and older redirected
execution path were each shown to fail their new regression before the fix.

Subsequent physical feedback confirmed Mario Kart and Emerald opened through
the DS and GBA routes on `aacc8fe`; see the compatibility results below.

## GBA short selections

The shared catalog now stores display metadata independently of either ROM
header format. `games gba` uses GBA structural checks, while `games` retains DS
card checks. Both use the same bounded, non-recursive, symlink-avoiding discovery
and deterministic filename ordering. Unsupported/corrupt images are omitted;
I/O failures reject partial catalogs. `games gba @1` prints a selected path and
`gba --plan @1` previews its handoff. GBA and DS indexes are separate and should
be relisted after folder contents change. The fixed `gba-catalog` fixture writes
`results/gba-games.tsv` for native-SD readback.

## File discovery

`find [path] [-type f|d]` emits one path per line, visiting the root and its
children, including hidden entries. A regular-file root is valid. Directory
symlinks are listed as other entries and never followed. Traversal has an
8192-entry and 16-level safety bound; reaching a limit or failing a lookup
returns an error and identifies output as incomplete. The command services the
development agent during its visitor calls. This is a basic subset of `find`;
expression predicates and filename-glob matching are not yet implemented.

The reusable `FileTree` walker supplies metadata to both `find` and the JSON-lines
inventory. The inventory retains its directory-only, descendants-only output
contract and prior entry/depth budgets. Its root now rejects symlinks as well.
The native suite covers cycles, root links/files, empty directories, depth/entry
limits, early visitor cancellation and CLI filtering. The fixed `find` hardware
fixture writes `results/find.txt` and checks the known boot and GBA paths.

## Command-word integrity

The parser now joins adjacent word fragments while preserving literal equals
signs, empty quoted values and redirection filenames containing `=`. Lexer
metadata distinguishes unquoted literal text from quoted/escaped/expanded text:
only a whole plain numeric word can supply a descriptor, and only a plain valid
identifier can introduce an environment assignment. Quoted assignment-looking
words remain arguments. NUL-containing arguments are rejected before file opens.

Prefix assignments override the command's copied environment without persisting;
standalone assignments update the shell, and later values win. Redirect-only
commands open/close their streams, and failed redirects do not apply assignments.
An empty command name cannot accidentally load a `.ndsh` file. Debug diagnostics
retain token counts but no command/argument values. Native parser/real-shell
regressions cover these cases, including literal URL queries and quoted numbers.
This remains a small shell grammar rather than full Bash compatibility.

## Literal report filters

`grep -F [-n] [--] literal [files...]` performs case-sensitive literal matching.
It supports line numbers, multiple-file labels, `--` for dash-prefixed patterns,
and redirected input (including an explicit `-` file). It refuses to read the
interactive keyboard as stdin. No regex engine or locale-dependent matching is
involved. Empty patterns match every text line; matching unterminated lines
receive a newline. Zero matches is a normal result, not an I/O error.

The portable `TextFilter` backend uses a prefix table for linear-time matching,
a 16384-byte line cap and a 4096-byte pattern cap. NUL-containing input and
multiline patterns are rejected. I/O/budget failures identify the filter as
incomplete. Caller hooks keep development networking serviced during long
reads. Native tests compare randomized matches to an independent standard-library
oracle and cover empty/binary/oversized input, numbering, labels and the actual
command wrapper. The fixed `filter` hardware fixture writes and reads back a
small SD report; it does not inspect personal data.

Use file streams to compose the current tools:

```sh
find sd:/Workbench -type f > sd:/DSiDev/work/results/report-files.txt
grep -F .tsv < sd:/DSiDev/work/results/report-files.txt
strings sd:/apps/nds-shell/nds-shell.nds > sd:/Workbench/reports/shell-strings.txt
grep -F -n DSiDev < sd:/Workbench/reports/shell-strings.txt
```

Pipelines remain a separate execution feature; the existing parser explicitly
rejects them instead of pretending to execute multiple commands.

## Binary comparison

`sha256sum -c <manifest>` checks GNU-style SHA-256 records produced by the shell
or laptop, including `*` markers, uppercase digests and escaped newline, CR and
backslash filenames. Paths are resolved from the current directory rather than
the manifest's directory. Checking is read-only and services the agent between
hash blocks. Reports distinguish matches, mismatches and unreadable files;
control bytes in filenames are displayed as escapes. Invalid records, input
errors, lines longer than 1,024 bytes or more than 8,192 records stop with an
incomplete-verification diagnostic. Empty manifests are rejected. Reports have
explicit counts; the shell does not yet provide numeric command exit statuses.
Native parser and command tests cover mixed outcomes and malformed records.
Physical verification of manifest checking is pending.

`cmp <file1> <file2>` provides a read-only binary comparison, useful for checking
baseline versus updated artifacts locally. Its stream helper uses two 4 KiB
buffers and reports the first differing offset or unequal EOF; the command
prints one-based byte positions without exposing byte values. Read errors are
reported as incomplete comparisons. Shell commands currently have no numeric
exit-status contract, so this is an interactive/report tool rather than a POSIX
status-code replacement. Native tests cover binary differences, both EOF orders,
4 KiB boundaries, read failure and the actual command's file handling. Physical
verification of this additional command is pending.

## Native file-copy compatibility

A physical DS launch attempt reached `play` but returned "function not
implemented" before handoff. The launch configuration path used the standard
filesystem copy API for its backup. Copies now use a shared bounded stdio
implementation with exclusive destination creation, checked reads/writes,
flush/close handling and partial-output removal. `cp` uses the same primitive.
Configuration staging cleanup uses the C file API. Launch errors now identify
the failing selection/planning/backup/activation/handoff stage rather than
reporting every failure as a missing-game prerequisite.

Native tests cover binary readback, existing destination/source preservation,
directory/missing-source errors and launch configuration backup. The fixed
`copy` hardware fixture separately probes the SDK's filesystem remove/lstat/copy
APIs and the new copy primitive using workspace files only. It writes errno
observations to `results/copy-check.txt`, verifies SHA-256 equality and requires
an existing destination to be refused. On physical build `c04d1b2`, remove and
lstat succeeded, while the standard copy returned errno 88 (ENOSYS). Disassembly
shows its `fchmod` dependency is an ENOSYS stub. The stdio replacement copied
successfully, but the overwrite test exposed another SDK limitation: `fopen`
ignored the exclusive `x` mode. Destination creation now uses explicit
`open(O_WRONLY | O_CREAT | O_EXCL)` without `O_TRUNC`, then `fdopen`. The fixture
changes the source before a second copy so unchanged destination content is
also checked. Physical build `6babc50` demonstrated that the driver ignores
`O_EXCL` too. The copy primitive now checks the destination with `lstat` before
opening it, with no cooperative tick between those operations. The workbench
runs file operations on a single thread. This fallback is not an atomic
creation guarantee for other concurrent writers; operating systems supporting
`O_EXCL` still enforce that flag. Native tests also model a driver ignoring the
flag and require existing files and dangling links to remain untouched.
Physical build `aacc8fe` passed the explicit-guard fixture: copied bytes matched
their original SHA-256 and a changed-source overwrite was refused. The native
suite also passed, including the driver model that ignores `O_EXCL`; the prior
implementation was demonstrated to fail that model. Evidence is
`local/workbench/copy-guard-device-test.json`,
`local/workbench-copy-guard-check.status` and
`local/copy-ignored-excl-negative.log`. The user then confirmed that `play @4`
opened Mario Kart on build `aacc8fe` and returned to the development launcher.
This confirms physical DS game handoff; saving and bootstrap return behavior
have not been independently checked. The user also confirmed `gba @2` opened
Emerald on the same build and then relaunched the development launcher.

## Stable workbench entry

The named development operation `publish` copies the currently running
workspace ROM to `sd:/apps/Workbench/Workbench.nds`. It validates the ROM header,
checks copied SHA-256 values, archives a previous entry under
`sd:/archive/Workbench/<sha256>.nds`, and uses recoverable FAT replacement.
An existing archive must match its hash before the current entry can change.
Publishing the same bytes is idempotent. The earlier shell migration receipts
and recovery launcher remain separate from this new entry.

`scripts/dsidev test publish` is deliberately limited to the current workspace
ROM; it accepts no source or destination parameter and refuses a recovery-only
launcher or a ROM started outside the workspace. End the controlled operation
with `scripts/dsidev end`. Native tests cover repeat publication, archive
preservation, corrupted archives, invalid sources and interrupted replacement.
Physical build `0dc9185` successfully published the stable entry, verifying the
copy's SHA-256 on native SD. Repeating publication succeeded without changing
the selected bytes. The subsequent controlled smoke test passed and the agent
reported the expected revision with no pending commands. Evidence is
`local/workbench/stable-publish-device-test.json`,
`stable-publish-repeat-device-test.json`, `integrity-smoke-device-test.json`
and `integrity-final-status.json`. This verifies publication and short-term
operation; the menu entry itself has not been manually launched, and physical
previous-version archiving has not yet been exercised.

## Network crash under investigation

After a longer session on physical build `f73ed1f`, the user reported an ARM9
data abort with PC `0210A964`. Resolving against the saved exact ELF identifies
`sys_check_timeouts` in the linked DSWiFi/lwIP stack, at a load of the timeout
entry's time through `r1`. This locates the fault, not the origin of the invalid
pointer. The host had an unacknowledged workspace-directory request; that does
not establish that filesystem code caused the corruption. No SDK crash fix is
claimed. The register dump was requested before power cycling, and the recovery
launcher subsequently connected with a fresh authenticated session. The host
closed the old session's unacknowledged request instead of replaying it.

The exact `f73ed1f` ELF and triage record are retained under ignored
`local/workbench/`. Retry deployment from the fresh launcher and monitor the
new session; if the fault recurs, preserve the new revision's ELF, PC and bad
pointer registers. Publication and startup verification remain separate from
an extended network stability test.

The same build's physical `find` fixture traversed 1,269 entries and found both
`sd:/BOOT.NDS` and `sd:/GBA`. Native tests completed with ASan/UBSan and all 14
Python cases; `local/workbench-copy-final-check.status` records exit zero.
