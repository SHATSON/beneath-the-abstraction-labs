#!/usr/bin/python3
# server.py - a small HTTP/1.1 server for testing the client: keep-alive, Content-Length and
# chunked bodies. Usage: sudo ip netns exec b ./server.py 10.0.0.2 8080 [nodelay]
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"                     # keep connections open between requests
    disable_nagle_algorithm = "nodelay" in sys.argv   # sets TCP_NODELAY on each connection

    def do_GET(self):
        if self.path == "/chunked":
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            for part in (b"first chunk\n", b"second, longer chunk\n", b"x" * 300 + b"\n"):
                self.wfile.write(b"%x\r\n%s\r\n" % (len(part), part))
            self.wfile.write(b"0\r\n\r\n")             # the last chunk has size 0
        else:
            body = ("hello from %s\n" % self.path).encode()
            self.send_response(200 if self.path != "/missing" else 404)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    def log_message(self, fmt, *args):
        sys.stderr.write("server: %s\n" % (fmt % args))

ThreadingHTTPServer((sys.argv[1], int(sys.argv[2])), Handler).serve_forever()
