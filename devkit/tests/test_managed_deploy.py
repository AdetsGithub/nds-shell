# SPDX-License-Identifier: MIT
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock

spec = importlib.util.spec_from_file_location("managed", Path(__file__).parents[2] / "scripts/start-deploy.py")
managed = importlib.util.module_from_spec(spec)
spec.loader.exec_module(managed)


class ManagedDeploymentTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.build = self.root / "build"
        self.build.mkdir()
        self.data = b"ROM fixture" * 100
        (self.build / "nds-shell.nds").write_bytes(self.data)
        (self.build / "source-commit.txt").write_text("a" * 40 + "\n")
        (self.build / "source-changes.patch").write_bytes(b"")
        (self.build / "SHA256SUMS").write_text(hashlib.sha256(self.data).hexdigest() + "  nds-shell.nds\n")

    def tearDown(self):
        self.temporary.cleanup()

    def test_snapshot_and_managed_service(self):
        with mock.patch.object(managed.subprocess, "run") as run:
            request = managed.start(self.build, "nds-shell", self.root)
        command = run.call_args.args[0]
        self.assertEqual(command[0:2], ["systemd-run", "--user"])
        self.assertIn("--property=RemainAfterExit=yes", command)
        cli = command.index(str(self.root / "scripts/dsidev"))
        self.assertEqual(command[cli + 1:cli + 4], ["--timeout", "300", "deploy"])
        self.assertEqual(command[-3:], ["--revision", "a" * 40, "--launch"])
        snapshot = Path(request["snapshot"])
        self.assertEqual(snapshot.read_bytes(), self.data)
        self.assertEqual(snapshot.stat().st_mode & 0o777, 0o400)
        (self.build / "nds-shell.nds").write_bytes(b"later build")
        self.assertEqual(snapshot.read_bytes(), self.data)
        self.assertEqual(json.loads((snapshot.parent / "request.json").read_text()), request)

    def test_rejects_bad_provenance_before_service(self):
        for filename, data in (("source-commit.txt", b"a7a2972"),
                               ("source-changes.patch", b"uncommitted patch"),
                               ("SHA256SUMS", b"0" * 64 + b"  nds-shell.nds\n")):
            path = self.build / filename
            original = path.read_bytes()
            path.write_bytes(data)
            with mock.patch.object(managed.subprocess, "run") as run:
                with self.assertRaises(ValueError):
                    managed.start(self.build, "nds-shell", self.root)
                run.assert_not_called()
            path.write_bytes(original)

    def test_matching_symbols_survive_later_builds(self):
        data = b"\x7fELFdebug fixture"
        symbols = self.build / "nds-shell.elf"
        symbols.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        with (self.build / "SHA256SUMS").open("a") as output:
            output.write(digest + "  nds-shell.elf\n")
        with mock.patch.object(managed.subprocess, "run"):
            request = managed.start(self.build, "nds-shell", self.root)
        symbols.write_bytes(b"later build")
        snapshot = Path(request["symbols"])
        self.assertEqual(snapshot.read_bytes(), data)
        self.assertEqual(snapshot.stat().st_mode & 0o777, 0o400)
        self.assertEqual(request["symbols_sha256"], digest)

    def test_rejects_unverified_symbols_before_service(self):
        for data in (b"not ELF", b"\x7fELFwrong checksum"):
            (self.build / "nds-shell.elf").write_bytes(data)
            with mock.patch.object(managed.subprocess, "run") as run:
                with self.assertRaises(ValueError):
                    managed.start(self.build, "nds-shell", self.root)
                run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
