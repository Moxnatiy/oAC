"""A reader for MSF 7.00 program databases (acs.pdb), standard library only.

Used by pdb_info.py, pdb_type.py and pdb_sym.py. It reads what those tools need:
the stream directory, the PDB info stream, the TPI type records, the DBI module
list, the section headers and the public symbols. Layouts follow the PDB
format as LLVM documents it (llvm.org/docs/PDB); nothing here is from acs.exe.
"""
import struct
import uuid

MSF_MAGIC = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"

# Leaf kinds (CodeView).
LF_MODIFIER = 0x1001
LF_POINTER = 0x1002
LF_PROCEDURE = 0x1008
LF_MFUNCTION = 0x1009
LF_ARGLIST = 0x1201
LF_FIELDLIST = 0x1203
LF_BITFIELD = 0x1205
LF_METHODLIST = 0x1206
LF_BCLASS = 0x1400
LF_VBCLASS = 0x1401
LF_IVBCLASS = 0x1402
LF_INDEX = 0x1404
LF_VFUNCTAB = 0x1409
LF_ENUMERATE = 0x1502
LF_ARRAY = 0x1503
LF_CLASS = 0x1504
LF_STRUCTURE = 0x1505
LF_UNION = 0x1506
LF_ENUM = 0x1507
LF_MEMBER = 0x150D
LF_STMEMBER = 0x150E
LF_METHOD = 0x150F
LF_NESTTYPE = 0x1510
LF_ONEMETHOD = 0x1511

PROP_FWDREF = 0x80
PROP_HASUNIQUENAME = 0x200

# Simple (built-in) type indices below 0x1000: kind -> (name, size).
SIMPLE = {
    0x03: ("void", 0), 0x08: ("HRESULT", 4),
    0x10: ("signed char", 1), 0x20: ("unsigned char", 1),
    0x11: ("short", 2), 0x21: ("unsigned short", 2),
    0x12: ("long", 4), 0x22: ("unsigned long", 4),
    0x13: ("__int64", 8), 0x23: ("unsigned __int64", 8),
    0x30: ("bool", 1), 0x40: ("float", 4), 0x41: ("double", 8),
    0x68: ("int8_t", 1), 0x69: ("uint8_t", 1),
    0x70: ("char", 1), 0x71: ("wchar_t", 2),
    0x72: ("short", 2), 0x73: ("unsigned short", 2),
    0x74: ("int", 4), 0x75: ("unsigned int", 4),
    0x76: ("__int64", 8), 0x77: ("unsigned __int64", 8),
    0x7A: ("char16_t", 2), 0x7B: ("char32_t", 4),
}

ACCESS = {0: "", 1: "private", 2: "protected", 3: "public"}


def numeric(buf, off):
    """A CodeView numeric leaf: returns (value, new offset)."""
    (v,) = struct.unpack_from("<H", buf, off)
    off += 2
    if v < 0x8000:
        return v, off
    fmt = {0x8000: "<b", 0x8001: "<h", 0x8002: "<H", 0x8003: "<i", 0x8004: "<I",
           0x8009: "<q", 0x800A: "<Q"}.get(v)
    if fmt is None:
        raise ValueError("numeric leaf 0x%x not handled" % v)
    (value,) = struct.unpack_from(fmt, buf, off)
    return value, off + struct.calcsize(fmt)


def cstr(buf, off):
    end = buf.index(b"\0", off)
    return buf[off:end].decode("utf-8", "replace"), end + 1


class PDB:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()
        if not self.data.startswith(MSF_MAGIC):
            raise ValueError("not an MSF 7.00 file")
        (self.block_size, _, self.num_blocks, dir_bytes, _, block_map) = struct.unpack_from(
            "<IIIIII", self.data, len(MSF_MAGIC))
        nblocks = -(-dir_bytes // self.block_size)
        dir_blocks = struct.unpack_from("<%dI" % nblocks, self.data, block_map * self.block_size)
        directory = b"".join(self._block(b) for b in dir_blocks)[:dir_bytes]
        (n,) = struct.unpack_from("<I", directory, 0)
        sizes = struct.unpack_from("<%dI" % n, directory, 4)
        off = 4 + 4 * n
        self.streams = []
        for size in sizes:
            if size == 0xFFFFFFFF:
                self.streams.append(None)
                continue
            count = -(-size // self.block_size)
            blocks = struct.unpack_from("<%dI" % count, directory, off)
            off += 4 * count
            self.streams.append((size, blocks))
        self._types = None
        self._dbi = None

    def _block(self, i):
        return self.data[i * self.block_size:(i + 1) * self.block_size]

    def stream(self, i):
        entry = self.streams[i]
        if entry is None:
            return b""
        size, blocks = entry
        return b"".join(self._block(b) for b in blocks)[:size]

    # --- stream 1: PDB info -------------------------------------------------
    def info(self):
        s = self.stream(1)
        version, signature, age = struct.unpack_from("<III", s, 0)
        guid = uuid.UUID(bytes_le=s[12:28])
        return {"version": version, "signature": signature, "age": age, "guid": guid}

    # --- stream 2: TPI ------------------------------------------------------
    def types(self):
        """{type index: (kind, record bytes after the kind)}"""
        if self._types is None:
            s = self.stream(2)
            (_, header_size, begin, end, nbytes) = struct.unpack_from("<IIIII", s, 0)
            self.type_begin, self.type_end = begin, end
            self._types = {}
            off = header_size
            ti = begin
            while off < header_size + nbytes:
                length, kind = struct.unpack_from("<HH", s, off)
                self._types[ti] = (kind, s[off + 4:off + 2 + length])
                off += 2 + length
                ti += 1
        return self._types

    def type_count(self):
        self.types()
        return self.type_end - self.type_begin

    # --- stream 3: DBI ------------------------------------------------------
    def dbi(self):
        if self._dbi is not None:
            return self._dbi
        s = self.stream(3)
        (_, _, age, global_stream, build, public_stream, _, sym_stream, _,
         modi, secc, secmap, srcinfo, tsmap, _, dbghdr, ecsize, flags, machine) = struct.unpack_from(
            "<iIIHHHHHHiiiiiIiiHH", s, 0)
        off = 64
        modules = []
        end = off + modi
        while off < end:
            (sym_stream_i,) = struct.unpack_from("<H", s, off + 34)
            name, p = cstr(s, off + 64)
            obj, p = cstr(s, p)
            modules.append({"name": name, "obj": obj, "sym_stream": sym_stream_i})
            off = (p + 3) & ~3
        dbg_off = 64 + modi + secc + secmap + srcinfo + tsmap + ecsize
        dbg = struct.unpack_from("<%dH" % (dbghdr // 2), s, dbg_off)
        self._dbi = {"age": age, "machine": machine, "modules": modules,
                     "global_stream": global_stream, "public_stream": public_stream,
                     "sym_stream": sym_stream, "dbg_streams": dbg}
        return self._dbi

    def section_contributions(self):
        """[(section, offset, size, module index)] — the DBI section contribution
        substream (right after the module info): which module (object file)
        each piece of each section came from. V60 entries are 28 bytes, V2 32."""
        s = self.stream(3)
        modi, secc = struct.unpack_from("<ii", s, 24)
        off = 64 + modi
        (version,) = struct.unpack_from("<I", s, off)
        entry = 32 if version == 0xEFFE0000 + 20140516 else 28
        out = []
        p = off + 4
        while p + entry <= off + secc:
            sec, _, offset, size, _, mod = struct.unpack_from("<HHiiIH", s, p)
            out.append((sec, offset, size, mod))
            p += entry
        return out

    def sections(self):
        """[(name, virtual address)] from the section header stream (DBI debug header slot 5)."""
        idx = self.dbi()["dbg_streams"][5]
        s = self.stream(idx)
        out = []
        for i in range(len(s) // 40):
            name, _, va = struct.unpack_from("<8sII", s, 40 * i)
            out.append((name.rstrip(b"\0").decode("latin-1"), va))
        return out

    def publics(self):
        """[(name, segment, offset, flags)] — every S_PUB32 in the symbol record stream."""
        s = self.stream(self.dbi()["sym_stream"])
        out = []
        off = 0
        while off + 4 <= len(s):
            length, kind = struct.unpack_from("<HH", s, off)
            if kind == 0x110E:  # S_PUB32
                flags, offset, seg = struct.unpack_from("<IIH", s, off + 4)
                name, _ = cstr(s, off + 14)
                out.append((name, seg, offset, flags))
            off += 2 + length
        return out

    # --- types --------------------------------------------------------------
    def record(self, ti):
        return self.types().get(ti)

    def complete(self, ti):
        """Follow a forward reference to the complete class/struct/union/enum of that name."""
        rec = self.record(ti)
        if rec is None or rec[0] not in (LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM):
            return ti
        info = self.udt(ti)
        if not info["props"] & PROP_FWDREF:
            return ti
        return self.udt_by_name().get(info["name"], ti)

    def udt(self, ti):
        kind, b = self.record(ti)
        if kind in (LF_CLASS, LF_STRUCTURE):
            count, props, fields, derived, vshape = struct.unpack_from("<HHIII", b, 0)
            size, off = numeric(b, 16)
        elif kind == LF_UNION:
            count, props, fields = struct.unpack_from("<HHI", b, 0)
            size, off = numeric(b, 8)
        elif kind == LF_ENUM:
            count, props, utype, fields = struct.unpack_from("<HHII", b, 0)
            size, off = self.size_of(utype), 12
        else:
            raise ValueError("type 0x%x is not a UDT" % ti)
        name, _ = cstr(b, off)
        return {"kind": kind, "count": count, "props": props, "fields": fields, "size": size, "name": name}

    def udt_by_name(self):
        if not hasattr(self, "_by_name"):
            self._by_name = {}
            for ti, (kind, _) in self.types().items():
                if kind in (LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM):
                    u = self.udt(ti)
                    if not u["props"] & PROP_FWDREF:
                        self._by_name.setdefault(u["name"], ti)
        return self._by_name

    def fields(self, ti):
        """Every entry of a field list (following LF_INDEX continuations), as dicts."""
        out = []
        while ti:
            kind, b = self.record(ti)
            assert kind == LF_FIELDLIST
            ti = 0
            off = 0
            while off < len(b):
                (leaf,) = struct.unpack_from("<H", b, off)
                off += 2
                f = {"leaf": leaf}
                if leaf == LF_MEMBER:
                    attr, typ = struct.unpack_from("<HI", b, off)
                    f["offset"], off = numeric(b, off + 6)
                    f["name"], off = cstr(b, off)
                    f.update(attr=attr, type=typ)
                elif leaf == LF_STMEMBER:
                    attr, typ = struct.unpack_from("<HI", b, off)
                    f["name"], off = cstr(b, off + 6)
                    f.update(attr=attr, type=typ)
                elif leaf == LF_BCLASS:
                    attr, typ = struct.unpack_from("<HI", b, off)
                    f["offset"], off = numeric(b, off + 6)
                    f.update(attr=attr, type=typ)
                elif leaf in (LF_VBCLASS, LF_IVBCLASS):
                    attr, typ, vbptr = struct.unpack_from("<HII", b, off)
                    f["vbpoff"], off = numeric(b, off + 10)
                    f["vboff"], off = numeric(b, off)
                    f.update(attr=attr, type=typ)
                elif leaf == LF_VFUNCTAB:
                    _, typ = struct.unpack_from("<HI", b, off)
                    off += 6
                    f.update(type=typ)
                elif leaf == LF_METHOD:
                    count, mlist = struct.unpack_from("<HI", b, off)
                    f["name"], off = cstr(b, off + 6)
                    f.update(count=count, mlist=mlist)
                elif leaf == LF_ONEMETHOD:
                    attr, typ = struct.unpack_from("<HI", b, off)
                    off += 6
                    if (attr >> 2) & 7 in (4, 6):  # introducing virtual
                        (f["vbaseoff"],) = struct.unpack_from("<I", b, off)
                        off += 4
                    f["name"], off = cstr(b, off)
                    f.update(attr=attr, type=typ)
                elif leaf == LF_NESTTYPE:
                    _, typ = struct.unpack_from("<HI", b, off)
                    f["name"], off = cstr(b, off + 6)
                    f.update(type=typ)
                elif leaf == LF_ENUMERATE:
                    (attr,) = struct.unpack_from("<H", b, off)
                    f["value"], off = numeric(b, off + 2)
                    f["name"], off = cstr(b, off)
                    f.update(attr=attr)
                elif leaf == LF_INDEX:
                    (_, ti) = struct.unpack_from("<HI", b, off)
                    off += 6
                    continue
                else:
                    raise ValueError("field leaf 0x%x not handled" % leaf)
                out.append(f)
                while off < len(b) and b[off] > 0xF0:  # LF_PAD
                    off += b[off] & 0x0F
        return out

    def methods(self, mlist):
        """Entries of an LF_METHODLIST: [(attr, type, vbaseoff or None)]"""
        kind, b = self.record(mlist)
        out = []
        off = 0
        while off < len(b):
            attr, _, typ = struct.unpack_from("<HHI", b, off)
            off += 8
            vb = None
            if (attr >> 2) & 7 in (4, 6):
                (vb,) = struct.unpack_from("<I", b, off)
                off += 4
            out.append((attr, typ, vb))
        return out

    def size_of(self, ti):
        if ti < 0x1000:
            mode = (ti >> 8) & 0xF
            if mode == 6:
                return 8
            if mode == 4:
                return 4
            return SIMPLE.get(ti & 0xFF, ("?", 0))[1]
        kind, b = self.record(ti)
        if kind == LF_POINTER:
            (attrs,) = struct.unpack_from("<I", b, 4)
            return (attrs >> 13) & 0x3F
        if kind == LF_MODIFIER:
            return self.size_of(struct.unpack_from("<I", b, 0)[0])
        if kind == LF_ARRAY:
            return numeric(b, 8)[0]
        if kind == LF_BITFIELD:
            return self.size_of(struct.unpack_from("<I", b, 0)[0])
        if kind in (LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM):
            return self.udt(self.complete(ti))["size"]
        return 0

    def type_name(self, ti):
        if ti < 0x1000:
            mode = (ti >> 8) & 0xF
            base = SIMPLE.get(ti & 0xFF, ("simple_0x%x" % (ti & 0xFF), 0))[0]
            return base + " *" if mode else base
        rec = self.record(ti)
        if rec is None:
            return "type_0x%x" % ti
        kind, b = rec
        if kind == LF_POINTER:
            ref, attrs = struct.unpack_from("<II", b, 0)
            mode = (attrs >> 5) & 7
            sym = {1: " &", 3: " ::*", 4: " &&"}.get(mode, " *")
            if mode == 2:
                sym = " ::*"
            return self.type_name(ref) + sym
        if kind == LF_MODIFIER:
            typ, mods = struct.unpack_from("<IH", b, 0)
            q = ("const " if mods & 1 else "") + ("volatile " if mods & 2 else "")
            return q + self.type_name(typ)
        if kind == LF_ARRAY:
            elem, _ = struct.unpack_from("<II", b, 0)
            size, _ = numeric(b, 8)
            es = self.size_of(elem)
            return "%s[%s]" % (self.type_name(elem), size // es if es else "?")
        if kind == LF_BITFIELD:
            typ, length, pos = struct.unpack_from("<IBB", b, 0)
            return "%s : %d (bit %d)" % (self.type_name(typ), length, pos)
        if kind in (LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM):
            return self.udt(ti)["name"]
        if kind == LF_PROCEDURE:
            return "%s (*)(...)" % self.type_name(struct.unpack_from("<I", b, 0)[0])
        if kind == LF_MFUNCTION:
            rv, cls = struct.unpack_from("<II", b, 0)
            return "%s %s::(...)" % (self.type_name(rv), self.type_name(cls))
        return "leaf_0x%x" % kind

    def signature(self, ti):
        """'ret (args)' for an LF_PROCEDURE / LF_MFUNCTION."""
        kind, b = self.record(ti)
        if kind == LF_MFUNCTION:
            rv, cls, this, cc, attrs, nparms, arglist = struct.unpack_from("<IIIBBHI", b, 0)
        elif kind == LF_PROCEDURE:
            rv, cc, attrs, nparms, arglist = struct.unpack_from("<IBBHI", b, 0)
        else:
            return self.type_name(ti)
        _, ab = self.record(arglist)
        (n,) = struct.unpack_from("<I", ab, 0)
        args = [self.type_name(a) for a in struct.unpack_from("<%dI" % n, ab, 4)]
        return "%s (%s)" % (self.type_name(rv), ", ".join(args))
