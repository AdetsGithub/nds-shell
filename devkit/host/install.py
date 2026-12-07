#!/usr/bin/env python3
"""Install the first development ROM without changing console boot configuration."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


def install(args, repository=None):
    mount = Path(args.card).resolve()
    root = Path(repository) if repository else Path(__file__).resolve().parents[2]
    info = subprocess.check_output(["findmnt", "-J", "-T", str(mount), "-o", "TARGET,SOURCE,OPTIONS"], text=True)
    filesystems = json.loads(info)["filesystems"]
    if len(filesystems) != 1 or Path(filesystems[0]["target"]) != mount:
        raise ValueError("card must be the root of a separately mounted filesystem")
    if "rw" not in filesystems[0]["options"].split(","):
        raise ValueError("card is not writable")
    source = filesystems[0]["source"]
    uuid = subprocess.check_output(["lsblk", "-dnro", "UUID", source], text=True).strip()
    if uuid != args.uuid:
        raise ValueError("card UUID does not match")
    if not (mount/"BOOT.NDS").is_file() or not (mount/"_nds/TWiLightMenu").is_dir():
        raise ValueError("expected console SD-card layout was not found")
    rom = root/"dist/blocksds-dsi-launcher/nds-shell.nds"
    expected = (rom.parent/"SHA256SUMS").read_text().split()[0]
    if hashlib.sha256(rom.read_bytes()).hexdigest() != expected:
        raise ValueError("launcher checksum mismatch")
    if (rom.parent/"source-changes.patch").stat().st_size:
        raise ValueError("commit source changes and rebuild before installing")
    state = root/"local/dsidev"
    config = state/"agent.cfg"
    if not config.is_file():
        raise ValueError("run scripts/dsidev init first")
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    backup = root/"local/deployments"/stamp
    backup.mkdir(parents=True, mode=0o700)
    files = [(rom, mount/"NDS/dsidev-launcher.nds"), (config, mount/"DSiDev/agent.cfg")]
    for original, target in files:
        parent = target.parent
        if target.is_symlink() or parent.is_symlink():
            raise ValueError("installation destination must not be a symlink")
        parent.mkdir(parents=True, exist_ok=True)
        if target.exists():
            shutil.copy2(target, backup/target.name)
        temporary = target.with_name(target.name+".tmp")
        with temporary.open("xb") as output:
            output.write(original.read_bytes());output.flush();os.fsync(output.fileno())
        temporary.replace(target)
        if target.read_bytes() != original.read_bytes():
            raise OSError("card read-back verification failed")
    (mount/"DSiDev/work").mkdir(exist_ok=True)
    os.sync()
    (backup/"installation.json").write_text(json.dumps(dict(uuid=uuid,sha256=expected,
        revision=(rom.parent/"source-commit.txt").read_text().strip(), read_back_verified=True),indent=2)+"\n")
    print(json.dumps(dict(installed="NDS/dsidev-launcher.nds",backup=str(backup),verified=True)))


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("card");parser.add_argument("--uuid",default="3555-1017")
    install(parser.parse_args())
