# DSi compatibility evaluation

Upstream baseline: `trustytrojan/nds-shell` commit
`cd2654ba10cb` (use `git rev-parse upstream/main` for the full revision).
Work is on `feat/dsi-support` in the AdetsGithub fork.

## What is being checked

- Boot directly from Unlaunch in DSi mode.
- Read and write the native `sd:/` card, independently of flashcart DLDI.
- Connect to the laptop's 2.4 GHz WPA2-PSK/AES `DSi-Link` hotspot.
- Obtain DHCP settings and exchange data with the laptop at `10.42.0.1`.
- Save a file, power off, and verify that it persists after restarting.

Do not put hotspot passwords in shell command arguments, startup scripts, test
logs, or this repository. Use the separate interactive Wi-Fi password prompt.

## Initial source review

Upstream's BlocksDS path requests `WIFI_ATTEMPT_DSI_MODE` and implements
`Wifi_ConnectSecureAP()`. It uses `fatInitDefault()`'s boolean result for all
filesystem access, without explicitly selecting `sd:/`. Startup also uses
blocking `WFC_CONNECT` before issuing a second autoconnect request. These are
code-review findings, not results from a physical console.

## Results (2026-12-07)

| Check | Result |
| --- | --- |
| Unmodified upstream BlocksDS build | Failed: WolfSSL `-Werror=stringop-truncation` with GCC 16.2 |
| Native storage policy and file command tests | Passed on host and in container, ASan/UBSan |
| Baseline runtime with build-only warning fix | Built successfully |
| DSi-specific full-feature build | Built successfully |
| DeSmuME baseline smoke test | Console/keyboard displayed; still at Wi-Fi initialization after 10 seconds, including START |
| Laptop hotspot and HTTP fixture | Active; laptop request returned expected bytes |
| SD deployment | Both ROMs copied, read-back SHA-256 verified, card unmounted |
| Physical DSi boot and native SD read | User confirmed START launches shell and `ls sd:/` lists card files on build `9f4b0f3` |
| Physical native SD write and persistence | Passed on `a7a2972`: `echo SD-test > sd:/ndsh-probe.txt`, read immediately and again after power off/relaunch |
| Physical spaced output redirection | Passed on `a7a2972` with standard `> sd:/...` syntax |
| Physical WPA2 association and DHCP | Passed on `920f0ad` with `wifi auto`: IPv4 `10.42.0.186/24`, gateway and DNS `10.42.0.1`; laptop confirmed authorized association and DHCPACK |
| Physical traffic to laptop | Passed on `920f0ad`: user received expected HTTP probe; laptop server confirmed delivery to `10.42.0.186` |
| Manual SSID discovery | Still fails to find `DSi-Link` on `920f0ad`; use `wifi auto` |

A successful cross-build or emulator boot cannot establish native SD or WPA2
compatibility. Record console results separately, including the exact ROM hash
and launch method. The laptop's earlier successful DSiSSH hotspot test does not
establish compatibility for nds-shell.

## Reproducible builds

The Dockerfile pins the BlocksDS base image by digest. Upstream dependency
versions remain unchanged. Build with:

```sh
./scripts/container.sh scripts/build.sh blocksds-release
```

The ROM, SHA-256 checksum, source commit, uncommitted source patch (empty for a
clean build), and toolchain package list are in `dist/blocksds-release/`.
The separate DSi preset will use `dist/blocksds-dsi/`.

The baseline ROM will retain upstream runtime code with a build-only change:
WolfSSL's `stringop-truncation` warning remains visible but is not fatal.
The exact unmodified build log is `.cache/upstream-build.log`.

## Physical test procedure

1. Copy the two ROMs into the card's `NDS/` directory with distinct names:
   `nds-shell-baseline.nds` and `nds-shell-dsi.nds`. Leave existing launchers,
   startup files, SSH configuration and user data untouched.
2. Start the laptop hotspot (`nmcli connection up DSi-Link`) and the fixture
   server (`python3 scripts/serve-probe.py`). This server serves only one fixed
   text response, not files from your laptop. A local request verifies the
   server itself, not the DSi's radio.
3. Launch the baseline directly from Unlaunch, in DSi mode. Record startup SD
   and Wi-Fi messages. If autoconnect waits, try START. If startup is stuck
   inside the blocking SDK call, power off before trying the DSi ROM.
4. Launch the DSi ROM directly from Unlaunch and press START for its shell.
   Run these commands separately:

   ```text
   isdsimode
   pwd
   ls sd:/
   wifi auto
   wifi status
   ipinfo
   curl http://10.42.0.1:8000/probe.txt
   curl http://10.42.0.1:8000/probe.txt >sd:/ndsh-probe.txt
   cat sd:/ndsh-probe.txt
   ```

   `wifi auto` uses the existing firmware profile for the hotspot. Do not run
   `wifi scan` or `wifi connect` before the traffic checks: scanning leaves the
   current connection. Manual SSID discovery currently fails on this console.
   Expect DSi mode `yes`, a native `sd:/` directory listing, a `10.42.0.x`
   address with gateway `10.42.0.1`, and `nds-shell hotspot probe OK` from
   both the network request and the saved file. The laptop should report
   `Probe delivered to 10.42.0.x`.
5. After the command returns, run `poweroff`, restart the DSi ROM, and run
   `cat sd:/ndsh-probe.txt` again. This tests persistence across power cycles.
   Reconnect the SD card to the laptop for independent byte-for-byte checking.
   Remove only the new probe file after verification if desired.

Record the first failing stage verbatim. A successful directory listing proves
read access; it does not prove writes, persistence, association, DHCP or traffic.

## Initial console artifacts

| Card path | Source revision | SHA-256 |
| --- | --- | --- |
| `NDS/nds-shell-baseline.nds` | `2b86433d0550f43285fb26a6e2f95ddbba8642a3` | `cb96c02432d6b36f766b3144e719126e2e40c25cb495ca1ced73d1f5d5986233` |
| `NDS/nds-shell-dsi.nds` | `9f4b0f380d3f641717d6643ee1356d0b2cd6df33` | `169821d52c869c93c62a1854e33cbea37ac3824e9f57f1344950161aef6e1de3` |

Both include curl, WolfSSL, Lua, SSH and telnet. BlocksDS threading and multiple
consoles remain disabled as upstream requires. The DSi build uses the SDK's
DSi linker specifications. Its packaged ARM7 core matches the DSWiFi-enabled
core already used by DSiSSH.

The native storage tests simulate the loader-selected `fat:` failure with a
successful `sd:` mount, missing native storage, a non-directory mount target,
and a failed directory change. The command tests run the real `cd` and `cat`
implementations against temporary host files, including stale `PWD` and invalid
`cd` targets. The same command regression test rejects upstream's original `cd`
implementation. None of these host tests claim to exercise the console radio.

Emulator screenshots are retained locally as `local/baseline-startup.png` and
`local/baseline-start.png`. The DeSmuME run used DS mode with no native SD card;
its startup wait is not a result for a physical DSi.

Native checks can be rerun with `./scripts/container.sh scripts/check.sh`.
Local deployment metadata is in `local/deployments/`; generated ROMs, screenshots
and logs are intentionally excluded from Git.

## First physical feedback

On build `9f4b0f3`, the user confirmed that START launches the shell and
`ls sd:/` lists the native card, including the boot file. `ipinfo` later showed
zero IP/gateway/mask and secondary DNS, with primary DNS `10.42.0.1`.
The laptop logged a DSi DHCPACK at 01:43:25 UTC; this establishes that DHCP
succeeded at that moment, not that the connection remained active afterward.
Association status at the time of `ipinfo` is not yet known.

The first curl request failed with `fcntl set CLOEXEC: Function not implemented`.
The BlocksDS socket fcntl API implements nonblocking flags but not close-on-exec.
The fix disables curl's general `HAVE_FCNTL` capability while retaining
`HAVE_FCNTL_O_NONBLOCK`; it does not disable nonblocking sockets or TLS checks.
A new physical HTTP test is required after rebuilding.

## Second diagnostic findings and revised ROM

The user reported `wifi connect DSi-Link` returned `SSID not found`, while
`wifi status` claimed `Connected! SweethomeGuest`. That SSID was selected from
scan entries carrying `WFLAG_APDATA_ACTIVE`, which marks a scan entry as live,
not associated. Scanning can also leave the SDK's ARM9 connection status stale.
The BlocksDS command now disconnects before starting a scan and never derives
the associated SSID from that flag. A zero IPv4 address is reported explicitly.

The original scan stopped after only one second if the AP count was stable.
A count plateau cannot establish that all channels have been checked. Scans now
run for six seconds, allowing radio startup and a full sweep. This is a
candidate fix for the missing hotspot; the next console test must confirm it.

Native Wi-Fi regression tests exercise the real command with a simulated radio:
the target AP appears three seconds into the sweep, the initial scan count is
stable, and an unrelated AP has the ACTIVE flag. They check scan and connect
completion, stale status with no IPv4, and refusal to label a scan AP as the
associated SSID. All native checks pass under ASan/UBSan.

The revised ROM is built from `920f0ad7ab135c761ce20ad99d74ed8232295a79`,
including the curl fix, with SHA-256
`598502692845f709878014172ecbbbc1d691a8446e231a939cef6f45a00f5453`.
The curl build-path check passes for the revised configuration and rejects the
old configuration. Run it with:

```sh
./scripts/container.sh -c 'python3 scripts/check-curl-config.py'
```

## Physical result for 920f0ad

After distinguishing the two ROMs, the user confirmed testing `920f0ad`.
`wifi connect DSi-Link` still reported SSID not found. `wifi status` correctly
reported Cannot connect; all IPv4 settings were zero. Curl progressed past
close-on-exec and failed to connect to `10.42.0.1:8000` with no configured IP.
Thus the curl compatibility change removed the original blocker, but the
longer manual scan has not resolved discovery on the console.

The next diagnostic is `wifi auto`, followed immediately by `ipinfo` and the
HTTP probe without an intervening scan. This tests the firmware-profile path
that previously produced DHCP leases on the laptop. The working DSiSSH target
selection code also provides a comparison: it examines APs continuously while
searching rather than relying on a single end-of-scan snapshot. This remains a
hypothesis to investigate, not a confirmed cause of the discovery failure.

## Confirmed saved-profile networking on 920f0ad

The user confirmed `wifi auto` reports success, with IPv4 `10.42.0.186`,
gateway `10.42.0.1`, subnet mask `255.255.255.0`, primary DNS `10.42.0.1`, and
secondary DNS `0.0.0.0`. Curl returned `nds-shell hotspot probe OK`.
The laptop independently confirmed an authorized, authenticated station, a
DHCPACK at 02:04:38 UTC, and `Probe delivered to 10.42.0.186` from the HTTP
fixture server. This establishes WPA2 association, IPv4 DHCP and application
traffic on the physical DSi using its saved firmware profile. No secondary DNS
server is required for this test.

Manual discovery remains a separate failing path. SD read access is confirmed;
writing the probe to `sd:/ndsh-probe.txt` and reading it again after a power
cycle is the outstanding storage check.

## Spaced redirection parser failure

The user reported `shell: filename expected after '>'` when using standard
`> sd:/ndsh-probe.txt` syntax on `920f0ad`. The lexer emits a whitespace token
between the operator and filename, but the parser expected an immediately
adjacent string. The existing ROM can use `>sd:/ndsh-probe.txt` as a workaround.
This is a parser failure before curl or SD writing, not evidence of an SD error.

Commit `a7a2972` fixes both parsing passes to skip whitespace after redirection
operators, handles redirects at the start of a command without forming an
iterator before the token list, and keeps explicit descriptor tokens out of
command arguments. Native tests cover the exact curl command, compact and
spaced redirects, input redirection, quoted filenames, descriptor arguments,
and malformed redirects. All native checks pass under ASan/UBSan, and the
updated full-feature DSi ROM builds successfully. It was subsequently installed
as `NDS/nds-shell-dsi.nds`, with the previous ROM backed up locally and the
read-back SHA-256 verified as
`dabae16a82163d61e9ccae0f3552e5f9eba20841f84b9ab0d8fa040215f412d0`.
The user subsequently confirmed the spaced output redirection and native SD
write/read/persistence test on this build.

The user also reported `integer expected before '<'` when retrying a compact
output redirect. This is a misleading literal in the old output-redirection
parser, not a reversal of the operators. A native reproduction of the old
parser accepts `URL >file` but rejects `URL>file` with that literal. Switching
to `<file` invokes input redirection and correctly requires an existing file.
The new parser tests include both output spacing forms and verify that their
direction is OUT, while `<` remains IN. The current card ROM is now `a7a2972`.

## Final storage result

The user confirmed the complete test on `a7a2972`:

```text
echo SD-test > sd:/ndsh-probe.txt
cat sd:/ndsh-probe.txt
poweroff
```

After relaunching the same ROM, `cat sd:/ndsh-probe.txt` again displayed
`SD-test`. This confirms standard spaced output redirection, file creation,
reading through the native SD backend, and persistence across a power cycle.
It supersedes the earlier pending-storage notes. The card remains on `a7a2972`;
this documentation commit does not require another ROM deployment.

The compatibility evaluation now has positive physical results for native SD
read/write/persistence and saved-profile WPA2/DHCP/HTTP. Networking was verified
on `920f0ad`, while the later `a7a2972` changed the command parser and passed the
physical storage test. Network traffic after that parser-only change has not
been separately retested. Manual SSID discovery remains unresolved and should
not be described as working; use the saved firmware profile with `wifi auto`.
