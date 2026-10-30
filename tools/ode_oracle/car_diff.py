#!/usr/bin/env python3
"""The original's Car (tools/ac_car_dump) against ours (rest_probe
--car-image), word by word, each differing word named by its field path in
acs.pdb's layouts (Car, its tyres, aeroMap…, and the four Suspensions).

    tools/ode_oracle/car_diff.py <acs.pdb> <original> <ours> [--all]

Pointers, vtables, std:: containers and strings are skipped (they differ by
nature); --all keeps them. A field ours does not hold shows as ours 0.
"""
import re, struct, subprocess, sys, os

HERE = os.path.dirname(os.path.abspath(__file__))
PDB_TYPE = os.path.join(HERE, '..', 'pdb_type.py')
_cache = {}

def layout(pdb, t):
    """[(offset, size, type, name)] of a PDB type, from pdb_type.py's table."""
    if t in _cache: return _cache[t]
    out = subprocess.run([sys.executable, PDB_TYPE, pdb, t], capture_output=True, text=True).stdout
    rows = []
    for line in out.splitlines():
        m = re.match(r'\| (0x[0-9a-f]+) \| (0x[0-9a-f]+) \| `?(.*?)`? \| `?(.*?)`? \|$', line)
        if m: rows.append((int(m.group(1), 16), int(m.group(2), 16), m.group(3), m.group(4)))
    _cache[t] = rows
    return rows

PRIM = {'float': 'f', 'int': 'i', 'unsigned int': 'I', 'double': 'd', 'bool': 'b', 'Speed': 'f', 'unsigned char': 'B'}

def flatten(pdb, t, base, path, out, depth=0):
    """Leaf fields of type t at byte offset base: out[offset] = (path, kind, size)."""
    for off, size, ty, name in layout(pdb, t):
        p = path + '.' + name.strip('*()') if path else name
        o = base + off
        skip = ty.endswith('*') or 'vtable' in ty or ty.startswith('std::') or 'basic_string' in ty
        if skip:
            out[o] = (p, 'skip', size)
            continue
        am = re.match(r'(.*)\[(\d+)\]$', ty)
        if am:
            et, n = am.group(1), int(am.group(2))
            es = size // n
            for i in range(n):
                if et in PRIM: out[o + i * es] = ('%s[%d]' % (p, i), PRIM[et], es)
                elif depth < 6: flatten(pdb, et, o + i * es, '%s[%d]' % (p, i), out, depth + 1)
            continue
        if ty in PRIM: out[o] = (p, PRIM[ty], size)
        elif ty in ('vec3f',):
            for i, c in enumerate('xyz'): out[o + 4 * i] = (p + '.' + c, 'f', 4)
        elif ty == 'mat44f':
            for i in range(16): out[o + 4 * i] = ('%s.M%d%d' % (p, i // 4 + 1, i % 4 + 1), 'f', 4)
        elif depth < 6 and layout(pdb, ty): flatten(pdb, ty, o, p, out, depth + 1)
        else: out[o] = (p + ' (' + ty + ')', 'x', size)

def value(b, kind, size):
    if kind == 'f' and size >= 4: return '%.9g' % struct.unpack_from('<f', b)[0]
    if kind == 'd' and size >= 8: return '%.17g' % struct.unpack_from('<d', b)[0]
    if kind in ('i', 'I') and size >= 4: return str(struct.unpack_from('<i' if kind == 'i' else '<I', b)[0])
    if kind in ('b', 'B'): return str(b[0])
    return b.hex()

def main():
    pdb, a_path, b_path = sys.argv[1:4]
    show_all = '--all' in sys.argv
    A, B = open(a_path, 'rb').read(), open(b_path, 'rb').read()
    sa = struct.unpack_from('<II', A, 8); sb = struct.unpack_from('<II', B, 8)
    print('original steps %u..%u, ours step %u' % (sa[0], sa[1], sb[0]))
    parts = [('Car', 16, 0x3f00)] + [('Suspension', 16 + 0x3f00 + 0x210 * i, 0x210) for i in range(4)]
    total = 0
    for idx, (t, start, size) in enumerate(parts):
        fields = {}
        flatten(pdb, t, 0, '', fields)
        label = t if idx == 0 else 'suspensions[%d]' % (idx - 1)
        for off in sorted(fields):
            p, kind, fsize = fields[off]
            if off >= size: continue
            n = min(fsize, 8) if kind not in ('skip', 'x') else fsize
            a = A[start + off:start + off + n]; b = B[start + off:start + off + n]
            if a == b: continue
            if kind == 'skip' and not show_all: continue
            total += 1
            print('  %s.%s (+0x%x): original %s  ours %s' % (label, p, off, value(a, kind, n), value(b, kind, n)))
    print('%d fields differ' % total)

main()
