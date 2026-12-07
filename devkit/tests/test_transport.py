# SPDX-License-Identifier: MIT
"""Exercise actual C nonblocking transport and file core against the Python service."""
import ctypes
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
import types
import unittest

ROOT=Path(__file__).parents[2].resolve()
spec=importlib.util.spec_from_file_location("host",ROOT/"devkit/host/dsidev.py")
host=importlib.util.module_from_spec(spec);spec.loader.exec_module(host)

class TransportTests(unittest.TestCase):
    def test_real_c_agent_transfer_and_authenticated_http(self):
        library=ROOT/".cache/tests/ddev-transport.so"
        if not library.exists():self.skipTest("build transport fixture using check.sh")
        with tempfile.TemporaryDirectory() as directory:
            temporary=Path(directory);state=temporary/"host"
            subprocess.run([sys.executable,str(ROOT/"devkit/host/dsidev.py"),"--state",str(state),"init","--address","127.0.0.1"],check=True,stdout=subprocess.DEVNULL)
            with socket.socket() as sock:
                sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
            config=temporary/"sd:/DSiDev";config.mkdir(parents=True)
            (config/"agent.cfg").write_text(f"127.0.0.1\n{port}\n"+(state/"key").read_text())
            process=subprocess.Popen([sys.executable,str(ROOT/"devkit/host/dsidev.py"),"--state",str(state),"--port",str(port),"serve","--bind","127.0.0.1"],stdout=subprocess.PIPE)
            stopped=threading.Event();old=os.getcwd()
            try:
                self.assertTrue(process.stdout.readline())
                os.chdir(temporary)
                agent=ctypes.CDLL(str(library))
                agent.ddev_nds_startup_stage.restype=ctypes.c_char_p
                correct=(config/"agent.cfg").read_text()
                (config/"agent.cfg").write_text("incomplete\n")
                self.assertNotEqual(agent.ddev_nds_init(b"launcher",b"1234567",None),0)
                self.assertEqual(agent.ddev_nds_startup_stage(),b"read pairing config")
                (config/"agent.cfg").write_text(correct)
                self.assertEqual(agent.ddev_nds_init(b"nds-shell",b"1234567",None),0)
                def poll():
                    while not stopped.is_set():agent.ddev_nds_tick();time.sleep(.001)
                worker=threading.Thread(target=poll);worker.start()
                client=host.Client(types.SimpleNamespace(state=state,host="127.0.0.1",port=port,timeout=10))
                self.assertEqual(client.command("ping"),b"ready")
                client.command("mkdir",host.relative("data"))
                source=temporary/"source.bin";source.write_bytes(bytes(range(256))*37)
                client.upload(source,"data/fixture.bin")
                target=temporary/"readback.bin";client.download("data/fixture.bin",target)
                self.assertEqual(source.read_bytes(),target.read_bytes())
                self.assertEqual(client.command("ls",host.relative("data")),b"fixture.bin\n")
                client.command("delete",host.relative("data/fixture.bin"))
                self.assertEqual(client.command("ls",host.relative("data")),b"")
                status=client.control(action="status");self.assertEqual(status["app"],"nds-shell")
                # Crypto implementation interoperates with hashlib/HMAC through every exchange.
                self.assertLess(status["age"],5)
                process.terminate();process.wait(timeout=5);process.stdout.close()
                process=subprocess.Popen([sys.executable,str(ROOT/"devkit/host/dsidev.py"),"--state",str(state),"--port",str(port),"serve","--bind","127.0.0.1"],stdout=subprocess.PIPE)
                self.assertTrue(process.stdout.readline())
                self.assertEqual(client.command("ping"),b"ready")
                process.terminate();process.wait(timeout=5)
                time.sleep(2.5)  # The idle client encounters a refused connection.
                agent.test_advance(31000)
                deadline=time.monotonic()+2
                while not agent.test_reconnects() and time.monotonic()<deadline:time.sleep(.01)
                self.assertGreater(agent.test_reconnects(),0)
            finally:
                stopped.set()
                if 'worker' in locals():worker.join(timeout=5)
                if 'agent' in locals():agent.ddev_nds_stop()
                os.chdir(old);process.terminate();process.wait(timeout=5)
                process.stdout.close()

if __name__=="__main__":unittest.main()
