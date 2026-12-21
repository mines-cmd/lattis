#!/usr/bin/env python3
"""A fake GitHub for screenshots of the sign-in (LATTIS_GITHUB_URL=http://127.0.0.1:<port>).

    tools/github-auth-demo.py <port> pending|expired|granted

pending keeps the code waiting, expired lets it run out at the first poll, granted signs in as octocat at the first
poll. Runs until killed.
"""
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer

port, mode = int(sys.argv[1]), sys.argv[2]
token = {"pending": {"error": "authorization_pending"},
         "expired": {"error": "expired_token"},
         "granted": {"access_token": "demo-token", "token_type": "bearer"}}[mode]


class Handler(BaseHTTPRequestHandler):
    def answer(self, body):
        data = json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if self.path == "/login/device/code":
            self.answer({"device_code": "demo", "user_code": "WDJB-MJHT",
                         "verification_uri": "https://github.com/login/device", "expires_in": 900, "interval": 1})
        else:
            self.answer(token)

    def do_GET(self):
        self.answer({"login": "octocat"})

    def log_message(self, *args):
        pass


HTTPServer(("127.0.0.1", port), Handler).serve_forever()
