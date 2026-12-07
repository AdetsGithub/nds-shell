#!/usr/bin/env python3
"""Check the BlocksDS curl configuration and the actual preprocessed sources."""
import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path, nargs="?", default=Path("build/blocksds-dsi"))
    args = parser.parse_args()
    config = (args.build_dir / "_deps/curl-build/lib/curl_config.h").read_text()
    if re.search(r"^#define HAVE_FCNTL\s+1$", config, re.MULTILINE):
        raise SystemExit("curl must not request unsupported F_SETFD/FD_CLOEXEC on BlocksDS")
    if not re.search(r"^#define HAVE_FCNTL_O_NONBLOCK\s+1$", config, re.MULTILINE):
        raise SystemExit("curl must retain fcntl nonblocking socket support")

    commands = json.loads((args.build_dir / "compile_commands.json").read_text())
    sources = {}
    for suffix in ("/lib/cf-socket.c", "/lib/curlx/nonblock.c"):
        entry = next(e for e in commands if e["file"].endswith(suffix))
        command = shlex.split(entry["command"])
        output_index = command.index("-o")
        del command[output_index:output_index + 2]
        command[command.index("-c")] = "-E"
        sources[suffix] = subprocess.run(
            command, cwd=entry["directory"], text=True, capture_output=True, check=True
        ).stdout

    if "fcntl set CLOEXEC" in sources["/lib/cf-socket.c"]:
        raise SystemExit("Unsupported close-on-exec path remains in compiled curl socket code")
    if len(re.findall(r"\bfcntl\s*\(sockfd,", sources["/lib/curlx/nonblock.c"])) != 2:
        raise SystemExit("Expected fcntl get/set operations in compiled nonblocking socket code")
    print("curl configuration passed: no close-on-exec; nonblocking get/set retained.")


if __name__ == "__main__":
    main()
