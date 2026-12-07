#!/usr/bin/env python3
"""DSiDev host service and automation CLI. Standard library only. SPDX: MIT."""
import argparse
import fcntl
import hashlib
import hmac
import http.client
import http.server
import json
import os
from pathlib import Path, PurePosixPath
import secrets
import sqlite3
import struct
import sys
import threading
import time
import zlib

MAX_BODY = 8192
MAX_CONTROL = 12288
CHUNK = 4096
OPS = dict(ping=0, begin=1, write=2, finish=3, read=4, ls=5, delete=6,
           mkdir=7, launch=8, test=9, input=10, capture=11, end=12)


def relative(value, empty=False):
    if empty and value == "":
        return b"\0"
    if not value or len(value) > 160 or value.startswith("/") or value.endswith("/"):
        raise ValueError("invalid development path")
    for part in value.split("/"):
        if (not part or part.startswith(".") or part.endswith(".") or
                part.lower().endswith(".ddev") or
                any(c not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-" for c in part)):
            raise ValueError("invalid development path")
    return value.encode("ascii") + b"\0"


def full_revision(value):
    if len(value) != 40 or any(c not in "0123456789abcdef" for c in value):
        raise ValueError("revision must be a full 40-character hexadecimal git commit")
    return value


def pack(key, direction, nonce, sequence, payload):
    header = b"DDV1" + nonce + struct.pack(">QI", sequence, len(payload))
    signature = hmac.digest(key, direction + b"\0" + header + payload, "sha256")
    return header + signature + payload


def unpack(key, direction, data):
    if len(data) < 64 or len(data) > MAX_BODY + 64 or data[:4] != b"DDV1":
        raise ValueError("invalid frame")
    sequence, size = struct.unpack(">QI", data[20:32])
    if size != len(data) - 64:
        raise ValueError("invalid frame size")
    signature = hmac.digest(key, direction + b"\0" + data[:32] + data[64:], "sha256")
    if not hmac.compare_digest(data[32:64], signature):
        raise ValueError("authentication failed")
    return data[4:20], sequence, data[64:]


class Store:
    def __init__(self, directory):
        self.directory = Path(directory)
        self.lock = threading.Lock()
        self.db = sqlite3.connect(self.directory / "queue.sqlite", check_same_thread=False)
        self.db.execute("PRAGMA journal_mode=WAL")
        self.db.executescript("""
        CREATE TABLE IF NOT EXISTS jobs(id INTEGER PRIMARY KEY, command BLOB NOT NULL,
            state TEXT NOT NULL DEFAULT 'queued', code INTEGER, result BLOB, nonce BLOB);
        CREATE TABLE IF NOT EXISTS sessions(nonce BLOB PRIMARY KEY, seq INTEGER NOT NULL,
            request BLOB NOT NULL, response BLOB NOT NULL);
        CREATE TABLE IF NOT EXISTS device(id INTEGER PRIMARY KEY CHECK(id=1),
            app TEXT, revision TEXT, seen REAL, nonce BLOB);
        CREATE TABLE IF NOT EXISTS controls(nonce TEXT PRIMARY KEY, seen REAL NOT NULL);
        """)
        self.db.commit()

    def add(self, command):
        if not command or len(command) > CHUNK + 512:
            raise ValueError("command too large")
        with self.lock, self.db:
            cursor = self.db.execute("INSERT INTO jobs(command) VALUES (?)", (command,))
            return cursor.lastrowid

    def job(self, number):
        with self.lock:
            row = self.db.execute("SELECT state,code,result FROM jobs WHERE id=?", (number,)).fetchone()
        if row is None:
            raise ValueError("unknown job")
        return dict(id=number, state=row[0], code=row[1], result=(row[2] or b"").hex())

    def status(self):
        with self.lock:
            row = self.db.execute("SELECT app,revision,seen FROM device WHERE id=1").fetchone()
            pending = self.db.execute("SELECT count(*) FROM jobs WHERE state!='done'").fetchone()[0]
            identity = self.db.execute("SELECT nonce FROM device WHERE id=1").fetchone()
        return dict(app=row[0] if row else None, revision=row[1] if row else None,
                    age=time.time()-row[2] if row else None, pending=pending,
                    session=identity[0].hex() if identity else None)

    def authorize_control(self, request):
        nonce, timestamp = request["nonce"], request["timestamp"]
        if not isinstance(nonce, str) or len(nonce) != 32 or abs(time.time()-timestamp) > 60:
            raise ValueError("expired control request")
        with self.lock, self.db:
            self.db.execute("DELETE FROM controls WHERE seen < ?", (time.time()-120,))
            try:
                self.db.execute("INSERT INTO controls VALUES (?,?)", (nonce, time.time()))
            except sqlite3.IntegrityError as exc:
                raise ValueError("replayed control request") from exc

    def exchange(self, key, data):
        nonce, sequence, payload = unpack(key, b"request", data)
        if sequence < 1 or sequence > 2**63-1:
            raise ValueError("invalid sequence")
        # app/revision are length-prefixed ASCII, followed by last result.
        def string():
            nonlocal payload
            if not payload or payload[0] > len(payload)-1:
                raise ValueError("invalid identity")
            size, payload = payload[0], payload[1:]
            value, payload = payload[:size].decode("ascii"), payload[size:]
            if len(value) > 64 or any(not (c.isalnum() or c in "-_.") for c in value):
                raise ValueError("invalid identity")
            return value
        app, revision = string(), string()
        if len(payload) < 8 or len(payload) > CHUNK + 8:
            raise ValueError("invalid result")
        reply, code = struct.unpack(">II", payload[:8])
        result = payload[8:]
        request_hash = hashlib.sha256(data).digest()
        with self.lock, self.db:
            old = self.db.execute("SELECT seq,request,response FROM sessions WHERE nonce=?", (nonce,)).fetchone()
            if old:
                if sequence == old[0] and hmac.compare_digest(old[1], request_hash):
                    return old[2]
                if sequence != old[0]+1:
                    raise ValueError("replayed or out-of-order request")
            elif sequence != 1:
                raise ValueError("unknown session")
            previous = self.db.execute("SELECT nonce FROM device WHERE id=1").fetchone()
            if previous and previous[0] != nonce:
                # Never replay non-idempotent commands after a console restart.
                self.db.execute("UPDATE jobs SET state='done',code=104,result=? WHERE state='sent'",
                                (b"device restarted before acknowledgement",))
            self.db.execute("INSERT OR REPLACE INTO device VALUES (1,?,?,?,?)", (app, revision, time.time(), nonce))
            if reply:
                self.db.execute("UPDATE jobs SET state='done',code=?,result=? WHERE id=? AND nonce=? AND state='sent'",
                                (code, result, reply, nonce))
            job = self.db.execute("SELECT id,command FROM jobs WHERE state='sent' AND nonce=? ORDER BY id LIMIT 1", (nonce,)).fetchone()
            if not job:
                job = self.db.execute("SELECT id,command FROM jobs WHERE state='queued' ORDER BY id LIMIT 1").fetchone()
            command = struct.pack(">I", job[0]) + job[1] if job else b"\0\0\0\0"
            if job:
                self.db.execute("UPDATE jobs SET state='sent',nonce=? WHERE id=?", (nonce, job[0]))
            response = pack(key, b"response", nonce, sequence, command)
            self.db.execute("INSERT OR REPLACE INTO sessions VALUES (?,?,?,?)", (nonce, sequence, request_hash, response))
            return response


def credentials(directory):
    key = bytes.fromhex((Path(directory) / "key").read_text().strip())
    if len(key) != 32:
        raise ValueError("pairing key must contain 32 bytes")
    return key


def serve(args):
    key = credentials(args.state)
    store = Store(args.state)

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *_args):
            pass  # Do not log bodies, credentials or test data.

        def do_POST(self):
            self.connection.settimeout(10)
            try:
                size = int(self.headers.get("Content-Length", "-1"))
                if size < 0 or size > (MAX_CONTROL if self.path == "/v1/control" else MAX_BODY+64) or self.headers.get("Transfer-Encoding"):
                    raise ValueError("invalid body size")
                body = self.rfile.read(size)
                if len(body) != size:
                    raise ValueError("truncated body")
                if self.path == "/v1/exchange":
                    result = store.exchange(key, body)
                    mime = "application/octet-stream"
                else:
                    # Host-only control endpoint is authenticated separately.
                    signature = self.headers.get("X-DSiDev-Auth", "")
                    expected = hmac.digest(key, b"control\0"+body, "sha256").hex()
                    if not hmac.compare_digest(signature, expected):
                        raise ValueError("authentication failed")
                    request = json.loads(body)
                    store.authorize_control(request)
                    action = request["action"]
                    if self.path != "/v1/control":
                        raise ValueError("unknown endpoint")
                    if action == "status":
                        result = store.status()
                    elif action == "job":
                        result = store.job(int(request["id"]))
                    elif action == "enqueue":
                        result = {"id": store.add(bytes.fromhex(request["command"]))}
                    else:
                        raise ValueError("unknown action")
                    result = json.dumps({"nonce": request["nonce"], "result": result}).encode()
                    mime = "application/json"
                self.send_response(200)
                self.send_header("Content-Type", mime)
                self.send_header("Content-Length", str(len(result)))
                if mime == "application/json":
                    self.send_header("X-DSiDev-Auth", hmac.digest(key, b"control-response\0"+result, "sha256").hex())
                self.send_header("Connection", "close")
                self.end_headers()
                self.wfile.write(result)
            except (ValueError, KeyError, TypeError, UnicodeError, OSError, struct.error):
                self.send_error(400, "Invalid request")

    server = http.server.ThreadingHTTPServer((args.bind, args.port), Handler)
    server.daemon_threads = True
    print(json.dumps(dict(listening=args.bind, port=args.port)), flush=True)
    try:
        server.serve_forever()
    finally:
        server.server_close()
        store.db.close()


class Client:
    def __init__(self, args):
        self.key, self.host, self.port, self.timeout = credentials(args.state), args.host, args.port, args.timeout

    def control(self, **request):
        request.update(nonce=secrets.token_hex(16), timestamp=time.time())
        body = json.dumps(request).encode()
        headers = {"X-DSiDev-Auth": hmac.digest(self.key, b"control\0"+body, "sha256").hex(),
                   "Content-Type": "application/json"}
        conn = http.client.HTTPConnection(self.host, self.port, timeout=10)
        try:
            # A restarted user service may not have bound its socket yet. Retry
            # connection refusal only, before sending any mutating request.
            deadline = time.monotonic() + min(self.timeout, 5)
            while True:
                try:
                    conn.connect()
                    break
                except ConnectionRefusedError:
                    conn.close()
                    if time.monotonic() >= deadline:
                        raise
                    time.sleep(0.1)
            conn.request("POST", "/v1/control", body, headers)
            response = conn.getresponse()
            if response.status != 200:
                raise RuntimeError("host service rejected request")
            raw = response.read(MAX_CONTROL+1)
            expected = hmac.digest(self.key, b"control-response\0"+raw, "sha256").hex()
            if not hmac.compare_digest(response.getheader("X-DSiDev-Auth", ""), expected):
                raise RuntimeError("invalid host response authentication")
            value = json.loads(raw)
            if value["nonce"] != request["nonce"]:
                raise RuntimeError("replayed host response")
            return value["result"]
        finally:
            conn.close()

    def command(self, op, payload=b""):
        number = self.control(action="enqueue", command=(bytes([OPS[op]])+payload).hex())["id"]
        deadline = time.monotonic()+self.timeout
        while time.monotonic() < deadline:
            result = self.control(action="job", id=number)
            if result["state"] == "done":
                if result["code"]:
                    raise RuntimeError(f"device error {result['code']} for {op} (job {number})")
                return bytes.fromhex(result["result"])
            time.sleep(0.1)
        raise TimeoutError(f"job {number} remains queued or unacknowledged; inspect status before retrying")

    def upload(self, source, target):
        path = Path(source)
        size = path.stat().st_size
        if size > 16*1024*1024:
            raise ValueError("file exceeds 16 MiB")
        with path.open("rb") as source_file:
            digest = hashlib.file_digest(source_file, "sha256").digest()
        self.command("begin", relative(target)+struct.pack(">I", size)+digest)
        with path.open("rb") as f:
            offset = 0
            while chunk := f.read(CHUNK):
                self.command("write", struct.pack(">I", offset)+chunk)
                offset += len(chunk)
        self.command("finish")

    def download(self, source, target):
        temporary = Path(str(target)+".part")
        temporary.parent.mkdir(parents=True, exist_ok=True)
        with temporary.open("wb") as f:
            offset = 0
            while True:
                chunk = self.command("read", relative(source)+struct.pack(">I", offset))
                f.write(chunk)
                offset += len(chunk)
                if len(chunk) < CHUNK:
                    break
                if offset > 16*1024*1024:
                    raise ValueError("download exceeds limit")
            f.flush()
            os.fsync(f.fileno())
        temporary.replace(target)


def png(source, target):
    data = Path(source).read_bytes()
    if len(data) != 256*192*2:
        raise ValueError("invalid RGB555 screenshot")
    rows = bytearray()
    for y in range(192):
        rows.append(0)
        for x in range(256):
            v = struct.unpack_from("<H", data, (y*256+x)*2)[0]
            rows.extend(((v&31)*255//31, ((v>>5)&31)*255//31, ((v>>10)&31)*255//31))
    def chunk(kind, contents):
        return struct.pack(">I", len(contents))+kind+contents+struct.pack(">I", zlib.crc32(kind+contents))
    Path(target).write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR", struct.pack(">IIBBBBB",256,192,8,2,0,0,0))+
                             chunk(b"IDAT", zlib.compress(rows))+chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--state", default="local/dsidev")
    parser.add_argument("--host", default="10.42.0.1")
    parser.add_argument("--port", type=int, default=8001)
    parser.add_argument("--timeout", type=float, default=60)
    sub = parser.add_subparsers(dest="action", required=True)
    p = sub.add_parser("init")
    p.add_argument("--address", default="10.42.0.1")
    p = sub.add_parser("serve")
    p.add_argument("--bind", default="10.42.0.1")
    sub.add_parser("status")
    sub.add_parser("ping")
    p = sub.add_parser("job"); p.add_argument("id", type=int)
    for op in ("mkdir", "delete", "launch", "ls"):
        p = sub.add_parser(op); p.add_argument("path", nargs="?", default="")
    for op in ("put", "get", "png"):
        p = sub.add_parser(op); p.add_argument("source"); p.add_argument("target")
    p = sub.add_parser("test"); p.add_argument("name", default="smoke", nargs="?")
    p = sub.add_parser("input"); p.add_argument("buttons", type=lambda x:int(x,0)); p.add_argument("frames", type=int)
    p.add_argument("--x",type=int,default=0);p.add_argument("--y",type=int,default=0)
    p = sub.add_parser("capture");p.add_argument("directory")
    sub.add_parser("end")
    p = sub.add_parser("deploy");p.add_argument("app",choices=["nds-shell","DSiSSH"])
    p.add_argument("rom");p.add_argument("--revision",required=True);p.add_argument("--launch",action="store_true")
    args = parser.parse_args()
    if args.action == "init":
        directory = Path(args.state);directory.mkdir(parents=True,exist_ok=True,mode=0o700)
        key = directory/"key"
        if not key.exists():
            with open(key,"x",opener=lambda p,f:os.open(p,f,0o600)) as f:
                f.write(secrets.token_hex(32)+"\n")
        credentials(args.state)  # Validate before producing card config.
        config = directory/"agent.cfg"
        with open(config,"w",opener=lambda p,f:os.open(p,f,0o600)) as f:
            f.write(f"{args.address}\n{args.port}\n{key.read_text().strip()}\n")
        print(json.dumps(dict(config=str(config))))
        return
    if args.action == "serve":
        serve(args);return
    if args.action == "png":
        png(args.source,args.target);return
    # Serialize file/deployment transactions from independent automation processes.
    lock_file = (Path(args.state)/"client.lock").open("a")
    if args.action not in ("status", "job"):
        try:
            fcntl.flock(lock_file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise RuntimeError("another development transaction is active") from exc
    client = Client(args)
    if args.action == "status":
        result = client.control(action="status")
    elif args.action == "job":
        result = client.control(action="job",id=args.id)
    elif args.action == "put":
        client.upload(args.source,args.target);result={"uploaded":args.target}
    elif args.action == "get":
        client.download(args.source,args.target);result={"downloaded":args.target}
    elif args.action == "deploy":
        revision = full_revision(args.revision)
        deployment = secrets.token_hex(8)
        directory = f"apps/{args.app}/{deployment}"
        client.command("mkdir",relative(directory))
        client.upload(args.rom,directory+"/main.nds")
        manifest = dict(app=args.app,revision=revision,deployment=deployment,
                        rom=directory+"/main.nds",sha256=hashlib.sha256(Path(args.rom).read_bytes()).hexdigest())
        manifest_file = Path(args.state)/f"{deployment}.json"
        manifest_file.write_text(json.dumps(manifest,indent=2)+"\n")
        client.upload(manifest_file,directory+"/manifest.json")
        if args.launch:
            old = client.control(action="status")
            client.command("launch",relative(manifest["rom"]))
            deadline=time.monotonic()+60
            while time.monotonic()<deadline:
                status=client.control(action="status")
                if status["app"]==args.app and status["revision"]==revision and status["age"]<5 and status["session"]!=old["session"]:
                    manifest["healthy"]=True;break
                time.sleep(0.25)
            else:
                raise TimeoutError("ROM launch acknowledged but matching build did not report ready")
        result=manifest
    elif args.action in ("mkdir","delete","launch","ls"):
        result={"result":client.command(args.action,relative(args.path,empty=args.action=="ls")).decode("utf8")}
    elif args.action == "test":
        if len(args.name)>64 or not args.name.isascii():raise ValueError("invalid test name")
        result={"result":client.command("test",args.name.encode()+b"\0").decode()}
    elif args.action == "input":
        result={"result":client.command("input",struct.pack(">IIII",args.buttons,args.frames,args.x,args.y)).hex()}
    elif args.action == "capture":
        client.command("capture")
        directory=Path(args.directory);directory.mkdir(parents=True,exist_ok=True)
        for screen in ("top","bottom"):
            raw=directory/f"{screen}.rgb555"
            client.download(f"results/{screen}.rgb555",raw)
            png(raw,directory/f"{screen}.png")
        result={"screenshots":str(directory)}
    else:
        result={"result":client.command(args.action).decode()}
    print(json.dumps(result))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, TimeoutError) as exc:
        print(json.dumps({"error":str(exc)}),file=sys.stderr)
        sys.exit(1)
