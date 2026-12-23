"""Copy the data packs out of an official 2on1-installer.nro into romfs/ (they are not in the
repository).  usage: extract_packs.py <2on1-installer.nro> <romfs dir>"""
import os, struct, sys

d = open(sys.argv[1], 'rb').read()
assert d[0x10:0x14] == b'NRO0', 'not an NRO'
a = struct.unpack_from('<I', d, 0x18)[0]                      # asset header follows the NRO
assert d[a:a + 4] == b'ASET', 'NRO has no assets'
off, size = struct.unpack_from('<QQ', d, a + 0x28)            # romfs
r = d[a + off:a + off + size]
files, data = struct.unpack_from('<Q', r, 0x38)[0], struct.unpack_from('<Q', r, 0x48)[0]
fsize = struct.unpack_from('<Q', r, 0x40)[0]
os.makedirs(sys.argv[2], exist_ok=True)
pos, found = files, 0
while pos < files + fsize:
    _, _, start, length, _, nlen = struct.unpack_from('<IIQQII', r, pos)
    name = r[pos + 32:pos + 32 + nlen].decode()
    if name.endswith('.pack.z') and name == os.path.basename(name):
        with open(os.path.join(sys.argv[2], name), 'wb') as f:
            f.write(r[data + start:data + start + length])
        print(name, length)
        found += 1
    pos += 32 + (nlen + 3 & ~3)
assert found, 'no data packs in this NRO'
