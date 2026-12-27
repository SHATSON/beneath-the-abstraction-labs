#!/usr/bin/python3
# evilhttp.py - an HTTP server that answers each path with a deliberately malformed response.
# Usage: sudo ip netns exec b ./evilhttp.py 10.0.0.2 8081
import socket, sys

bad = {
    b"/both": b"HTTP/1.1 200 OK\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n",
    b"/twolengths": b"HTTP/1.1 200 OK\r\nContent-Length: 5\r\nContent-Length: 50\r\n\r\nhello",
    b"/negative": b"HTTP/1.1 200 OK\r\nContent-Length: -1\r\n\r\n",
    b"/huge": b"HTTP/1.1 200 OK\r\nContent-Length: 99999999999999999999\r\n\r\n",
    b"/barelf": b"HTTP/1.1 200 OK\nContent-Length: 2\n\nhi",
    b"/badchunk": b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\nhello\r\n0\r\n\r\n",
    b"/spacename": b"HTTP/1.1 200 OK\r\nContent-Length : 2\r\n\r\nhi",
    b"/noLength": b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nthe body ends when the connection does",
}
ls = socket.socket()
ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
ls.bind((sys.argv[1], int(sys.argv[2])))
ls.listen()
while True:
    c, _ = ls.accept()
    req = c.recv(4096)
    path = req.split(b" ")[1] if b" " in req else b"/"
    c.sendall(bad.get(path, b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n"))
    c.close()                                  # one response per connection
