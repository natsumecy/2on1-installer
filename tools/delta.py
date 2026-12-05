"""Binary delta: target = ops over a source. Literals carry only bytes not found in the source.

Format (little-endian): b'2D01', u32 target size, u32 op count, then ops:
  0 COPY  u32 source offset, u32 length
  1 ADD   u32 length, bytes
  2 FILL  u8 byte, u32 length
"""
import struct

MIN = 8          # shortest copy worth an op
KEY = 8


def _index(src):
    idx = {}
    for i in range(0, len(src) - KEY + 1):
        k = src[i:i + KEY]
        l = idx.get(k)
        if l is None:
            idx[k] = [i]
        elif len(l) < 8:
            l.append(i)
    return idx


def encode(src, dst):
    idx = _index(src)
    ops, lit = [], bytearray()
    pos, expect = 0, 0

    def flush():
        if lit:
            ops.append((1, bytes(lit)))
            lit.clear()

    n = len(dst)
    while pos < n:
        # zero/byte runs
        run = 1
        while pos + run < n and dst[pos + run] == dst[pos] and run < 1 << 24:
            run += 1
        best, at = 0, 0
        cands = []
        if expect + MIN <= len(src):
            cands.append(expect)
        cands += idx.get(dst[pos:pos + KEY], [])
        for c in cands:
            l = 0
            while pos + l < n and c + l < len(src) and src[c + l] == dst[pos + l]:
                l += 1
            if l > best:
                best, at = l, c
        if run >= 16 and run > best:
            flush(); ops.append((2, dst[pos], run)); pos += run; continue
        if best >= MIN:
            flush(); ops.append((0, at, best)); pos += best; expect = at + best; continue
        lit.append(dst[pos]); pos += 1; expect += 1
    flush()
    out = bytearray(b'2D01' + struct.pack('<II', n, len(ops)))
    for op in ops:
        if op[0] == 0:
            out += struct.pack('<BII', 0, op[1], op[2])
        elif op[0] == 1:
            out += struct.pack('<BI', 1, len(op[1])) + op[1]
        else:
            out += struct.pack('<BBI', 2, op[1], op[2])
    return bytes(out)


def literal_bytes(delta):
    n, count = struct.unpack_from('<II', delta, 4)
    p, total = 12, 0
    for _ in range(count):
        t = delta[p]
        if t == 0: p += 9
        elif t == 1:
            l = struct.unpack_from('<I', delta, p + 1)[0]; total += l; p += 5 + l
        else: p += 6
    return total


def decode(src, delta):
    assert delta[:4] == b'2D01'
    n, count = struct.unpack_from('<II', delta, 4)
    out = bytearray()
    p = 12
    for _ in range(count):
        t = delta[p]
        if t == 0:
            o, l = struct.unpack_from('<II', delta, p + 1); out += src[o:o + l]; p += 9
        elif t == 1:
            l = struct.unpack_from('<I', delta, p + 1)[0]; out += delta[p + 5:p + 5 + l]; p += 5 + l
        else:
            b, l = struct.unpack_from('<BI', delta, p + 1); out += bytes([b]) * l; p += 6
    assert len(out) == n
    return bytes(out)
