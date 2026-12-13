#!/usr/bin/env python3
"""Fake Wokwi serial port, for testing the bridge WITHOUT Wokwi.

It behaves like Wokwi for VS Code's serial forwarding (rfc2217ServerPort): a TCP
server that starts every connection with Telnet/RFC2217 negotiation bytes,
prints some boot noise, then sends one firmware JSON line per interval.

    python3 tools/fake_wokwi_serial.py            # 127.0.0.1:4000, 1 line/s
    python3 tools/fake_wokwi_serial.py --interval 0.2 --port 4000

Standard library only. This is a dev tool, not part of the product.
"""
import argparse
import math
import socket
import threading
import time

IAC, WILL, DO, SB, SE = 0xFF, 0xFB, 0xFD, 0xFA, 0xF0
COM_PORT_OPTION = 0x2C


def negotiation() -> bytes:
    # What an RFC2217 server may send first: WILL COM-PORT-OPTION, then a
    # sub-negotiation (SIGNATURE), plus a bare NOP. The bridge must strip all of it.
    return (
        bytes([IAC, WILL, COM_PORT_OPTION])
        + bytes([IAC, DO, COM_PORT_OPTION])
        + bytes([IAC, SB, COM_PORT_OPTION, 0x00]) + b"Wokwi" + bytes([IAC, SE])
        + bytes([IAC, 0xF1])
    )


def serve(conn: socket.socket, interval: float) -> None:
    energy_wh = 0.0
    seq = 0
    t0 = time.monotonic()
    last = t0
    try:
        conn.sendall(negotiation())
        conn.sendall(b"ets Jul 29 2019 12:21:46\r\n")
        conn.sendall(b"VoltIQ fake serial (dev tool)\r\n")
        conn.sendall(b'{"seq":0,"uptime_ms":0,"voltage_v":2')  # connect mid-line: must not crash the bridge
        conn.sendall(b"\r\n")
        while True:
            time.sleep(interval)
            now = time.monotonic()
            t = now - t0
            v = round(220.0 + 40.0 * math.sin(t / 7.0), 1)
            i = round(0.25 + 0.25 * math.sin(t / 3.0), 3)
            p = round(v * i * 0.95, 1)
            energy_wh += p * (now - last) / 3600.0
            last = now
            line = (
                '{"seq":%d,"uptime_ms":%d,"voltage_v":%.1f,"current_a":%.3f,"power_w":%.1f,'
                '"energy_wh":%.4f,"power_factor":0.95,"frequency_hz":50.0}\r\n'
                % (seq, int(t * 1000), v, i, p, energy_wh)
            )
            # Telnet escapes a literal 0xFF as IAC IAC; JSON text has none, but
            # send in two chunks to exercise the bridge's line reassembly.
            data = line.encode()
            conn.sendall(data[:30])
            time.sleep(0.01)
            conn.sendall(data[30:])
            seq += 1
    except (BrokenPipeError, ConnectionResetError, OSError):
        pass
    finally:
        conn.close()


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=4000)
    ap.add_argument("--interval", type=float, default=1.0, help="seconds between lines")
    args = ap.parse_args()

    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((args.host, args.port))
    srv.listen(1)
    print(f"fake Wokwi serial on {args.host}:{args.port}, one line every {args.interval}s", flush=True)
    while True:
        conn, _ = srv.accept()
        print("client connected", flush=True)
        threading.Thread(target=serve, args=(conn, args.interval), daemon=True).start()


if __name__ == "__main__":
    main()
