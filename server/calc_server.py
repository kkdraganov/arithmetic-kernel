#!/usr/bin/env python3
"""Gateway between Unix socket clients and /dev/calc. Protocol: README.md."""

import errno
import fcntl
import itertools
import os
import socketserver
import struct

DEVICE = "/dev/calc"
SOCKET = "/tmp/calc.sock"

# Keep in sync with include/calc_ioctl.h.
CALC_IOC_COMPUTE = 0xC010CA01
CALC_IOC_LIST_OPS = 0x8104CA02
REQ = struct.Struct("=iiIi")                   # a, b, op, result
OPS_LIST = struct.Struct("=I" + "I8s4s" * 16)  # count, 16 x (op, name, symbol)

ERRORS = {errno.EDOM: "division by zero", errno.EOVERFLOW: "overflow"}
INT32 = range(-2**31, 2**31)

counter = itertools.count(1)


def list_ops(dev):
    """Return {name: (code, symbol)} for the operations the kernel supports."""
    buf = bytearray(OPS_LIST.size)
    fcntl.ioctl(dev, CALC_IOC_LIST_OPS, buf)
    count, *fields = OPS_LIST.unpack(buf)
    ops = {}
    for i in range(count):
        code, name, symbol = fields[3 * i:3 * i + 3]
        ops[name.rstrip(b"\0").decode()] = (code, symbol.rstrip(b"\0").decode())
    return ops


def compute(dev, code, a, b):
    """Return a OP b. Raises OSError with the kernel's errno on failure."""
    buf = bytearray(REQ.pack(a, b, code, 0))
    fcntl.ioctl(dev, CALC_IOC_COMPUTE, buf)
    return REQ.unpack(buf)[3]


def parse(fields, ops):
    """Return (name, a, b) for a valid "CALC <OP> <a> <b>" line, else None."""
    if len(fields) != 4 or fields[0] != "CALC" or fields[1] not in ops:
        return None
    try:
        a, b = int(fields[2]), int(fields[3])
    except ValueError:
        return None
    if a not in INT32 or b not in INT32:
        return None
    return fields[1], a, b


class Handler(socketserver.StreamRequestHandler):
    def send(self, line):
        self.wfile.write((line + "\n").encode("ascii"))

    def handle(self):
        n = next(counter)
        print(f"Client {n} connected!")
        try:
            try:
                # One open per client, so the kernel logs "Device opened!" per client.
                dev = open(DEVICE, "r+b", buffering=0)
            except OSError:
                self.send("ERR device not available")
                return
            with dev:
                ops = list_ops(dev)
                self.send("OPS " + " ".join(f"{name}:{sym}" for name, (_, sym) in ops.items()))
                for raw in self.rfile:
                    request = parse(raw.decode("ascii", "replace").split(), ops)
                    if request is None:
                        self.send("ERR invalid request")
                        continue
                    name, a, b = request
                    print(f"Client {n}: Received request {name}({a},{b}).")
                    self.send("ACK")
                    try:
                        result = compute(dev, ops[name][0], a, b)
                    except OSError as e:
                        self.send(f"ERR {ERRORS.get(e.errno, os.strerror(e.errno))}")
                        continue
                    print(f"Client {n}: Sending result!")
                    self.send(f"RESULT {result}")
        except (BrokenPipeError, ConnectionResetError):
            pass
        finally:
            print(f"Client {n} disconnected.")


def main():
    if os.path.exists(SOCKET):
        os.remove(SOCKET)
    with socketserver.ThreadingUnixStreamServer(SOCKET, Handler) as server:
        server.daemon_threads = True
        print(f"Listening on {SOCKET}")
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            os.remove(SOCKET)


if __name__ == "__main__":
    main()
