# SPDX-License-Identifier: MIT
import hashlib
import hmac
import importlib.util
from pathlib import Path
import struct
import tempfile
import time
import json
import types
from unittest import mock
import unittest

spec=importlib.util.spec_from_file_location("dsidev",Path(__file__).parents[1]/"host/dsidev.py")
host=importlib.util.module_from_spec(spec);spec.loader.exec_module(host)

class ProtocolTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.store=host.Store(self.tmp.name)
        self.key=bytes(range(32));self.nonce=bytes(range(16))
    def tearDown(self):
        self.store.db.close();self.tmp.cleanup()
    def request(self,seq,reply=0,code=0,result=b"",nonce=None):
        payload=b"\x09nds-shell\x07a7a2972"+struct.pack(">II",reply,code)+result
        return host.pack(self.key,b"request",nonce or self.nonce,seq,payload)
    def test_roundtrip_and_direction(self):
        frame=self.request(1)
        self.assertEqual(host.unpack(self.key,b"request",frame)[0],self.nonce)
        with self.assertRaises(ValueError):host.unpack(self.key,b"response",frame)
        changed=bytearray(frame);changed[-1]^=1
        with self.assertRaises(ValueError):host.unpack(self.key,b"request",changed)
    def test_lost_response_replay_and_completion(self):
        number=self.store.add(b"\0")
        frame=self.request(1)
        first=self.store.exchange(self.key,frame)
        self.assertEqual(first,self.store.exchange(self.key,frame))
        self.assertEqual(host.unpack(self.key,b"response",first)[2],struct.pack(">I",number)+b"\0")
        self.store.exchange(self.key,self.request(2,number,result=b"ready"))
        self.assertEqual(self.store.job(number)["state"],"done")
        with self.assertRaises(ValueError):self.store.exchange(self.key,frame)
        with self.assertRaises(ValueError):self.store.exchange(self.key,self.request(4))
    def test_restart_never_replays_sent_job(self):
        number=self.store.add(b"\x08apps/app/test.nds\0")
        self.store.exchange(self.key,self.request(1))
        self.store.exchange(self.key,self.request(1,nonce=b"x"*16))
        self.assertEqual(self.store.job(number)["code"],104)
    def test_server_restart_preserves_response(self):
        frame=self.request(1);response=self.store.exchange(self.key,frame)
        self.store.db.close();self.store=host.Store(self.tmp.name)
        self.assertEqual(self.store.exchange(self.key,frame),response)
    def test_paths(self):
        for path in ("../x","a//b","/x","a/","a.DDEV",".hidden","x:y","a/./b"):
            with self.assertRaises(ValueError):host.relative(path)
        self.assertEqual(host.relative("apps/nds-shell/abc/main.nds"),b"apps/nds-shell/abc/main.nds\0")
    def test_full_revision(self):
        revision = "0123456789abcdef" * 2 + "01234567"
        self.assertEqual(host.full_revision(revision), revision)
        for invalid in ("", "f9cefea", "a" * 39, "a" * 41, "G" * 40):
            with self.assertRaises(ValueError):
                host.full_revision(invalid)

    def test_limits(self):
        for frame in (b"",self.request(1)[:-1],b"x"*9000):
            with self.assertRaises(ValueError):self.store.exchange(self.key,frame)
        with self.assertRaises(ValueError):self.store.add(b"x"*9000)
    def test_control_replay_and_expiry(self):
        request=dict(nonce="a"*32,timestamp=time.time())
        self.store.authorize_control(request)
        with self.assertRaises(ValueError):self.store.authorize_control(request)
        with self.assertRaises(ValueError):self.store.authorize_control(dict(nonce="b"*32,timestamp=0))

    def test_client_waits_for_service_without_resending_request(self):
        (Path(self.tmp.name)/"key").write_text(self.key.hex())
        connection=mock.Mock()
        connection.connect.side_effect=[ConnectionRefusedError(),None]
        def request(method,path,body,headers):
            nonce=json.loads(body)["nonce"]
            response_body=json.dumps(dict(nonce=nonce,result=dict(ready=True))).encode()
            response=mock.Mock(status=200)
            response.read.return_value=response_body
            response.getheader.return_value=hmac.digest(self.key,b"control-response\0"+response_body,"sha256").hex()
            connection.getresponse.return_value=response
        connection.request.side_effect=request
        args=types.SimpleNamespace(state=self.tmp.name,host="127.0.0.1",port=8001,timeout=5)
        with mock.patch.object(host.http.client,"HTTPConnection",return_value=connection),mock.patch.object(host.time,"sleep"):
            self.assertEqual(host.Client(args).control(action="status"),dict(ready=True))
        self.assertEqual(connection.connect.call_count,2)
        self.assertEqual(connection.request.call_count,1)

    def test_png(self):
        raw=Path(self.tmp.name)/"top.rgb555";raw.write_bytes(b"\x1f\x00"*(256*192))
        target=raw.with_suffix(".png");host.png(raw,target)
        self.assertTrue(target.read_bytes().startswith(b"\x89PNG"))

if __name__=="__main__":unittest.main()
