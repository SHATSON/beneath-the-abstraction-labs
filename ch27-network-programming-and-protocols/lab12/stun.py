# stun.py - just enough of STUN (RFC 8489) to learn your public address: a Binding request and
# a Binding success response carrying XOR-MAPPED-ADDRESS.
import os, socket, struct

MAGIC = 0x2112A442
BINDING_REQUEST, BINDING_SUCCESS = 0x0001, 0x0101
XOR_MAPPED_ADDRESS = 0x0020

def request():
    """A Binding request: type, length 0, magic cookie, 96-bit random transaction ID."""
    tid = os.urandom(12)
    return struct.pack(">HHI", BINDING_REQUEST, 0, MAGIC) + tid, tid

def response(tid, ip, port):
    """A Binding success response telling the client the address its request came from.
    The address is XORed with the magic cookie so that NATs that rewrite addresses they find
    in packets (some do!) can't mangle it."""
    xport = port ^ (MAGIC >> 16)
    xip = struct.unpack(">I", socket.inet_aton(ip))[0] ^ MAGIC
    attr = struct.pack(">HHBBHI", XOR_MAPPED_ADDRESS, 8, 0, 0x01, xport, xip)   # family 1 = IPv4
    return struct.pack(">HHI", BINDING_SUCCESS, len(attr), MAGIC) + tid + attr

def parse_response(data, tid):
    """Return (ip, port) from a Binding success response, or raise ValueError."""
    if len(data) < 20:
        raise ValueError("short message")
    mtype, mlen, magic = struct.unpack(">HHI", data[:8])
    if mtype != BINDING_SUCCESS or magic != MAGIC or data[8:20] != tid or 20 + mlen > len(data):
        raise ValueError("not our Binding success response")
    pos = 20
    while pos + 4 <= 20 + mlen:
        atype, alen = struct.unpack(">HH", data[pos:pos + 4])
        if atype == XOR_MAPPED_ADDRESS and alen == 8 and data[pos + 5] == 0x01:
            xport, xip = struct.unpack(">HI", data[pos + 6:pos + 12])
            return socket.inet_ntoa(struct.pack(">I", xip ^ MAGIC)), xport ^ (MAGIC >> 16)
        pos += 4 + (alen + 3) // 4 * 4                     # attributes are padded to 4 bytes
    raise ValueError("no XOR-MAPPED-ADDRESS")
