# Unattended DSi development

The laptop builds ROMs; an opt-in development agent on the DSi downloads them,
launches them and reports the running Git revision. Normal builds do not include
the agent. The initial installation and launch are manual; normal subsequent
transfers, launches and instrumented tests require no console input.

## Initial setup

From this repository:

```sh
scripts/container.sh scripts/check.sh
scripts/container.sh devkit/tests/check.sh
scripts/container.sh scripts/build.sh blocksds-dsi-launcher
scripts/install-dev-service.sh
```

The service binds to the laptop hotspot at `10.42.0.1:8001`, starts on user login
and retries if the hotspot is unavailable. It does not keep the laptop awake or
turn on the hotspot. Use `nmcli connection up DSi-Link` when needed. The DSi must
have the working hotspot profile saved in its firmware; automatic connection
uses the already verified `wifi auto` path rather than manual SSID discovery.

Mount the console SD card read/write, then install:

```sh
python3 devkit/host/install.py /run/media/adethya/4GB
udisksctl unmount -b /dev/disk/by-uuid/3555-1017
```

The installer checks the card UUID, mount and launcher layout, verifies the ROM
checksum, backs up replaced development files under `local/deployments/`, writes
with temporary files and verifies the card read-back. It installs
`NDS/dsidev-launcher.nds` and `DSiDev/agent.cfg`, leaving `BOOT.NDS`, launcher
settings and existing applications alone. A different card needs an explicit
`--uuid`. Do not change the pairing key after installation without reinstalling
the configuration. The per-boot session counter must remain with that pairing.

Insert the card into the DSi and launch **dsidev-launcher** in DSi mode. Leave the
console open, powered and charged. No START press is needed. On the laptop:

```sh
scripts/dsidev status
scripts/dsidev ping
```

Expect application `launcher`, a recent age, and `ready` from ping. A running
service with `app: null` proves only that the host is ready, not that the DSi is
connected. Inspect service status with `systemctl --user status dsidev.service`;
stop it with `systemctl --user stop dsidev.service`.

## Development cycle

Commit source changes first. The automated workflow requires a clean tree so
that its reported revision identifies the exact source used:

```sh
scripts/remote-deploy.sh nds-shell
scripts/remote-deploy.sh DSiSSH
```

The DSiSSH repository is expected alongside this one. These commands run the
project checks, build its separate development ROM, transfer an immutable
deployment, request a launch and await a new agent session reporting the exact
commit. They then run controlled smoke and input tests, retrieve both screen
images and save JSON results below
`local/dsidev/results/<application>/<revision>/<run>/`. DSiSSH also starts a
disposable Docker SSH fixture, uploads its public host fingerprint and verifies
an SSH output marker. Stop that fixture with `docker stop dsissh-dev-fixture`.
No laptop SSH accounts or SSH/PAM configuration are changed.

Individual operations are available for debugging:

```sh
scripts/dsidev mkdir data
scripts/dsidev put local/example.txt data/example.txt
scripts/dsidev get data/example.txt local/readback.txt
scripts/dsidev ls data
scripts/dsidev delete data/example.txt
scripts/dsidev deploy nds-shell dist/blocksds-dsi-dev/nds-shell.nds --revision COMMIT --launch
scripts/dsidev test smoke
scripts/dsidev input 1 1
scripts/dsidev input 4096 2 --x 60 --y 140
scripts/dsidev test input-check
scripts/dsidev capture local/dsidev/screens
scripts/dsidev end
```

`COMMIT` is the full Git revision embedded in the ROM. Inputs use libnds button
bits, a frame count (maximum 600), and optional 256x192 touch coordinates. Input
and screen operations require an active named test. `end` ends that session.
The CLI prints JSON, returns nonzero on failure, and includes job identifiers on
timeouts. `scripts/dsidev job ID` distinguishes queued, sent and completed work.
Do not blindly retry an unacknowledged operation: it may already have executed.
Only one mutating CLI transaction may run at a time using the same host state.

Build output also retains `nds-shell.elf` beside the ROM, with both files in
`SHA256SUMS`. Keep that ELF with the revision when diagnosing a physical crash:
register addresses must be resolved against the exact binary that ran. A later
build replaces this output directory, so archive it before rebuilding if a
console test is still pending. The ELF is a laptop debugging artifact and is
not transferred to the SD card by deployment. Managed deployment also verifies
and snapshots this ELF when present, keeping matching symbols beside its ROM
snapshot even after a later build. The returned request records the symbol
path and SHA-256. Legacy builds without an ELF can still deploy.

Screen PNGs reconstruct these applications' bitmap/text backgrounds. They omit
sprites, 3D, blending and affine transforms; they are not LCD photographs. The
normal nds-shell and DSiSSH layouts use the supported backgrounds. Inspect the
images before treating a UI change as correct.

## Boundaries and recovery

Remote file paths are relative to `sd:/DSiDev/work/`. Absolute paths, traversal,
hidden components and reserved staging suffixes are rejected. Pairing files,
loader files and the recovery journal are outside this directory. The agent
never accepts arbitrary shell commands. Native ROMs themselves have hardware
access: this directory boundary is a restriction on agent operations, not an
operating-system sandbox for uploaded code.

A deployment gets a new directory and SHA-256-verified files; a failed download
leaves old deployments intact. Launch acknowledgement and a matching running
revision are separate milestones. The app reports ready after its first
successful authenticated exchange. The device retains the last ready ROM and
a pending-launch journal. Following a failed launch, manually relaunching the
development launcher attempts the last working ROM once. A broken fallback does
not create an automatic boot loop. Missing/deleted or corrupted files may still
need manual recovery using the initial launcher.

Both normal Wi-Fi outages and host-service restarts are retried automatically.
A total CPU/ARM7 freeze can require power cycling. The agent is part of each
application; it is not a background process beneath arbitrary third-party ROMs.
A native blocking call that never returns can also make it unreachable.
L+R+SELECT physically stops the agent. Power-on automatic launch and external
power control are not configured.

Development-mode DSiSSH never reads personal profiles, keys or known-host files;
its only SSH scenario uses a disposable account and a pinned fixture fingerprint.
Development nds-shell skips personal startup/history files, suppresses command
execution from test input and never exports shell input/history as logs. Test
responses contain build identifiers and explicit assertions. Pairing secrets and
generated files remain in ignored directories; do not commit them.

The service authenticates both directions using HMAC-SHA256 and protects device
sessions with a durable authenticated boot counter plus sequence numbers. Host
controls also have authenticated responses, unique request IDs and expiry.
Transfers use HTTP on the WPA2 hotspot; they do not add transport encryption.

## Library and licences

`devkit/include/ddev.h` defines the portable file/test dispatcher and callbacks;
`ddev_nds.h` exposes initialization, periodic servicing, input, capture and
shutdown. Call the service frequently from application loops; hooks must remain
bounded. The host and C core implement protocol version `DDV1`.

The frame is a 32-byte header (`DDV1`, 16-byte session, big-endian 64-bit sequence,
big-endian payload length), 32-byte HMAC and payload. HMAC covers the direction
string including its terminating NUL, header and payload. Device requests carry
length-prefixed application/revision and the prior command's ID, errno and result.
Responses carry a command ID and opcode. Bodies are bounded; file chunks are
4096 bytes and files are limited to 16 MiB. The HTTP client is nonblocking and
never requests unsupported close-on-exec flags.

The reusable C code is MIT. Development editions link the pinned GPLv2-or-later
homebrew ROM loader and are distributed as GPL combined programs, with source
archives and notices in their build output. Normal DSiSSH source remains MIT.
DSiSSH vendors a pinned committed copy through `scripts/vendor-dsidev.py` in that
repository; `third_party/dsidev/ORIGIN.txt` records the revision.

## Validation status

**Physical acceptance completed.** The DSi is running nds-shell `929fec6` and
responding to authenticated commands. Both applications were deployed and launched
over Wi-Fi, identified their exact revisions, ran controlled tests and returned
screen images. Native SD create/read/replace/delete and host-service restart
recovery passed. The corrected keyboard capture was visually inspected, and the
final build passed its smoke test and recorded both injected input events.
Evidence is retained under `local/dsidev/acceptance/`. The chronological records
below include earlier failures and their subsequent corrections.

For future tasks, leave the current development ROM running, the DSi open and
charged, and the laptop awake with DSi-Link active. Run
`scripts/remote-deploy.sh nds-shell` or `scripts/remote-deploy.sh DSiSSH` after
committing changes. No SD-card movement or console input is needed for routine
deployment and testing. A complete console freeze still needs manual recovery.

Native sanitizer tests cover file safety and recovery. The actual C transport
also runs against the Python HTTP service on Linux for transfer/read-back,
listing/deletion and authenticated protocol interoperability. Cross-builds and
emulators cannot establish native-SD chainloading or radio reconnection.
Physical acceptance requires the initial console launch, both application
handoffs, matching running revisions, file read-back, tests, images and a
host-service restart. Record those results separately when performed.

### Recorded checks: 2026-12-07

- All nds-shell native regression checks passed, including ASan/UBSan file,
  parser, storage and Wi-Fi mocks. DSiDev core and recovery sanitizer checks plus
  ten Python cases passed; the actual nonblocking C transport completed binary
  transfer/read-back, host restart and sustained-failure reconnection tests.
- DSiSSH's container suite passed terminal, input, storage, key handling and
  OpenSSH integration checks. Its input emulator preview was run; the history
  and touch-byte screenshots were inspected. These are ordinary application
  regression checks, not evidence of native-SD chainloading.
- Normal nds-shell, both development applications and the dedicated launcher
  cross-built successfully. Both development application artifacts have empty
  source-change patches and matching full source revisions.
- The user service is active on the hotspot; no physical device exchange has
  been received as of this record. The disposable SSH fixture is running.

The initial card installation was read-back verified and safely unmounted:

| Artifact | Source revision | SHA-256 |
| --- | --- | --- |
| `NDS/dsidev-launcher.nds` on card | `f7c554720225241b814b7991e510d42b9389a244` | `dca335b1c70043e0035a93e7dee5e3b2df3b09f23c944c8ee1221597d02c2612` |
| `dist/blocksds-dsi-dev/nds-shell.nds` | `092d51b9eda769049feaa527feb372cef450b556` | `9fffec52747b4dd0718c043aa4c12ba981d825914bfc9f755469ff27f0020750` |
| DSiSSH `dist/development/DSiSSH-dev.nds` | `2a0885d60f531eb499bfc14bad51364e56b0ee54` | `c117c8ff187b7948b220adf2130bde47130f455ce79d25a791b6271c49b4e6fd` |

The installed launcher predates the subsequent sustained Wi-Fi-failure retry
change. It remains the initial recovery launcher; newly deployed applications
include that retry policy. At that initial checkpoint, physical handoff and testing had not yet been
verified; the subsequent records below document their completion.

### Native SD startup correction

The first physical launch of `f7c5547` initialized native SD and Wi-Fi but failed
before contacting the host. Its generic message incorrectly described every
initialization error as a missing/invalid configuration. The card's three-line
configuration was subsequently checked against the host copy and matched.
The launcher also retained the nds-shell menu title and disabled START, making
the failure look like a freeze.

Build `58bc49b` skips the mounted `sd:` volume when creating workspace directories,
reports initialization stage and errno without exposing the pairing secret, and
allows START to open a local shell. Its ROM banner explicitly names it DSiDev
launcher. A native test that makes `mkdir("sd:")` fail rejects the old code and
passes the correction. FatFs-style rename tests also cover replacing an existing
session counter/file and recovering interrupted activation. Those tests and the
ten Python cases pass; both corrected development ROMs cross-build. Physical
connection and ROM handoff remain to be tested with this correction.

Physical retest of launcher `58bc49b`: the user confirmed “waiting for laptop”
and START opens a shell. The host received authenticated messages identifying
that exact full revision, and the hotspot reported the console authenticated
and associated. Remote ping, a 12,288-byte binary transfer/read-back, replacement
of the existing SD file, replacement read-back, deletion and an empty directory
listing all succeeded. Application handoff tests are the next acceptance stage.

The first unattended application handoff also succeeded: the launcher downloaded
and launched DSiSSH `4aa9a0345ff2b90abc88dec2d2b1facb73b409b5`, which reconnected
under a new authenticated session with that revision. The controlled SSH fixture
reported its expected marker, the terminal scenario produced scroll history, and
injected input reported one button and one touch event. Both physical screen
snapshots were retrieved and inspected. The device reconnected after restarting
the host service. A CLI race immediately after service startup was corrected by
retrying refused connections before sending a request; a regression test checks
that the control request is sent only once.

The nds-shell `f9266a1` handoff reconnected successfully, but its first smoke test
caused an ARM9 data abort. The reported PC `0x021d6b28` maps to `strnlen` in the
preserved deployed ELF. The test had passed the C++ `GIT_HASH` string_view directly
to printf/snprint `%s`; both calls now pass its C-string data. The production
source enables format warnings as errors, and a native test executes the actual
registered smoke callback under ASan/UBSan and checks its returned build string.
The new compiler check rejects the old code. All native checks, eleven Python
cases and the added callback regression pass. The corrected ROM is `915d08a`.
After one user power cycle, the installed launcher reconnected without moving the
SD card; the failed in-flight test was marked failed rather than replayed. The
corrected application is being deployed for the physical retest.

Physical retest of corrected nds-shell `915d08a` succeeded: remote deployment,
launch and revision confirmation, the parser smoke callback, two injected input
events, both screen downloads, and reconnection following a host-service restart
all passed. The images were inspected. The sub-screen keyboard's offset exposed
a capture-only defect: BG scroll registers are write-only, so reading them
reconstructed the keyboard at the top of the screen. The capture now uses the
SDK's signed 24.8 scroll state (`929fec6`), and that revision is being checked on
hardware. Both applications' deployment/test paths have otherwise completed on
the physical console; a complete CPU crash still required the documented manual
power-cycle recovery.

Final physical check of `929fec6`: the ROM launched and reconnected automatically,
its smoke test passed, the keyboard image now matches the bottom-screen position,
and the final input test recorded two events. After another host-service restart,
remote ping returned ready and the device reported the same running revision
with no queued work. No additional user input was needed after crash recovery.

### Managed deployment jobs

For long unattended uploads, start a user service with an immutable ROM snapshot:

```sh
scripts/start-deploy.py nds-shell dist/blocksds-dsi-dev
# Or: scripts/start-deploy.py DSiSSH ../DSiSSH/dist/development
```

The helper rejects abbreviated provenance, uncommitted source patches, size
violations and checksum mismatches before starting a service. It reads the full
revision from the build output rather than accepting a hand-entered value.
Each job gets a private directory under `local/dsidev/tasks/`, a read-only ROM
snapshot, `request.json`, `result.json` and `errors.log`. It emits the unit name
and those paths as JSON. No key or agent configuration is copied into the job.
Managed uploads wait up to five minutes for each command acknowledgement so a
temporary Wi-Fi outage can recover without abandoning the transfer. They keep
waiting for the same job; they do not resend an unacknowledged operation.

Inspect the returned unit with `systemctl --user show UNIT -p ActiveState -p
SubState -p ExecMainStatus -p MainPID`. `SubState=exited` with `ExecMainStatus=0`
means the job completed; its result must also report the matching revision as
healthy. A running service survives loss of a chat-tool process. Keep the laptop
logged in, awake and connected to the hotspot. Stop the completed transient unit
with `systemctl --user stop UNIT` after retaining its result. These per-job units
are not enabled for subsequent logins. Do not start a duplicate upload just
because observing the first job timed out: inspect its actual service state.
