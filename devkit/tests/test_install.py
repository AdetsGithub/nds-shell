# SPDX-License-Identifier: MIT
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock
spec=importlib.util.spec_from_file_location("installer",Path(__file__).parents[1]/"host/install.py")
installer=importlib.util.module_from_spec(spec);spec.loader.exec_module(installer)
class InstallTests(unittest.TestCase):
    def test_verified_card_install_and_backup(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)/"repo";card=Path(directory)/"card";card.mkdir()
            (card/"BOOT.NDS").write_bytes(b"existing-boot")
            (card/"_nds/TWiLightMenu").mkdir(parents=True)
            (card/"NDS").mkdir();(card/"NDS/dsidev-launcher.nds").write_bytes(b"previous")
            output=root/"dist/blocksds-dsi-launcher";output.mkdir(parents=True)
            rom=b"fixture ROM";(output/"nds-shell.nds").write_bytes(rom)
            (output/"SHA256SUMS").write_text(hashlib.sha256(rom).hexdigest()+"  nds-shell.nds\n")
            (output/"source-changes.patch").write_text("")
            (output/"source-commit.txt").write_text("1234567\n")
            state=root/"local/dsidev";state.mkdir(parents=True);(state/"agent.cfg").write_text("test configuration")
            def command(argv,**_kwargs):
                if argv[0]=="findmnt":return json.dumps({"filesystems":[dict(target=str(card),source="/dev/test",options="rw")]})
                return "3555-1017\n"
            with mock.patch.object(installer.subprocess,"check_output",side_effect=command),mock.patch.object(installer.os,"sync"):
                with self.assertRaises(ValueError):installer.install(argparse.Namespace(card=card,uuid="wrong"),root)
                self.assertEqual((card/"NDS/dsidev-launcher.nds").read_bytes(),b"previous")
                installer.install(argparse.Namespace(card=card,uuid="3555-1017"),root)
            self.assertEqual((card/"NDS/dsidev-launcher.nds").read_bytes(),rom)
            self.assertEqual((card/"BOOT.NDS").read_bytes(),b"existing-boot")
            self.assertEqual(next((root/"local/deployments").glob("*/dsidev-launcher.nds")).read_bytes(),b"previous")
            self.assertEqual((card/"DSiDev/agent.cfg").read_text(),"test configuration")
