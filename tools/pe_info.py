#!/usr/bin/env python3
"""Sections, entropy, entry point, imports and the RSDS (PDB) record of a PE file.

    tools/pe_info.py "Game Files/acs.exe"
    tools/pe_info.py "Game Files/acs.exe" --imports

Standard library only. Reads the file in place; writes nothing.
"""
import argparse
import math
import struct
import sys
import uuid


def entropy(data):
    if not data:
        return 0.0
    counts = [0] * 256
    for b in data:
        counts[b] += 1
    n = len(data)
    return -sum(c / n * math.log2(c / n) for c in counts if c)


class PE:
    def __init__(self, data):
        self.data = data
        if data[:2] != b"MZ":
            raise ValueError("no MZ header")
        (self.e_lfanew,) = struct.unpack_from("<I", data, 0x3C)
        if data[self.e_lfanew:self.e_lfanew + 4] != b"PE\0\0":
            raise ValueError("no PE signature")
        coff = self.e_lfanew + 4
        (self.machine, self.nsections, self.timestamp, _, _,
         self.opt_size, self.characteristics) = struct.unpack_from("<HHIIIHH", data, coff)
        opt = coff + 20
        (self.magic,) = struct.unpack_from("<H", data, opt)
        self.pe32plus = self.magic == 0x20B
        (self.entry_rva,) = struct.unpack_from("<I", data, opt + 16)
        if self.pe32plus:
            (self.image_base,) = struct.unpack_from("<Q", data, opt + 24)
            dd = opt + 112
        else:
            (self.image_base,) = struct.unpack_from("<I", data, opt + 28)
            dd = opt + 96
        (ndirs,) = struct.unpack_from("<I", data, dd - 4)
        self.dirs = [struct.unpack_from("<II", data, dd + 8 * i) for i in range(ndirs)]
        sec = opt + self.opt_size
        self.sections = []
        for i in range(self.nsections):
            name, vsize, va, rsize, rptr = struct.unpack_from("<8sIIII", data, sec + 40 * i)
            (chars,) = struct.unpack_from("<I", data, sec + 40 * i + 36)
            self.sections.append((name.rstrip(b"\0").decode("latin-1"), va, vsize, rptr, rsize, chars))

    def rva_to_off(self, rva):
        for _, va, vsize, rptr, rsize, _ in self.sections:
            if va <= rva < va + max(vsize, rsize):
                return rptr + (rva - va)
        return None

    def cstr(self, off):
        end = self.data.index(b"\0", off)
        return self.data[off:end].decode("latin-1")

    def section_of(self, rva):
        for name, va, vsize, _, rsize, _ in self.sections:
            if va <= rva < va + max(vsize, rsize):
                return name
        return None

    def rsds(self):
        if len(self.dirs) <= 6 or not self.dirs[6][0]:
            return None
        rva, size = self.dirs[6]
        off = self.rva_to_off(rva)
        for i in range(size // 28):
            _, _, _, _, typ, dsize, _, dptr = struct.unpack_from("<IIHHIIII", self.data, off + 28 * i)
            if typ == 2 and self.data[dptr:dptr + 4] == b"RSDS":
                guid = uuid.UUID(bytes_le=self.data[dptr + 4:dptr + 20])
                (age,) = struct.unpack_from("<I", self.data, dptr + 20)
                return guid, age, self.cstr(dptr + 24)
        return None

    def imports(self):
        if len(self.dirs) <= 1 or not self.dirs[1][0]:
            return []
        off = self.rva_to_off(self.dirs[1][0])
        result = []
        while True:
            ilt, _, _, name_rva, iat = struct.unpack_from("<IIIII", self.data, off)
            if not name_rva:
                break
            dll = self.cstr(self.rva_to_off(name_rva))
            names = []
            p = self.rva_to_off(ilt or iat)
            width, flag = (8, 1 << 63) if self.pe32plus else (4, 1 << 31)
            while True:
                (entry,) = struct.unpack_from("<Q" if self.pe32plus else "<I", self.data, p)
                if not entry:
                    break
                if entry & flag:
                    names.append("#%d" % (entry & 0xFFFF))
                else:
                    names.append(self.cstr(self.rva_to_off(entry & 0x7FFFFFFF) + 2))
                p += width
            result.append((dll, names))
            off += 20
        return result


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pe")
    ap.add_argument("--imports", action="store_true", help="list every imported function")
    args = ap.parse_args()
    with open(args.pe, "rb") as f:
        data = f.read()
    pe = PE(data)
    print("file: %s (%d bytes)" % (args.pe, len(data)))
    print("machine: 0x%04x  %s  timestamp: %d" % (pe.machine, "PE32+" if pe.pe32plus else "PE32", pe.timestamp))
    print("image base: 0x%x" % pe.image_base)
    print("entry point: rva 0x%x (va 0x%x) in %s" % (pe.entry_rva, pe.image_base + pe.entry_rva, pe.section_of(pe.entry_rva)))
    print("sections:")
    print("  %-8s %10s %10s %10s %10s %10s %7s" % ("name", "va", "vsize", "rawptr", "rawsize", "chars", "entropy"))
    for name, va, vsize, rptr, rsize, chars in pe.sections:
        e = entropy(data[rptr:rptr + rsize])
        print("  %-8s %10x %10x %10x %10x %10x %7.2f" % (name, va, vsize, rptr, rsize, chars, e))
    r = pe.rsds()
    if r:
        print("RSDS: guid %s age %d pdb %s" % r)
    else:
        print("RSDS: none")
    imps = pe.imports()
    print("imports: %d DLLs, %d functions" % (len(imps), sum(len(n) for _, n in imps)))
    for dll, names in imps:
        print("  %s (%d)" % (dll, len(names)))
        if args.imports:
            for n in names:
                print("    " + n)


if __name__ == "__main__":
    sys.exit(main())
