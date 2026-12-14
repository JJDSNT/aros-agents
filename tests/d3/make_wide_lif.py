"""Write Agents-owned synthetic LIFM v1 models of a chosen width (SE1 A4.4).

Original code written from the format description in aros-inference
docs/build-e2.md at 814229f (MIT). Each model has C input channels and P
output pools: sensor i drives every neuron j with j % C == i, and every
node reports to one pool. No plastic coefficients.

usage: make_wide_lif.py OUTPUT CHANNELS POOLS
"""
from pathlib import Path
import struct
import sys

out, channels, pools = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
sensors, neurons = channels, pools
edges = [(s, j) for s in range(sensors) for j in range(neurons) if j % channels == s]
payload = bytearray(b"LIFM\x01\0\0\0")
payload += struct.pack("<7I6d", sensors, neurons, channels, pools, 0, len(edges), 2,
                       0, .99, .5, 4., -.05, .08)
for s in range(sensors):
    payload += struct.pack("<I3d", s, 1., .25, .125)
payload += struct.pack("<3d", 0, .5, 0) * neurons
offsets, at = [], 0
for node in range(sensors + neurons):
    offsets.append(at)
    at += sum(1 for s, _ in edges if s == node) if node < sensors else 0
offsets.append(at)
payload += struct.pack("<%dI" % len(offsets), *offsets)
for s, j in edges:
    payload += struct.pack("<2I2d", j, 65535, 2., 0.)
mapping = [s % pools for s in range(sensors)] + list(range(neurons))
payload += struct.pack("<%dI" % len(mapping), *mapping)
payload += struct.pack("<%dI" % pools, *(mapping.count(p) for p in range(pools)))
Path(out).write_bytes(payload)
