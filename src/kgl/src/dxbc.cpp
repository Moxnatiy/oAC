#include "kgl/dxbc.h"

#include <cstring>

namespace oac::kgl::dxbc {
namespace {

// A bounds-checked little-endian reader over one chunk.
class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}
    bool u32(std::size_t at, std::uint32_t& out) const {
        if (at + 4 > size_) return false;
        std::memcpy(&out, data_ + at, 4);
        return true;
    }
    bool u8(std::size_t at, std::uint8_t& out) const {
        if (at >= size_) return false;
        out = data_[at];
        return true;
    }
    bool cstr(std::size_t at, std::string& out) const {
        if (at >= size_) return false;
        const void* end = std::memchr(data_ + at, 0, size_ - at);
        if (end == nullptr) return false;
        out.assign(reinterpret_cast<const char*>(data_ + at), static_cast<const std::uint8_t*>(end) - (data_ + at));
        return true;
    }
    std::size_t size() const { return size_; }

private:
    const std::uint8_t* data_;
    std::size_t size_;
};

bool parseReflection(const Reader& r, Reflection& out) {
    // The RDEF header: constant buffers (count, offset), bindings (count,
    // offset), the target word, flags, the creator string.
    std::uint32_t cbCount, cbOffset, bindCount, bindOffset, target, flags, creator;
    if (!r.u32(0, cbCount) || !r.u32(4, cbOffset) || !r.u32(8, bindCount) || !r.u32(12, bindOffset) || !r.u32(16, target) ||
        !r.u32(20, flags) || !r.u32(24, creator))
        return false;
    out.target = target;
    if (!r.cstr(creator, out.creator)) return false;
    // Shader Model 5 adds an RD11 block and wider variable records.
    const bool sm5 = ((target >> 8) & 0xff) >= 5;
    const std::size_t varStride = sm5 ? 40 : 24;
    for (std::uint32_t i = 0; i < bindCount; ++i) {
        const std::size_t at = bindOffset + 32u * i;
        Binding b;
        std::uint32_t name;
        if (!r.u32(at, name) || !r.u32(at + 4, b.type) || !r.u32(at + 8, b.returnType) || !r.u32(at + 12, b.dimension) ||
            !r.u32(at + 16, b.samples) || !r.u32(at + 20, b.bindPoint) || !r.u32(at + 24, b.bindCount) ||
            !r.u32(at + 28, b.flags) || !r.cstr(name, b.name))
            return false;
        out.bindings.push_back(b);
    }
    for (std::uint32_t i = 0; i < cbCount; ++i) {
        const std::size_t at = cbOffset + 24u * i;
        ConstantBuffer cb;
        std::uint32_t name, varCount, varOffset, cbFlags;
        if (!r.u32(at, name) || !r.u32(at + 4, varCount) || !r.u32(at + 8, varOffset) || !r.u32(at + 12, cb.size) ||
            !r.u32(at + 16, cbFlags) || !r.u32(at + 20, cb.type) || !r.cstr(name, cb.name))
            return false;
        for (std::uint32_t v = 0; v < varCount; ++v) {
            const std::size_t va = varOffset + varStride * v;
            Variable var;
            std::uint32_t vname;
            if (!r.u32(va, vname) || !r.u32(va + 4, var.offset) || !r.u32(va + 8, var.size) || !r.u32(va + 12, var.flags) ||
                !r.cstr(vname, var.name))
                return false;
            cb.variables.push_back(var);
        }
        out.constantBuffers.push_back(std::move(cb));
    }
    return true;
}

bool parseSignature(const Reader& r, std::vector<SignatureElement>& out) {
    // The header: the element count, a constant 8; then 24-byte elements.
    std::uint32_t count;
    if (!r.u32(0, count)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t at = 8 + 24u * i;
        SignatureElement e;
        std::uint32_t name;
        if (!r.u32(at, name) || !r.u32(at + 4, e.semanticIndex) || !r.u32(at + 8, e.systemValue) ||
            !r.u32(at + 12, e.componentType) || !r.u32(at + 16, e.reg) || !r.u8(at + 20, e.mask) || !r.u8(at + 21, e.rwMask) ||
            !r.cstr(name, e.semanticName))
            return false;
        out.push_back(e);
    }
    return true;
}

// The program: a token stream of dwords.
class Tokens {
public:
    Tokens(const std::uint32_t* t, std::size_t n) : t_(t), n_(n) {}
    bool next(std::uint32_t& out) {
        if (pos_ >= n_) return false;
        out = t_[pos_++];
        return true;
    }
    std::size_t pos() const { return pos_; }
    void seek(std::size_t p) { pos_ = p; }

private:
    const std::uint32_t* t_;
    std::size_t n_;
    std::size_t pos_ = 0;
};

bool parseOperand(Tokens& t, Operand& o, int depth = 0) {
    if (depth > 4) return false;
    std::uint32_t tok;
    if (!t.next(tok)) return false;
    const std::uint32_t comps = tok & 3; // 0, 1, 4, N
    o.numComponents = comps == 0 ? 0 : comps == 1 ? 1 : comps == 2 ? 4 : 0;
    if (comps == 3) return false; // N components: not in Shader Model 4's vertex and pixel programs
    if (o.numComponents == 4) {
        o.selectionMode = (tok >> 2) & 3;
        if (o.selectionMode == 0) {
            o.mask = static_cast<std::uint8_t>((tok >> 4) & 0xf);
        } else if (o.selectionMode == 1) {
            for (int i = 0; i < 4; ++i) o.swizzle[i] = static_cast<std::uint8_t>((tok >> (4 + 2 * i)) & 3);
        } else if (o.selectionMode == 2) {
            const std::uint8_t c = static_cast<std::uint8_t>((tok >> 4) & 3);
            for (int i = 0; i < 4; ++i) o.swizzle[i] = c;
        } else {
            return false;
        }
    }
    o.type = (tok >> 12) & 0xff;
    const std::uint32_t dims = (tok >> 20) & 3;
    std::uint32_t rep[3] = {(tok >> 22) & 7, (tok >> 25) & 7, (tok >> 28) & 7};
    if (tok & 0x80000000u) {
        // Extended operand token: type 1 carries the source modifier.
        std::uint32_t ext;
        if (!t.next(ext)) return false;
        if ((ext & 0x3f) == 1) o.modifier = (ext >> 6) & 0xff;
        if (ext & 0x80000000u) return false; // a second extension: not expected
    }
    if (o.type == 4 || o.type == 5) {
        // Immediates: one or four values (64-bit ones would be two dwords each).
        if (o.type == 5) return false;
        const int n = o.numComponents == 1 ? 1 : 4;
        for (int i = 0; i < n; ++i) {
            if (!t.next(o.imm32[i])) return false;
        }
        return true;
    }
    for (std::uint32_t d = 0; d < dims; ++d) {
        Operand::Index idx;
        switch (rep[d]) {
        case 0: { // immediate32
            std::uint32_t v;
            if (!t.next(v)) return false;
            idx.imm = v;
            break;
        }
        case 1: { // immediate64
            std::uint32_t lo, hi;
            if (!t.next(lo) || !t.next(hi)) return false;
            idx.imm = static_cast<std::int64_t>((static_cast<std::uint64_t>(hi) << 32) | lo);
            break;
        }
        case 2: { // relative
            idx.relative.emplace_back();
            if (!parseOperand(t, idx.relative.back(), depth + 1)) return false;
            break;
        }
        case 3: { // immediate32 + relative
            std::uint32_t v;
            if (!t.next(v)) return false;
            idx.imm = v;
            idx.relative.emplace_back();
            if (!parseOperand(t, idx.relative.back(), depth + 1)) return false;
            break;
        }
        default:
            return false;
        }
        o.indices.push_back(std::move(idx));
    }
    return true;
}

bool parseProgram(const std::uint32_t* words, std::size_t count, Program& p, std::string* error) {
    if (count < 2) return false;
    const std::uint32_t version = words[0];
    p.minor = version & 0xf;
    p.major = (version >> 4) & 0xf;
    p.type = static_cast<ProgramType>(version >> 16);
    const std::uint32_t length = words[1];
    if (length > count || length < 2) return false;
    Tokens t(words, length);
    t.seek(2);
    std::uint32_t tok;
    while (t.pos() < length) {
        const std::size_t start = t.pos();
        t.next(tok);
        Instruction ins;
        ins.opcode = tok & 0x7ff;
        ins.controls = (tok >> 11) & 0x1fff;
        ins.saturate = (tok >> 13) & 1;
        ins.testNonZero = (tok >> 18) & 1;
        std::size_t len = (tok >> 24) & 0x7f;
        if (ins.opcode == op::CustomData) {
            std::uint32_t total;
            if (!t.next(total) || total < 2 || start + total > length) return false;
            for (std::size_t i = 2; i < total; ++i) {
                std::uint32_t v;
                t.next(v);
                ins.data.push_back(v);
            }
            p.instructions.push_back(std::move(ins));
            continue;
        }
        if (len == 0 || start + len > length) {
            if (error) *error = "bad instruction length at token " + std::to_string(start);
            return false;
        }
        const std::size_t end = start + len;
        // Extended opcode tokens (instructions only; declarations reuse bit 31).
        if ((tok & 0x80000000u) && ins.opcode < op::DclResource) {
            std::uint32_t ext;
            do {
                if (!t.next(ext)) return false;
                if ((ext & 0x3f) == 1) {
                    // Sample controls: 4-bit signed offsets u, v, w at bits 9, 13, 17.
                    for (int i = 0; i < 3; ++i) {
                        int v = static_cast<int>((ext >> (9 + 4 * i)) & 0xf);
                        if (v & 8) v -= 16;
                        ins.offset[i] = static_cast<std::int8_t>(v);
                    }
                }
            } while (ext & 0x80000000u);
        }
        switch (ins.opcode) {
        case op::DclTemps:
        case op::DclGlobalFlags:
            if (ins.opcode == op::DclTemps && !t.next(ins.declValue)) return false;
            break;
        case op::DclIndexableTemp: {
            std::uint32_t a, b, c;
            if (!t.next(a) || !t.next(b) || !t.next(c)) return false;
            ins.data = {a, b, c};
            break;
        }
        case op::DclResource: {
            Operand o;
            if (!parseOperand(t, o)) return false;
            ins.operands.push_back(std::move(o));
            if (!t.next(ins.declValue)) return false; // the return type token
            break;
        }
        case op::DclInputSgv:
        case op::DclInputSiv:
        case op::DclInputPsSgv:
        case op::DclInputPsSiv:
        case op::DclOutputSgv:
        case op::DclOutputSiv:
        case op::DclIndexRange: {
            Operand o;
            if (!parseOperand(t, o)) return false;
            ins.operands.push_back(std::move(o));
            if (!t.next(ins.declValue)) return false; // the system value, or the range's count
            break;
        }
        default:
            while (t.pos() < end) {
                Operand o;
                if (!parseOperand(t, o)) {
                    if (error) *error = std::string("bad operand in ") + opcodeName(ins.opcode) + " at token " + std::to_string(start);
                    return false;
                }
                ins.operands.push_back(std::move(o));
            }
            break;
        }
        if (t.pos() != end) {
            if (error) *error = std::string(opcodeName(ins.opcode)) + " at token " + std::to_string(start) + " read " +
                                std::to_string(t.pos() - start) + " of " + std::to_string(len) + " tokens";
            return false;
        }
        p.instructions.push_back(std::move(ins));
    }
    return true;
}

} // namespace

std::optional<Shader> parse(const std::uint8_t* data, std::size_t size, std::string* error) {
    auto fail = [error](const std::string& m) -> std::optional<Shader> {
        if (error) *error = m;
        return std::nullopt;
    };
    // The container: "DXBC", a 16-byte checksum, 1, the total size, the
    // chunk count, then the chunks' offsets; each chunk a tag and a size.
    if (size < 32 || std::memcmp(data, "DXBC", 4) != 0) return fail("not a DXBC container");
    std::uint32_t total, chunks;
    std::memcpy(&total, data + 24, 4);
    std::memcpy(&chunks, data + 28, 4);
    if (total > size || chunks > 64 || 32 + 4 * static_cast<std::size_t>(chunks) > total) return fail("bad container header");
    Shader s;
    bool haveProgram = false;
    for (std::uint32_t i = 0; i < chunks; ++i) {
        std::uint32_t at, chunkSize;
        std::memcpy(&at, data + 32 + 4 * i, 4);
        if (static_cast<std::size_t>(at) + 8 > total) return fail("chunk outside the container");
        std::memcpy(&chunkSize, data + at + 4, 4);
        if (static_cast<std::size_t>(at) + 8 + chunkSize > total) return fail("chunk longer than the container");
        const std::uint8_t* body = data + at + 8;
        const Reader r(body, chunkSize);
        if (std::memcmp(data + at, "RDEF", 4) == 0) {
            Reflection refl;
            if (!parseReflection(r, refl)) return fail("bad RDEF");
            s.reflection = std::move(refl);
        } else if (std::memcmp(data + at, "ISGN", 4) == 0) {
            if (!parseSignature(r, s.inputs)) return fail("bad ISGN");
        } else if (std::memcmp(data + at, "OSGN", 4) == 0) {
            if (!parseSignature(r, s.outputs)) return fail("bad OSGN");
        } else if (std::memcmp(data + at, "SHDR", 4) == 0 || std::memcmp(data + at, "SHEX", 4) == 0) {
            if (chunkSize % 4 != 0) return fail("program not whole dwords");
            std::vector<std::uint32_t> words(chunkSize / 4);
            std::memcpy(words.data(), body, chunkSize);
            std::string why;
            if (!parseProgram(words.data(), words.size(), s.program, &why)) return fail("bad program: " + why);
            haveProgram = true;
        }
        // STAT and other chunks are not read.
    }
    if (!haveProgram) return fail("no program chunk");
    return s;
}

const char* opcodeName(std::uint32_t opcode) {
    static const char* const names[] = {
        "add", "and", "break", "breakc", "call", "callc", "case", "continue", "continuec", "cut", "default", "deriv_rtx",
        "deriv_rty", "discard", "div", "dp2", "dp3", "dp4", "else", "emit", "emitthencut", "endif", "endloop", "endswitch",
        "eq", "exp", "frc", "ftoi", "ftou", "ge", "iadd", "if", "ieq", "ige", "ilt", "imad", "imax", "imin", "imul", "ine",
        "ineg", "ishl", "ishr", "itof", "label", "ld", "ld_ms", "log", "loop", "lt", "mad", "min", "max", "customdata",
        "mov", "movc", "mul", "ne", "nop", "not", "or", "resinfo", "ret", "retc", "round_ne", "round_ni", "round_pi",
        "round_z", "rsq", "sample", "sample_c", "sample_c_lz", "sample_l", "sample_d", "sample_b", "sqrt", "switch",
        "sincos", "udiv", "ult", "uge", "umul", "umad", "umax", "umin", "ushr", "utof", "xor", "dcl_resource",
        "dcl_constantbuffer", "dcl_sampler", "dcl_index_range", "dcl_gs_output_primitive_topology",
        "dcl_gs_input_primitive", "dcl_max_output_vertex_count", "dcl_input", "dcl_input_sgv", "dcl_input_siv",
        "dcl_input_ps", "dcl_input_ps_sgv", "dcl_input_ps_siv", "dcl_output", "dcl_output_sgv", "dcl_output_siv",
        "dcl_temps", "dcl_indexable_temp", "dcl_global_flags",
    };
    return opcode < sizeof(names) / sizeof(names[0]) ? names[opcode] : "unknown";
}

} // namespace oac::kgl::dxbc
