#!/usr/bin/env python3
"""Two op-3 world cases (oracle_case.h) field by field: the original's
(tools/ac_world_dump) against ours (rest_probe --world-case), or any two.

    tools/ode_oracle/world_diff.py <a.case> <b.case> [--all]

Prints, per body and per joint, every field whose bits differ, with both
values; --all also prints the dynamic ones (pose, velocities, forces), which
always differ between two runs at rest. Field names are ODE 0.13.1's
(objects.h, joints/*.h) at the offsets oracle_case.h copies.
"""
import struct, sys

def blob(p):
    d = open(p, 'rb').read(); n = struct.unpack_from('<I', d, 12)[0]; off = 16; out = []
    for _ in range(n):
        kind, cnt = struct.unpack_from('<II', d, off); out.append(list(struct.unpack_from('<%dI' % cnt, d, off + 8))); off += 8 + 4 * cnt
    return out

def patch_words(p):
    """{byte offset: word} from a patch."""
    w = {}; k = 0
    while k + 2 <= len(p):
        off, n = p[k], p[k + 1]
        for i in range(n): w[off + 4 * i] = p[k + 2 + i]
        k += 2 + n
    return w

BODY = [(0x38, 'flags', 'u'), (0x48, 'mass.mass', 'f')] + [(0x4c + 4 * i, 'mass.c[%d]' % i, 'f') for i in range(4)] + \
       [(0x5c + 4 * i, 'mass.I[%d]' % i, 'f') for i in range(12)] + [(0x8c + 4 * i, 'invI[%d]' % i, 'f') for i in range(12)] + \
       [(0xbc, 'invMass', 'f')] + [(0x150 + 4 * i, 'finite_rot_axis[%d]' % i, 'f') for i in range(4)] + \
       [(0x1a0 + 4 * i, 'dampingp[%d]' % i, 'f') for i in range(4)] + [(0x1b0, 'max_angular_speed', 'f')]
DYN = [(0xc0 + 4 * i, 'pos[%d]' % i, 'f') for i in range(4)] + [(0xd0 + 4 * i, 'R[%d]' % i, 'f') for i in range(12)] + \
      [(0x100 + 4 * i, 'q[%d]' % i, 'f') for i in range(4)] + [(0x110 + 4 * i, n, 'f') for i, n in enumerate(
          ['lvel.x', 'lvel.y', 'lvel.z', 'lvel.w', 'avel.x', 'avel.y', 'avel.z', 'avel.w', 'facc.x', 'facc.y', 'facc.z', 'facc.w',
           'tacc.x', 'tacc.y', 'tacc.z', 'tacc.w'])]
DBALL = [(0x30, 'flags', 'u')] + [(0x88 + 4 * i, 'anchor1[%d]' % i, 'f') for i in range(4)] + \
        [(0x98 + 4 * i, 'anchor2[%d]' % i, 'f') for i in range(4)] + [(0xa8, 'erp', 'f'), (0xac, 'cfm', 'f'), (0xb0, 'targetDistance', 'f')]
FIXED = [(0x30, 'flags', 'u')] + [(0x88 + 4 * i, 'qrel[%d]' % i, 'f') for i in range(4)] + \
        [(0x98 + 4 * i, 'offset[%d]' % i, 'f') for i in range(4)] + [(0xa8, 'erp', 'f'), (0xac, 'cfm', 'f')]

def val(w, kind):
    return '0x%08x' % w if kind == 'u' else '%.9g' % struct.unpack('<f', struct.pack('<I', w))[0]

def compare(label, fields, a, b):
    n = 0
    for off, name, kind in fields:
        if off in a and off in b and a[off] != b[off]:
            print('  %-10s %-20s %s  vs  %s' % (label, name, val(a[off], kind), val(b[off], kind))); n += 1
    return n

def main():
    A, B = blob(sys.argv[1]), blob(sys.argv[2]); show_all = '--all' in sys.argv
    nbA, njA = A[1][0], A[1][1]; nbB, njB = B[1][0], B[1][1]
    print('bodies %d vs %d, joints %d vs %d' % (nbA, nbB, njA, njB))
    total = 0
    for i in range(min(nbA, nbB)):
        a, b = patch_words(A[2 + i]), patch_words(B[2 + i])
        total += compare('body %d' % i, BODY + (DYN if show_all else []), a, b)
    ka, kb = 2 + nbA, 2 + nbB
    for j in range(min(njA, njB)):
        ha, hb = A[ka], B[kb]
        if ha != hb: print('  joint %d head differs: %s vs %s' % (j, ha, hb)); total += 1
        a, b = patch_words(A[ka + 1]), patch_words(B[kb + 1])
        total += compare('joint %d' % j, DBALL if ha[0] == 15 else FIXED, a, b)
        ka += 2; kb += 2
    print('%d differing field(s)' % total)

main()
