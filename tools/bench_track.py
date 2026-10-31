#!/usr/bin/env python3
"""The graphics page's track of the focused car from an ac_shm_log capture
(.oacshm), one row per logged record: seconds since the log's first record,
packetId, status, iCurrentTime, normalizedCarPosition, carCoordinates.

In the benchmark (a replay) the physics page is never written
(docs/research/04-benchmark.md), so the graphics page is what the original
publishes of the replayed car.

    tools/bench_track.py <log.oacshm> [--every n]

Offsets are SPageFileGraphic's (src/telemetry/include/telemetry/pages.h,
generated from acs.pdb); the file format is shm_log_format.h's.
"""
import struct
import sys


def records(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, freq, version, psize, gsize, ssize = struct.unpack_from("<8sqIIII", data, 0)
    pos = 32
    while pos + 16 <= len(data):
        qpc, size, page = struct.unpack_from("<qIB", data, pos)
        pos += 16
        yield qpc / freq, page, data[pos:pos + size]
        pos += size


def main():
    path = sys.argv[1]
    every = int(sys.argv[sys.argv.index("--every") + 1]) if "--every" in sys.argv else 1
    t0 = None
    print("t packetId status iCurrentTime normPos x y z")
    for i, (t, page, p) in enumerate(r for r in records(path) if r[1] == 1):
        if t0 is None:
            t0 = t
        if i % every:
            continue
        packet, status = struct.unpack_from("<ii", p, 0x0)
        cur, = struct.unpack_from("<i", p, 0x8c)
        norm, x, y, z = struct.unpack_from("<ffff", p, 0xf8)
        print(f"{t - t0:.4f} {packet} {status} {cur} {norm:.6f} {x:.4f} {y:.4f} {z:.4f}")


if __name__ == "__main__":
    main()
