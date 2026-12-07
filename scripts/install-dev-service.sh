#!/bin/bash
# Install a user service; only the hotspot address is exposed.
set -euo pipefail
root=$(CDPATH='' cd -- "$(dirname "$0")/.." && pwd)
"$root/scripts/dsidev" init
python3 - "$root" <<'PY'
from pathlib import Path
import sys
root=Path(sys.argv[1])
# systemd does its own argument expansion, so escape its metacharacters.
def quote(value):
    return '"'+str(value).replace('\\','\\\\').replace('"','\\"').replace('%','%%')+'"'
unit=Path.home()/'.config/systemd/user/dsidev.service'
unit.parent.mkdir(parents=True,exist_ok=True)
unit.write_text('[Unit]\nDescription=DSi development deployment service\n\n[Service]\n'+
    'Type=simple\nUMask=0077\nNoNewPrivileges=true\nPrivateTmp=true\n'+
    f'WorkingDirectory={str(root).replace(chr(37), chr(37)*2)}\n'+
    f'ExecStart=/usr/bin/python3 {quote(root/"devkit/host/dsidev.py")} --state {quote(root/"local/dsidev")} serve\n'+
    'Restart=on-failure\nRestartSec=5\nTimeoutStopSec=5\n\n[Install]\nWantedBy=default.target\n')
PY
systemctl --user daemon-reload
systemctl --user enable --now dsidev.service
