"""Compress a data pack for romfs (the app inflates it at start-up): b'2OZ1', u32 size of the pack,
then the pack as one zlib stream (level 9). A pack shrinks to about a quarter.
usage: zpack.py <in.pack> <out.pack.z>"""
import struct, sys, zlib

d = open(sys.argv[1], 'rb').read()
assert d[:4] == b'2O1P', 'not a data pack'
z = b'2OZ1' + struct.pack('<I', len(d)) + zlib.compress(d, 9)
open(sys.argv[2], 'wb').write(z)
print('%s: %d KB -> %d KB' % (sys.argv[2], len(d) // 1024, len(z) // 1024))
