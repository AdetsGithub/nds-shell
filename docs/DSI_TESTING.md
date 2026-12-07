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

## Results

| Check | Result |
| --- | --- |
| Unmodified upstream BlocksDS build | Failed: WolfSSL `-Werror=stringop-truncation` with GCC 16.2 |
| Physical native SD read/write | Pending console test |
| Physical WPA2 association and DHCP | Pending console test |
| Physical traffic to laptop | Pending console test |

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
   wifi scan
   wifi connect DSi-Link
   wifi status
   ipinfo
   curl http://10.42.0.1:8000/probe.txt
   curl http://10.42.0.1:8000/probe.txt > sd:/ndsh-probe.txt
   cat sd:/ndsh-probe.txt
   ```

   Enter the hotspot password only when the separate password prompt appears.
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
