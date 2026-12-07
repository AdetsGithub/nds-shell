#!/usr/bin/env python3
"""Serve one non-secret fixture for the physical DSi WPA2/SD smoke test."""
import argparse
from http.server import BaseHTTPRequestHandler, HTTPServer

PROBE = b"nds-shell hotspot probe OK\n"


class ProbeHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != "/probe.txt":
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/plain; charset=ascii")
        self.send_header("Content-Length", str(len(PROBE)))
        self.end_headers()
        self.wfile.write(PROBE)
        print(f"Probe delivered to {self.client_address[0]}", flush=True)

    def log_message(self, *_args):
        pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="10.42.0.1")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()
    with HTTPServer((args.bind, args.port), ProbeHandler) as server:
        print(f"Serving http://{args.bind}:{args.port}/probe.txt (Ctrl-C to stop)", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
