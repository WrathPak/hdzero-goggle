"""Starts the responder on loopback and resolves lumen.local through it."""
import socket
import struct
import subprocess
import sys
import time

PORT = 15353
server = subprocess.Popen(["./mdns_serve", str(PORT), "6"])
try:
    time.sleep(1.5)  # the responder joins once it sees the interface address
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(1.0)
    q = struct.pack(">HHHHHH", 0xBEEF, 0, 1, 0, 0, 0) + b"\x05lumen\x05local\x00" + struct.pack(">HH", 1, 1)
    reply = None
    for _ in range(4):
        s.sendto(q, ("127.0.0.1", PORT))
        try:
            reply, _ = s.recvfrom(512)
            break
        except socket.timeout:
            pass
    assert reply, "no reply"
    rid, flags, qd, an = struct.unpack(">HHHH", reply[:8])
    assert rid == 0xBEEF and flags == 0x8400 and qd == 1 and an == 1, (hex(rid), hex(flags), qd, an)
    assert socket.inet_ntoa(reply[-4:]) == "127.0.0.1", reply[-4:]

    s.sendto(q.replace(b"\x05lumen", b"\x05other"), ("127.0.0.1", PORT))
    try:
        s.recvfrom(512)
        sys.exit("answered a name that is not ours")
    except socket.timeout:
        pass
    print("mdns live: lumen.local -> 127.0.0.1, other names ignored")
finally:
    server.terminate()
