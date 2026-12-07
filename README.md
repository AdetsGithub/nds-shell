# nds-shell

[![Build](https://github.com/trustytrojan/nds-shell/actions/workflows/ci.yml/badge.svg)](https://github.com/trustytrojan/nds-shell/actions/workflows/ci.yml)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/trustytrojan/libavz)

A POSIX-like shell & environment for the Nintendo DS.

Click [here](https://nightly.link/trustytrojan/nds-shell/workflows/ci/main/nds-shell.zip) to get the latest GitHub Actions build. Check the [issues](https://github.com/trustytrojan/nds-shell/issues) tab to see all currently known issues. Report new issues there if you find any.

Join the [Discord server](https://discord.gg/YNSPCgPnAB)!

## Synopsis
Although it may seem like it, the scope of this project is *not* to be an operating system. That has been attempted several times before, not to mention the existence of [DSLinux](https://www.dslinux.org/), which has been long abandoned. Thanks to the [devkitPro](https://devkitpro.org) and [BlocksDS](https://blocksds.github.io/docs/) teams, turning the DS into a general-purpose computer is a lot easier than it was back then. That's what this project aims to do: make the work of each toolchain's libnds fully interactive, while adding some fun features on top!

## Features
- Typical shell features: cursor navigation, I/O redirection, environment variables, variable substitution, command history
  - Command history is saved to your SD card at `/.ndsh_history`
  - Like `~/.bashrc` for Bash, `/.ndshrc` is automatically run upon shell startup
- Filesystem manipulation using typical POSIX commands: `ls`, `cd`, `cat`, etc
  - Since we aren't an operating system (yet), commands are built into the shell
- Networking commands: `wifi`, `dns`, `tcp`, `curl`, `ssh`, `telnet`, `ws`
- Lua interpreter, with an API to make your scripts feel just like builtin commands!
  - With a `fetch()` HTTP API and `WebSocket` class, resembling the JS/browser equivalents!
  - *I didn't know about the [Pico-8](https://www.lexaloffle.com/pico-8.php) or the [TIC-80](https://tic80.com/) before... turns out I've unknowingly been creating just that, but **for real hardware!***
- HTTPS via cURL with configurable TLS backend (`NDSH_SSL_BACKEND`): MbedTLS or WolfSSL
  - HUGE thanks to [this blogpost](https://git.vikingsoftware.com/blog/libcurl-with-mbedtls) for figuring out the CMake quirks for the MbedTLS backend

## Dependencies
- devkitPro [libnds](https://github.com/devkitPro/libnds), [dswifi](https://github.com/devkitPro/dswifi), [libfat](https://github.com/devkitPro/libfat)
- BlocksDS [libnds](https://github.com/blocksds/libnds), [dswifi](https://github.com/blocksds/dswifi/)
- [MbedTLS 3.6.4 (my fork with CMake changes)](https://github.com/trustytrojan/mbedtls/tree/3.6.4-nds)
- [WolfSSL 5.8.4](https://github.com/wolfSSL/wolfssl/tree/v5.8.4-stable)
- [curl 8.18.0](https://github.com/curl/curl/tree/curl-8_18_0)
- [Lua 5.4.7 (CMake compatible repo by @walterschell)](https://github.com/walterschell/Lua/tree/v5.4.7)
- [sol2 3.5.0](https://github.com/ThePhD/sol2/tree/v3.5.0)
- [libssh2 1.11.1 (my fork with CMake changes)](https://github.com/trustytrojan/libssh2/tree/1.11.1-nds)
- [libtelnet (my fork with CMake changes)](https://github.com/trustytrojan/libtelnet/tree/cmake-changes)

## DSi fork

The `feat/dsi-support` branch evaluates the DSi's native SD slot and WPA2 Wi-Fi
with BlocksDS. It adds a native-SD-only preset, explicit `sd:/` selection,
working-directory fixes, and manual Wi-Fi connection after startup. It keeps
upstream's dependency versions and its single-console BlocksDS limitations.
Physical DSi boot, native SD reads and writes, persistence across power cycles,
and standard spaced output redirection have been confirmed on `a7a2972`.
WPA2 connection via `wifi auto`, DHCP and HTTP traffic to the laptop were
confirmed on `920f0ad`. Manual `wifi connect <ssid>` discovery remains unresolved.

```sh
./scripts/container.sh scripts/check.sh
./scripts/container.sh scripts/build.sh blocksds-dsi
```

The ROM is `dist/blocksds-dsi/nds-shell.nds`; checksums and build provenance sit
beside it. Launch it in DSi mode, press START, then use `wifi auto` to connect
using a saved firmware profile. Scanning leaves the current connection, so avoid
`wifi scan` or `wifi connect` between connection and traffic tests. This preset
deliberately does not access flashcart DLDI storage.
See [the DSi evaluation and console test procedure](docs/DSI_TESTING.md).

## Building
This project supports both **devkitPro** and **BlocksDS** toolchains. Currently when building with BlocksDS multi-console/-threading functionality will not work due to the lack of a POSIX Threads API implementation and due to a different code architecture for file-related system-calls.

### devkitPro
1.  Install devkitPro Pacman following the [official installation guide](https://devkitpro.org/wiki/Getting_Started)
2.  Install the `nds-dev` metapackage: `(dkp-)pacman -S nds-dev`
3.  Clone the repository, configure, and build:
    ```sh
    cmake --preset dkp-release && cmake --build build -j
    ```

### BlocksDS
1.  Install `wf-pacman` following the [official installation guide](https://wonderful.asie.pl/wiki/doku.php?id=getting_started)
2.  Install the `blocksds-toolchain` package: `wf-pacman -S blocksds-toolchain`
3.  Clone the repository, configure, and build:
    ```sh
    cmake --preset blocksds-release && cmake --build build -j
    ```

## Lua scripting notes
- For JSON support, I recommend [rxi/json.lua](https://github.com/rxi/json.lua). It's extremely lightweight.
- Remember that the `lua` command runs under a shell's thread. In your scripts **when performing work in a loop, you should call `libnds.threadYield()` to yield the current thread so others can run**.
  - The [Lua standard library for coroutines](https://www.lua.org/manual/5.4/manual.html#6.2) is available for use, however **Lua coroutines are NOT the same as system-level threads.** They all exist inside the Lua interpreter itself with no connection to the system thread running the `lua` command running your script.

## Unattended development

Separate `blocksds-dsi-dev` and `blocksds-dsi-launcher` presets provide authenticated
Wi-Fi file deployment, ROM launching and controlled test feedback. After the
initial installation, `scripts/remote-deploy.sh nds-shell` or
`scripts/remote-deploy.sh DSiSSH` builds, deploys and collects instrumented results.
See [setup, commands and recovery](docs/REMOTE_DEVELOPMENT.md). Development
editions include a GPL ROM loader; normal builds retain their existing behavior.

## DSi workbench tools

The current development workbench is installed at
`sd:/apps/Workbench/Workbench.nds`; select DSi mode when launching it.
`NDS/dsidev-launcher.nds` remains the recovery entry. Verified publication and
repeat-publication checks passed on physical build `0dc9185`.

`cmp <file1> <file2>` compares binary files without changing them. It reports
the first differing byte (counting from one), including where one file ends,
or confirms identical files with their byte count. It uses fixed-size buffers
and keeps servicing the development connection while reading large files.

For offline integrity checks, save a baseline with
`sha256sum file.nds > sd:/Workbench/manifests/baseline.sha256`, then run
`sha256sum -c sd:/Workbench/manifests/baseline.sha256`. Relative paths in the
manifest use the current directory, so use absolute `sd:/` paths for portable
baselines. The checker reports verified, mismatched and unreadable files
separately; malformed input reports incomplete verification. This checks
against your chosen baseline; it does not establish who created a file.

`cd`, `pwd`, `ls`, and `cat` navigate the native SD card using ordinary relative
or `sd:/` paths. `mkdir [-p] <paths...>` creates directories; `cp <source>
<new-file>` copies a file; `mv <source> <new-path>` (also `rename`) moves it.
Copy and move refuse an existing destination. `rm <paths...>` removes files or
empty directories, without recursive deletion.

See [the workbench design and progress](docs/DSI_WORKBENCH.md).

`sha256sum <files...>` computes file integrity hashes with bounded memory. Save
its output with ordinary shell redirection, for example
`sha256sum sd:/apps/nds-shell/nds-shell.nds > sd:/Workbench/manifests/shell.sha256`.

For binary triage, use `hexdump [-n bytes] <file>` (first 256 bytes by default),
`strings [-n minimum] <file>` (ASCII runs of at least four by default), and
`wc <files...>` (lines, ASCII words, bytes). These tools stream their input;
output redirection works with the normal shell parser.

The development edition also has `rominfo <nds-file>`, `run <homebrew.nds>`,
and `play [--plan] <ds-game.nds>`. `play --plan` is read-only. Game launching uses
the installed nds-bootstrap and an existing nonempty `.sav` beside the game or
in its `saves/` folder; ambiguous saves and DSiWare are refused. Bootstrap
configuration backups are kept under `sd:/Workbench/launch/`. Running another
application replaces the shell and its development agent until you return.

`fingerprint <file>` prints the complete SHA-256 plus a compact ASCII visual
fingerprint that fits the DSi screen. The picture is a quick comparison aid;
use the full hash when verifying integrity.

In the development edition, `games` lists DS card images in `sd:/NDS` in filename
order. `games @1` shows the first game's path, `play --plan @1` previews its
launch configuration, and `play @1` launches it using the existing-save policy.
Indexes are rebuilt from the current directory contents; list again after adding
or renaming games. Full paths still work for games elsewhere on the SD card.

`netcheck [-t milliseconds] <IPv4> <port...>` checks TCP reachability from the DSi
and prints a tab-separated report. It accepts 1–16 explicit ports, uses a default
1500 ms deadline per port (maximum 5000), and sends no application payload.
Press B to cancel. For example:
`netcheck 10.42.0.1 2224 8001 > sd:/Workbench/reports/laptop.tsv`.

For a deployment that survives a disconnected tool session, use
`scripts/start-deploy.py nds-shell dist/blocksds-dsi-dev` after building. It
validates provenance, snapshots the ROM and returns a managed user-service name
and result paths. See [managed jobs](docs/REMOTE_DEVELOPMENT.md#managed-deployment-jobs).

The development edition now has `gba [--plan] <game.gba>` for native-SD GBA
handoff through the installed homebrew bootstrap and ARM7 no-DSP GBARunner2.
For example: `gba --plan "sd:/GBA/Pokemon - Emerald Version (USA, Europe).gba"`.
Planning is read-only. Launching backs up/replaces bootstrap configuration; the
runner owns adjacent `.sav` detection and creation. On physical build `aacc8fe`,
Mario Kart opened through `play @4` and Emerald opened through `gba @2`.
Saving, audio and return behavior have not been independently verified.

Incomplete quotes and trailing escapes are rejected safely. Redirection opens
must succeed before a command runs, and nested scripts restore their caller's
streams. Input redirection supports fd 0; output supports fd 1 and 2. Chaining
operators and pipelines are explicitly rejected until their execution semantics
are implemented.

`games gba` lists GBA images in `sd:/GBA`. Use `games gba @1` for a full path,
`gba --plan @1` to preview the selection, or `gba @1` to launch it. GBA indexes
are separate from DS indexes and follow the same current-filename ordering.

`find [path] [-type f|d]` walks the SD tree, including hidden entries, without
following symlinks. It defaults to the current directory and includes the root
itself. Walks are bounded; errors explicitly identify incomplete output. For
example: `find sd:/Workbench -type f > sd:/DSiDev/work/results/workbench-files.txt`.

Command words retain literal `=` characters and empty quoted arguments.
Assignments before a command supply that command's environment; standalone
assignments update the shell, with later values taking precedence. Quoted or
expanded numeric words remain arguments rather than redirection descriptors.
`DEBUG` reports token counts without printing command/argument contents.

`grep -F [-n] [--] <literal> [files...]` filters text reports using literal,
case-sensitive matching. `-n` adds line numbers. With input redirection it can
read a stream, for example `grep -F -n reset < sd:/Workbench/reports/laptop.tsv`.
It requires `-F`; regular expressions and multiline patterns are not implemented.
Binary input and oversized lines/patterns produce an explicit incomplete-filter
error. Use `strings`/`hexdump` for binary inspection.
