#!/usr/bin/env python3
"""Snapshot a built ROM and start a durable user-service deployment. SPDX: MIT."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[1]
ROMS = {"nds-shell": "nds-shell.nds", "DSiSSH": "DSiSSH-dev.nds"}


def start(build, app, root=ROOT):
    build, root = Path(build).resolve(), Path(root).resolve()
    name = ROMS[app]
    revision = (build / "source-commit.txt").read_text().strip()
    if not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("build provenance must contain a full git commit")
    if (build / "source-changes.patch").read_bytes():
        raise ValueError("commit source changes and rebuild before deployment")
    rom = build / name
    if not 512 <= rom.stat().st_size <= 16 * 1024 * 1024:
        raise ValueError("ROM must be 512 bytes to 16 MiB")
    data = rom.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    checksums = [line.split() for line in (build / "SHA256SUMS").read_text().splitlines()]
    matches = [line[0] for line in checksums if len(line) == 2 and line[1].lstrip("*") == name]
    if matches != [digest]:
        raise ValueError("ROM does not match its recorded build checksum")
    identity = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S").lower() + "-" + secrets.token_hex(4)
    unit = "dsidev-deploy-" + identity
    directory = root / "local/dsidev/tasks" / identity
    directory.mkdir(parents=True, mode=0o700)
    snapshot = directory / name
    with snapshot.open("xb") as output:
        output.write(data)
    snapshot.chmod(0o400)
    result, errors = directory / "result.json", directory / "errors.log"
    request = dict(unit=unit + ".service", app=app, revision=revision, sha256=digest,
                   source=str(rom), snapshot=str(snapshot), result=str(result), errors=str(errors))
    (directory / "request.json").write_text(json.dumps(request, indent=2) + "\n")
    command = ["systemd-run", "--user", "--unit=" + unit,
               "--property=WorkingDirectory=" + str(root), "--property=RemainAfterExit=yes",
               "--property=UMask=0077", "--property=StandardOutput=file:" + str(result),
               "--property=StandardError=file:" + str(errors),
               str(root / "scripts/dsidev"), "deploy", app, str(snapshot),
               "--revision", revision, "--launch"]
    subprocess.run(command, check=True, capture_output=True, text=True)
    return request


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", choices=ROMS)
    parser.add_argument("build", type=Path, help="directory with ROM, checksums and provenance")
    args = parser.parse_args()
    os.umask(0o077)
    try:
        print(json.dumps(start(args.build, args.app)))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(json.dumps(dict(error=str(error))), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
